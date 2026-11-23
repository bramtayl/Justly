#include "rows/TimelineRow.hpp"

#include "column_numbers/TimelineColumn.hpp"
#include "sound/PlayState.hpp"

namespace {

void chord_from_xml(Chord& chord, xmlNode& node) {
  for (auto& field_node : get_xml_children(node)) {
    const auto name = get_xml_name(field_node);
    if (name == "beats") {
      set_rational_from_xml(chord.beats, field_node);
    } else if (name == "pitched_notes") {
      xml_to_rows(chord.pitched_notes, field_node);
    } else {
      Q_ASSERT(name == "unpitched_notes");
      xml_to_rows(chord.unpitched_notes, field_node);
    }
  }
}

void modulation_from_xml(Modulation& modulation, xmlNode& node) {
  for (auto& field_node : get_xml_children(node)) {
    const auto name = get_xml_name(field_node);
    if (name == "interval") {
      set_interval_from_xml(modulation.interval, field_node);
    } else if (name == "velocity_ratio") {
      set_rational_from_xml(modulation.velocity_ratio, field_node);
    } else if (name == "tempo_ratio") {
      set_rational_from_xml(modulation.tempo_ratio, field_node);
    } else {
      Q_ASSERT(name == "words");
      modulation.words = get_qstring_content(field_node);
    }
  }
}

}  // namespace

void TimelineRow::from_xml(xmlNode& node) {
  if (get_xml_name(node) == "modulation") {
    Modulation modulation;
    modulation_from_xml(modulation, node);
    content = std::move(modulation);
  } else {
    Q_ASSERT(get_xml_name(node) == "chord");
    Chord chord;
    chord_from_xml(chord, node);
    content = std::move(chord);
  }
}

auto TimelineRow::get_clipboard_schema() -> const char* {
  return "timeline_clipboard.xsd";
}

auto TimelineRow::get_xml_field_name() const -> const char* {
  return is_chord(*this) ? "chord" : "modulation";
}

auto TimelineRow::get_number_of_columns() -> int {
  return static_cast<int>(TimelineColumn::number_of_columns);
}

auto TimelineRow::get_column_name(int column_number) -> const char* {
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::number_of_columns:
      Q_UNREACHABLE();
    case TimelineColumn::interval_column:
      return "Interval";
    case TimelineColumn::beats_column:
      return "Beats";
    case TimelineColumn::velocity_ratio_column:
      return "Velocity ratio";
    case TimelineColumn::tempo_ratio_column:
      return "Tempo ratio";
    case TimelineColumn::words_column:
      return "Words";
    case TimelineColumn::pitched_notes_column:
      return "Pitched notes";
    case TimelineColumn::unpitched_notes_column:
      return "Unpitched notes";
  }
  Q_UNREACHABLE();
}

auto TimelineRow::get_cells_name() -> const char* { return "timeline"; }

auto TimelineRow::is_column_editable(int column_number) -> bool {
  return column_number !=
             static_cast<int>(TimelineColumn::pitched_notes_column) &&
         column_number !=
             static_cast<int>(TimelineColumn::unpitched_notes_column);
}

auto TimelineRow::is_cell_editable(const int column_number) const -> bool {
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::number_of_columns:
      Q_UNREACHABLE();
    case TimelineColumn::pitched_notes_column:
    case TimelineColumn::unpitched_notes_column:
      return false;
    case TimelineColumn::beats_column:
      return is_chord(*this);
    case TimelineColumn::interval_column:
    case TimelineColumn::velocity_ratio_column:
    case TimelineColumn::tempo_ratio_column:
    case TimelineColumn::words_column:
      return !is_chord(*this);
  }
  Q_UNREACHABLE();
}

auto TimelineRow::get_data(const int column_number) const -> QVariant {
  const auto* const chord_pointer = get_chord_pointer(*this);
  if (chord_pointer != nullptr) {
    const auto& chord = *chord_pointer;
    switch (static_cast<TimelineColumn>(column_number)) {
      case TimelineColumn::pitched_notes_column:
        return chord.pitched_notes.size();
      case TimelineColumn::unpitched_notes_column:
        return chord.unpitched_notes.size();
      case TimelineColumn::beats_column:
        return QVariant::fromValue(chord.beats);
      default:
        return {};
    }
  }
  const auto& modulation = get_reference(get_modulation_pointer(*this));
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::interval_column:
      return QVariant::fromValue(modulation.interval);
    case TimelineColumn::velocity_ratio_column:
      return QVariant::fromValue(modulation.velocity_ratio);
    case TimelineColumn::tempo_ratio_column:
      return QVariant::fromValue(modulation.tempo_ratio);
    case TimelineColumn::words_column:
      return modulation.words;
    default:
      return {};
  }
}

void TimelineRow::set_data(const int column_number, const QVariant& new_value) {
  // only editable cells are set; see is_cell_editable
  Q_ASSERT(is_cell_editable(column_number));
  auto* const chord_pointer = get_chord_pointer(*this);
  if (chord_pointer != nullptr) {
    chord_pointer->beats = variant_to<Rational>(new_value);
    return;
  }
  auto& modulation = get_reference(get_modulation_pointer(*this));
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::interval_column:
      modulation.interval = variant_to<Interval>(new_value);
      break;
    case TimelineColumn::velocity_ratio_column:
      modulation.velocity_ratio = variant_to<Rational>(new_value);
      break;
    case TimelineColumn::tempo_ratio_column:
      modulation.tempo_ratio = variant_to<Rational>(new_value);
      break;
    case TimelineColumn::words_column:
      modulation.words = variant_to<QString>(new_value);
      break;
    default:
      Q_UNREACHABLE();
  }
}

void TimelineRow::copy_column_from(const TimelineRow& template_row,
                                   const int column_number) {
  if (content.index() != template_row.content.index()) {
    content = template_row.content;
    return;
  }
  auto* const chord_pointer = get_chord_pointer(*this);
  if (chord_pointer != nullptr) {
    // get_data only has the number of notes, so copy the notes themselves
    const auto& template_chord = get_chord(template_row);
    switch (static_cast<TimelineColumn>(column_number)) {
      case TimelineColumn::pitched_notes_column:
        chord_pointer->pitched_notes = template_chord.pitched_notes;
        return;
      case TimelineColumn::unpitched_notes_column:
        chord_pointer->unpitched_notes = template_chord.unpitched_notes;
        return;
      default:
        break;
    }
  }
  if (is_cell_editable(column_number)) {
    set_data(column_number, template_row.get_data(column_number));
  }
}

void TimelineRow::column_to_xml(xmlNode& row_node,
                                const int column_number) const {
  const auto* const chord_pointer = get_chord_pointer(*this);
  if (chord_pointer != nullptr) {
    const auto& chord = *chord_pointer;
    switch (static_cast<TimelineColumn>(column_number)) {
      case TimelineColumn::pitched_notes_column:
        maybe_set_xml_rows(row_node, "pitched_notes", chord.pitched_notes);
        break;
      case TimelineColumn::unpitched_notes_column:
        maybe_set_xml_rows(row_node, "unpitched_notes", chord.unpitched_notes);
        break;
      case TimelineColumn::beats_column:
        maybe_add_rational_to_xml(row_node, "beats", chord.beats);
        break;
      default:
        break;
    }
    return;
  }
  const auto& modulation = get_reference(get_modulation_pointer(*this));
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::interval_column:
      maybe_add_interval_to_xml(row_node, "interval", modulation.interval);
      break;
    case TimelineColumn::velocity_ratio_column:
      maybe_add_rational_to_xml(row_node, "velocity_ratio",
                                modulation.velocity_ratio);
      break;
    case TimelineColumn::tempo_ratio_column:
      maybe_add_rational_to_xml(row_node, "tempo_ratio",
                                modulation.tempo_ratio);
      break;
    case TimelineColumn::words_column:
      maybe_add_qstring_to_xml(row_node, "words", modulation.words);
      break;
    default:
      break;
  }
}

auto make_empty_timeline_row_like(const TimelineRow& row) -> TimelineRow {
  if (is_chord(row)) {
    return {};
  }
  return {.content = Modulation()};
}

auto find_chord_number(const QList<TimelineRow>& timeline, const int row_number,
                       const int direction) -> int {
  Q_ASSERT(direction == 1 || direction == -1);
  const auto number_of_rows = static_cast<int>(timeline.size());
  for (auto chord_number = row_number + direction;
       chord_number >= 0 && chord_number < number_of_rows;
       chord_number += direction) {
    if (is_chord(timeline.at(chord_number))) {
      return chord_number;
    }
  }
  return -1;
}

void modulate(PlayState& play_state, const TimelineRow& row) {
  const auto* const modulation_pointer = get_modulation_pointer(row);
  if (modulation_pointer == nullptr) {
    return;
  }
  const auto& modulation = *modulation_pointer;
  play_state.current_key =
      play_state.current_key * interval_to_double(modulation.interval);
  play_state.current_velocity = play_state.current_velocity *
                                rational_to_double(modulation.velocity_ratio);
  play_state.current_tempo =
      play_state.current_tempo * rational_to_double(modulation.tempo_ratio);
}

void move_time(PlayState& play_state, const TimelineRow& row) {
  const auto* const chord_pointer = get_chord_pointer(row);
  if (chord_pointer == nullptr) {
    return;
  }
  play_state.current_time =
      play_state.current_time +
      get_duration_in_milliseconds(play_state.current_tempo,
                                   rational_to_double(chord_pointer->beats));
}
