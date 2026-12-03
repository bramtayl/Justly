#include "actions/SetTimeline.hpp"

#include <QtWidgets/QMessageBox>
#include <memory>

#include "actions/InsertRemoveRows.hpp"
#include "actions/SetCells.hpp"
#include "cell_types/Interval.hpp"
#include "song/Fraction.hpp"
#include "song/VoiceTimeline.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"

namespace {

[[nodiscard]] auto get_rows_model(SwitchTable& switch_table,
                                  const RowType row_type) -> RowsModelBase& {
  switch (row_type) {
    case RowType::timeline_type:
      return switch_table.timeline_model;
    case RowType::pitched_note_type:
      return switch_table.pitched_notes_model;
    case RowType::unpitched_note_type:
      return switch_table.unpitched_notes_model;
    case RowType::pitched_voice_type:
      return switch_table.pitched_voices_model;
    case RowType::unpitched_voice_type:
      return switch_table.unpitched_voices_model;
    case RowType::section_type:
      return switch_table.sections_model;
    case RowType::arrangement_type:
      return switch_table.arrangement_model;
  }
  Q_UNREACHABLE();
}

[[nodiscard]] auto sum_chord_beats(const QList<Chord>& chords,
                                   const int first_chord_number,
                                   const int number_of_chords) -> Fraction {
  Fraction beats;
  for (auto chord_number = first_chord_number;
       chord_number < first_chord_number + number_of_chords; chord_number++) {
    beats = beats + to_fraction(chords.at(chord_number).beats);
  }
  return beats;
}

// the chord at chord_number, or nullptr if there isn't one. While viewing
// one voice, a chord can't take time from the next chord if that chord
// modulates, since that would move the modulation
[[nodiscard]] auto find_neighbor_chord(QList<Chord>& timeline,
                                       const int chord_number,
                                       const bool is_after,
                                       const bool is_voice_view) -> Chord* {
  if (chord_number < 0 || chord_number >= timeline.size()) {
    return nullptr;
  }
  auto& chord = timeline[chord_number];
  if (is_after && is_voice_view && modulates(chord)) {
    return nullptr;
  }
  return &chord;
}

// adds change_in_beats to the chord's beats, or returns false after setting
// error_message
[[nodiscard]] auto change_beats(Chord& chord, const Fraction& change_in_beats,
                                QString& error_message) -> bool {
  const auto new_beats = to_fraction(chord.beats) + change_in_beats;
  if (new_beats.numerator <= 0) {
    error_message = TimelineEdit::tr(
        "There isn't enough time in the next chord to keep the later timing");
    return false;
  }
  const auto maybe_beats = to_writable_rational(new_beats);
  if (!maybe_beats.has_value()) {
    error_message = TimelineEdit::tr(
        "A chord's beats would be too long or too fine to write as a ratio");
    return false;
  }
  chord.beats = *maybe_beats;
  return true;
}

// makes a timeline edit keep the timing of the chords after it (see
// push_timeline_edit), or returns false after setting error_message
[[nodiscard]] auto keep_later_timing(QList<Chord>& new_timeline,
                                     const QList<Chord>& old_timeline,
                                     QUndoCommand& command,
                                     const bool is_voice_view,
                                     QString& error_message) -> bool {
  const auto* const set_cells_pointer =
      dynamic_cast<SetCells<Chord>*>(&command);
  if (set_cells_pointer != nullptr) {
    const auto first_row_number = set_cells_pointer->first_row_number;
    const auto number_of_rows = set_cells_pointer->number_of_rows;
    const auto change_in_beats =
        sum_chord_beats(new_timeline, first_row_number, number_of_rows) -
        sum_chord_beats(old_timeline, first_row_number, number_of_rows);
    if (change_in_beats.numerator == 0) {
      return true;
    }
    auto* const next_chord_pointer = find_neighbor_chord(
        new_timeline, first_row_number + number_of_rows, true, is_voice_view);
    // nothing after to keep the timing of
    if (next_chord_pointer == nullptr) {
      return true;
    }
    return change_beats(*next_chord_pointer, Fraction() - change_in_beats,
                        error_message);
  }

  const auto* const insert_remove_pointer =
      dynamic_cast<InsertRemoveRows<Chord>*>(&command);
  if (insert_remove_pointer == nullptr) {
    return true;
  }
  const auto& rows = insert_remove_pointer->new_rows;
  const auto first_row_number = insert_remove_pointer->first_row_number;
  const auto beats = sum_chord_beats(rows, 0, static_cast<int>(rows.size()));
  if (beats.numerator == 0) {
    return true;
  }
  auto* const previous_chord_pointer = find_neighbor_chord(
      new_timeline, first_row_number - 1, false, is_voice_view);
  // inserting: the new rows take their time from the chord before them
  if (!insert_remove_pointer->backwards) {
    if (previous_chord_pointer == nullptr) {
      error_message = TimelineEdit::tr(
          "There's no chord before the new rows to take their time from");
      return false;
    }
    return change_beats(*previous_chord_pointer, Fraction() - beats,
                        error_message);
  }
  // removing: the chord before the removed rows gets their time, or, if
  // there isn't one, the chord after
  auto* const receiving_chord_pointer =
      previous_chord_pointer != nullptr
          ? previous_chord_pointer
          : find_neighbor_chord(new_timeline, first_row_number, true,
                                is_voice_view);
  if (receiving_chord_pointer == nullptr) {
    return true;
  }
  return change_beats(*receiving_chord_pointer, beats, error_message);
}

// a copy that doesn't share storage with timeline, which the notes tables
// point into, and so can change without timeline knowing to copy itself first
[[nodiscard]] auto copy_timeline(const QList<Chord>& timeline) -> QList<Chord> {
  return {timeline.cbegin(), timeline.cend()};
}

// a modulation as exact fractions, so modulations can be multiplied
// together, then turned back into one modulation
struct ModulationProduct {
  Fraction interval_ratio = make_fraction(1, 1);
  int octave = 0;
  Fraction velocity_ratio = make_fraction(1, 1);
  Fraction tempo_ratio = make_fraction(1, 1);
};

// nullopt if a part would get too big to multiply further
[[nodiscard]] auto multiply_modulations(const ModulationProduct& first,
                                        const ModulationProduct& second)
    -> std::optional<ModulationProduct> {
  const auto interval_ratio =
      multiply_fractions(first.interval_ratio, second.interval_ratio);
  const auto velocity_ratio =
      multiply_fractions(first.velocity_ratio, second.velocity_ratio);
  const auto tempo_ratio =
      multiply_fractions(first.tempo_ratio, second.tempo_ratio);
  if (!interval_ratio.has_value() || !velocity_ratio.has_value() ||
      !tempo_ratio.has_value()) {
    return std::nullopt;
  }
  return ModulationProduct{.interval_ratio = *interval_ratio,
                           .octave = first.octave + second.octave,
                           .velocity_ratio = *velocity_ratio,
                           .tempo_ratio = *tempo_ratio};
}

[[nodiscard]] auto to_product(const Modulation& modulation)
    -> ModulationProduct {
  const auto& interval = modulation.interval;
  return {.interval_ratio = to_fraction(interval.ratio),
          .octave = interval.octave,
          .velocity_ratio = to_fraction(modulation.velocity_ratio),
          .tempo_ratio = to_fraction(modulation.tempo_ratio)};
}

[[nodiscard]] auto invert_modulation(const ModulationProduct& product)
    -> ModulationProduct {
  return {.interval_ratio = invert_fraction(product.interval_ratio),
          .octave = -product.octave,
          .velocity_ratio = invert_fraction(product.velocity_ratio),
          .tempo_ratio = invert_fraction(product.tempo_ratio)};
}

// every modulation of chords [first_chord_number, first_chord_number +
// number_of_chords) multiplied together, or nullopt if that gets too big
[[nodiscard]] auto multiply_chord_modulations(const QList<Chord>& chords,
                                              const int first_chord_number,
                                              const int number_of_chords)
    -> std::optional<ModulationProduct> {
  ModulationProduct product;
  for (auto chord_number = first_chord_number;
       chord_number < first_chord_number + number_of_chords; chord_number++) {
    const auto maybe_product = multiply_modulations(
        product, to_product(chords.at(chord_number).modulation));
    if (!maybe_product.has_value()) {
      return std::nullopt;
    }
    product = *maybe_product;
  }
  return product;
}

[[nodiscard]] auto to_writable_interval(const Fraction& ratio, const int octave)
    -> std::optional<Interval> {
  if (ratio.numerator <= 0 ||
      ratio.numerator > std::numeric_limits<int>::max() ||
      ratio.denominator > std::numeric_limits<int>::max()) {
    return std::nullopt;
  }
  // moves factors of 2 into the octave
  const Interval interval(Rational(static_cast<int>(ratio.numerator),
                                   static_cast<int>(ratio.denominator)),
                          octave);
  if (interval.ratio.numerator > MAX_NUMERATOR ||
      interval.ratio.denominator > MAX_DENOMINATOR ||
      std::abs(interval.octave) > MAX_OCTAVE) {
    return std::nullopt;
  }
  return interval;
}

// multiplies the chord's modulation by change, or returns false after
// setting error_message
[[nodiscard]] auto change_modulation(Chord& chord,
                                     const ModulationProduct& change,
                                     QString& error_message) -> bool {
  const auto maybe_product =
      multiply_modulations(to_product(chord.modulation), change);
  const auto out_of_range_message = TimelineEdit::tr(
      "The next chord's modulation would be too large or too fine to keep "
      "the later modulation");
  if (!maybe_product.has_value()) {
    error_message = out_of_range_message;
    return false;
  }
  const auto& product = *maybe_product;
  const auto maybe_interval =
      to_writable_interval(product.interval_ratio, product.octave);
  const auto maybe_velocity_ratio =
      to_writable_rational(product.velocity_ratio);
  const auto maybe_tempo_ratio = to_writable_rational(product.tempo_ratio);
  if (!maybe_interval.has_value() || !maybe_velocity_ratio.has_value() ||
      !maybe_tempo_ratio.has_value()) {
    error_message = out_of_range_message;
    return false;
  }
  auto& modulation = chord.modulation;
  modulation.interval = *maybe_interval;
  modulation.velocity_ratio = *maybe_velocity_ratio;
  modulation.tempo_ratio = *maybe_tempo_ratio;
  return true;
}

// makes a timeline edit keep the key, velocity, and tempo of the chords after
// it (see push_timeline_edit), or returns false after setting error_message
[[nodiscard]] auto keep_later_modulation(QList<Chord>& new_timeline,
                                         const QList<Chord>& old_timeline,
                                         QUndoCommand& command,
                                         QString& error_message) -> bool {
  const auto too_large_message = TimelineEdit::tr(
      "The changed modulations are too large to keep the later modulation");
  // the change in modulation, and the chord after it
  std::optional<ModulationProduct> maybe_change;
  auto next_chord_number = 0;

  const auto* const set_cells_pointer =
      dynamic_cast<SetCells<Chord>*>(&command);
  const auto* const insert_remove_pointer =
      dynamic_cast<InsertRemoveRows<Chord>*>(&command);
  if (set_cells_pointer != nullptr) {
    const auto first_chord_number = set_cells_pointer->first_row_number;
    const auto number_of_chords = set_cells_pointer->number_of_rows;
    const auto maybe_new_product = multiply_chord_modulations(
        new_timeline, first_chord_number, number_of_chords);
    const auto maybe_old_product = multiply_chord_modulations(
        old_timeline, first_chord_number, number_of_chords);
    if (!maybe_new_product.has_value() || !maybe_old_product.has_value()) {
      error_message = too_large_message;
      return false;
    }
    maybe_change = multiply_modulations(*maybe_new_product,
                                        invert_modulation(*maybe_old_product));
    next_chord_number = first_chord_number + number_of_chords;
  } else if (insert_remove_pointer != nullptr) {
    const auto& rows = insert_remove_pointer->new_rows;
    maybe_change =
        multiply_chord_modulations(rows, 0, static_cast<int>(rows.size()));
    const auto first_chord_number = insert_remove_pointer->first_row_number;
    // inserting: the chord after the new rows
    // removing: the chord that was after the removed rows
    if (insert_remove_pointer->backwards) {
      if (maybe_change.has_value()) {
        maybe_change = invert_modulation(*maybe_change);
      }
      next_chord_number = first_chord_number;
    } else {
      next_chord_number = first_chord_number + static_cast<int>(rows.size());
    }
  } else {
    return true;
  }

  if (!maybe_change.has_value()) {
    error_message = too_large_message;
    return false;
  }
  // nothing after to keep the modulation of
  if (next_chord_number >= new_timeline.size()) {
    return true;
  }
  return change_modulation(new_timeline[next_chord_number],
                           invert_modulation(*maybe_change), error_message);
}

void select_table_state(SwitchTable& switch_table,
                        const TableState& table_state) {
  if (!table_state.has_selection) {
    return;
  }
  auto& model = get_reference(switch_table.model());
  const auto last_row_number = model.rowCount() - 1;
  const auto last_column = model.columnCount() - 1;
  if (last_row_number < 0) {
    return;
  }
  const auto clamp_row = [last_row_number](const int row_number) -> int {
    return std::clamp(row_number, 0, last_row_number);
  };
  const auto clamp_column = [last_column](const int column) -> int {
    return std::clamp(column, 0, last_column);
  };
  const auto first_index = model.index(clamp_row(table_state.first_row_number),
                                       clamp_column(table_state.left_column));
  select_rows_and_scroll_to(switch_table, first_index,
                            model.index(clamp_row(table_state.last_row_number),
                                        clamp_column(table_state.right_column)),
                            first_index);
}

}  // namespace

auto get_table_state(const SwitchTable& switch_table) -> TableState {
  const auto& song = switch_table.timeline_model.song;
  TableState table_state{.section_number = song.section_number,
                         .arrangement_row_number = song.arrangement_row_number,
                         .row_type = switch_table.delegate.current_row_type,
                         .chord_number = get_parent_chord_number(switch_table)};
  if (!get_selection_model(switch_table).selection().empty()) {
    const auto& range = get_selected_range(switch_table);
    table_state.has_selection = true;
    table_state.first_row_number = range.top();
    table_state.last_row_number = range.bottom();
    table_state.left_column = range.left();
    table_state.right_column = range.right();
  }
  return table_state;
}

void show_full_timeline(SwitchTable& switch_table, Song& song,
                        QList<Chord> full_timeline,
                        const std::optional<VoiceFilter>& voice_filter,
                        const TableState& table_state) {
  // the notes tables point into the timeline, which is about to be replaced
  switch_table.pitched_notes_model.set_rows_pointer();
  switch_table.unpitched_notes_model.set_rows_pointer();
  if (table_state.section_number >= 0) {
    open_section(song, table_state.section_number,
                 table_state.arrangement_row_number);
  }
  set_full_timeline(song, std::move(full_timeline), voice_filter);
  switch_table.timeline_model.replace_all_rows(song.timeline);

  auto row_type = table_state.row_type;
  auto chord_number = table_state.chord_number;
  if (is_note_type(row_type) &&
      (chord_number < 0 || chord_number >= song.timeline.size())) {
    row_type = RowType::timeline_type;
    chord_number = -1;
  }
  emit get_rows_model(switch_table, row_type)
      .reopen_table_for_chord_number(chord_number);
  if (row_type == table_state.row_type) {
    select_table_state(switch_table, table_state);
  }
}

SetTimeline::SetTimeline(SwitchTable& switch_table_input, Song& song_input,
                         std::optional<VoiceFilter> voice_filter_input,
                         QList<Chord> old_full_timeline_input,
                         QList<Chord> new_full_timeline_input,
                         const TableState& old_table_state_input,
                         const TableState& new_table_state_input)
    : switch_table(switch_table_input),
      song(song_input),
      voice_filter(std::move(voice_filter_input)),
      old_full_timeline(std::move(old_full_timeline_input)),
      new_full_timeline(std::move(new_full_timeline_input)),
      old_table_state(old_table_state_input),
      new_table_state(new_table_state_input) {}

void SetTimeline::undo() {
  show_full_timeline(switch_table, song, old_full_timeline, voice_filter,
                     old_table_state);
}

void SetTimeline::redo() {
  show_full_timeline(switch_table, song, new_full_timeline, voice_filter,
                     new_table_state);
}

void push_timeline_edit(SwitchTable& switch_table, Song& song,
                        QUndoStack& undo_stack, QUndoCommand* const command) {
  const std::unique_ptr<QUndoCommand> command_pointer(command);
  const auto voice_filter = song.voice_filter;
  const auto old_full_timeline = copy_timeline(get_full_timeline(song));
  const auto old_timeline = copy_timeline(song.timeline);

  command->redo();
  auto new_table_state = get_table_state(switch_table);
  auto new_timeline = copy_timeline(song.timeline);
  command->undo();
  const auto old_table_state = get_table_state(switch_table);

  QString error_message;
  // modulations can't be edited while viewing some voices
  if (switch_table.keep_later_modulation && !voice_filter.has_value() &&
      !keep_later_modulation(new_timeline, old_timeline, *command,
                             error_message)) {
    QMessageBox::warning(&switch_table, TimelineEdit::tr("Modulation error"),
                         error_message);
    return;
  }
  if (switch_table.keep_later_timing &&
      !keep_later_timing(new_timeline, old_timeline, *command,
                         voice_filter.has_value(), error_message)) {
    QMessageBox::warning(&switch_table, TimelineEdit::tr("Timing error"),
                         error_message);
    return;
  }

  auto maybe_new_full_timeline =
      voice_filter.has_value()
          ? merge_voice_timeline(old_full_timeline, new_timeline, *voice_filter,
                                 error_message)
          : std::optional(std::move(new_timeline));
  if (!maybe_new_full_timeline.has_value()) {
    QMessageBox::warning(&switch_table, TimelineEdit::tr("Voice edit error"),
                         error_message);
    return;
  }
  // if merging changed which chords the voice shows, e.g. by merging a chord
  // whose notes were removed, the edit's row numbers no longer fit, so show
  // the voice's timeline instead
  if (voice_filter.has_value() &&
      make_voice_timeline(*maybe_new_full_timeline, *voice_filter) !=
          new_timeline) {
    new_table_state = TableState{
        .section_number = new_table_state.section_number,
        .arrangement_row_number = new_table_state.arrangement_row_number};
  }
  undo_stack.push(new SetTimeline(  // NOLINT(cppcoreguidelines-owning-memory)
      switch_table, song, voice_filter, old_full_timeline,
      std::move(*maybe_new_full_timeline), old_table_state, new_table_state));
}
