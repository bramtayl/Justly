#include "actions/SetTimeline.hpp"

#include <QtWidgets/QMessageBox>
#include <memory>

#include "actions/InsertRemoveRows.hpp"
#include "actions/SetCells.hpp"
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
  }
  Q_UNREACHABLE();
}

[[nodiscard]] auto sum_chord_beats(const QList<TimelineRow>& rows,
                                   const int first_row_number,
                                   const int number_of_rows) -> Fraction {
  Fraction beats;
  for (auto row_number = first_row_number;
       row_number < first_row_number + number_of_rows; row_number++) {
    const auto* const chord_pointer = get_chord_pointer(rows.at(row_number));
    if (chord_pointer != nullptr) {
      beats = beats + to_fraction(chord_pointer->beats);
    }
  }
  return beats;
}

// the nearest chord from row_number (included) in direction (1 or -1), or
// nullptr. While viewing one voice, the voice's chords can't take time from
// across a modulation, which would move the modulation
[[nodiscard]] auto find_neighbor_chord(QList<TimelineRow>& timeline,
                                       const int row_number,
                                       const int direction,
                                       const bool is_voice_view) -> Chord* {
  for (auto neighbor_number = row_number;
       neighbor_number >= 0 && neighbor_number < timeline.size();
       neighbor_number += direction) {
    auto* const chord_pointer = get_chord_pointer(timeline[neighbor_number]);
    if (chord_pointer != nullptr) {
      return chord_pointer;
    }
    if (is_voice_view) {
      return nullptr;
    }
  }
  return nullptr;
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
[[nodiscard]] auto keep_later_timing(QList<TimelineRow>& new_timeline,
                                     const QList<TimelineRow>& old_timeline,
                                     QUndoCommand& command,
                                     const bool is_voice_view,
                                     QString& error_message) -> bool {
  const auto* const set_cells_pointer =
      dynamic_cast<SetCells<TimelineRow>*>(&command);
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
        new_timeline, first_row_number + number_of_rows, 1, is_voice_view);
    // nothing after to keep the timing of
    if (next_chord_pointer == nullptr) {
      return true;
    }
    return change_beats(*next_chord_pointer, Fraction() - change_in_beats,
                        error_message);
  }

  const auto* const insert_remove_pointer =
      dynamic_cast<InsertRemoveRows<TimelineRow>*>(&command);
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
      new_timeline, first_row_number - 1, -1, is_voice_view);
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
          : find_neighbor_chord(new_timeline, first_row_number, 1,
                                is_voice_view);
  if (receiving_chord_pointer == nullptr) {
    return true;
  }
  return change_beats(*receiving_chord_pointer, beats, error_message);
}

// a copy that doesn't share storage with timeline, which the notes tables
// point into, and so can change without timeline knowing to copy itself first
[[nodiscard]] auto copy_timeline(const QList<TimelineRow>& timeline)
    -> QList<TimelineRow> {
  return {timeline.cbegin(), timeline.cend()};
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
  TableState table_state{.row_type = switch_table.delegate.current_row_type,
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
                        QList<TimelineRow> full_timeline,
                        const std::optional<VoiceFilter>& voice_filter,
                        const TableState& table_state) {
  // the notes tables point into the timeline, which is about to be replaced
  switch_table.pitched_notes_model.set_rows_pointer();
  switch_table.unpitched_notes_model.set_rows_pointer();
  set_full_timeline(song, std::move(full_timeline), voice_filter);
  switch_table.timeline_model.replace_all_rows(song.timeline);

  auto row_type = table_state.row_type;
  auto chord_number = table_state.chord_number;
  if (is_note_type(row_type) &&
      (chord_number < 0 || chord_number >= song.timeline.size() ||
       !is_chord(song.timeline.at(chord_number)))) {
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
                         QList<TimelineRow> old_full_timeline_input,
                         QList<TimelineRow> new_full_timeline_input,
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
  const auto new_table_state = get_table_state(switch_table);
  auto new_timeline = copy_timeline(song.timeline);
  command->undo();
  const auto old_table_state = get_table_state(switch_table);

  QString error_message;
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
  undo_stack.push(new SetTimeline(  // NOLINT(cppcoreguidelines-owning-memory)
      switch_table, song, voice_filter, old_full_timeline,
      std::move(*maybe_new_full_timeline), old_table_state, new_table_state));
}
