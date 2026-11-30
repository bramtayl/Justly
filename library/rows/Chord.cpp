#include "rows/Chord.hpp"

#include "column_numbers/TimelineColumn.hpp"
#include "sound/PlayState.hpp"

namespace {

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

// the chord's <modulation>, added if it isn't there yet, so that a
// modulation with every field at its default is still written
[[nodiscard]] auto get_modulation_node(xmlNode& chord_node) -> xmlNode& {
  for (auto& field_node : get_xml_children(chord_node)) {
    if (get_xml_name(field_node) == "modulation") {
      return field_node;
    }
  }
  return get_new_child(chord_node, "modulation");
}

}  // namespace

auto is_modulation_column(const int column_number) -> bool {
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::interval_column:
    case TimelineColumn::velocity_ratio_column:
    case TimelineColumn::tempo_ratio_column:
    case TimelineColumn::words_column:
      return true;
    default:
      return false;
  }
}

void Chord::from_xml(xmlNode& node) {
  for (auto& field_node : get_xml_children(node)) {
    const auto name = get_xml_name(field_node);
    if (name == "beats") {
      set_rational_from_xml(beats, field_node);
    } else if (name == "modulation") {
      Modulation new_modulation;
      modulation_from_xml(new_modulation, field_node);
      modulation = std::move(new_modulation);
    } else if (name == "pitched_notes") {
      xml_to_rows(pitched_notes, field_node);
    } else {
      Q_ASSERT(name == "unpitched_notes");
      xml_to_rows(unpitched_notes, field_node);
    }
  }
}

auto Chord::get_clipboard_schema() -> const char* {
  return "timeline_clipboard.xsd";
}

auto Chord::get_xml_field_name() -> const char* { return "chord"; }

auto Chord::get_number_of_columns() -> int {
  return static_cast<int>(TimelineColumn::number_of_columns);
}

auto Chord::get_column_name(const int column_number) -> const char* {
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::number_of_columns:
      Q_UNREACHABLE();
    case TimelineColumn::interval_column:
      return "Interval";
    case TimelineColumn::velocity_ratio_column:
      return "Velocity ratio";
    case TimelineColumn::tempo_ratio_column:
      return "Tempo ratio";
    case TimelineColumn::words_column:
      return "Words";
    case TimelineColumn::beats_column:
      return "Beats";
    case TimelineColumn::pitched_notes_column:
      return "Pitched notes";
    case TimelineColumn::unpitched_notes_column:
      return "Unpitched notes";
  }
  Q_UNREACHABLE();
}

auto Chord::get_cells_name() -> const char* { return "timeline"; }

auto Chord::is_column_editable(const int column_number) -> bool {
  return column_number !=
             static_cast<int>(TimelineColumn::pitched_notes_column) &&
         column_number !=
             static_cast<int>(TimelineColumn::unpitched_notes_column);
}

auto Chord::get_data(const int column_number) const -> QVariant {
  static const Modulation unmodulated;
  const auto& shown_modulation =
      modulation.has_value() ? *modulation : unmodulated;
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::number_of_columns:
      Q_UNREACHABLE();
    case TimelineColumn::interval_column:
      return QVariant::fromValue(shown_modulation.interval);
    case TimelineColumn::velocity_ratio_column:
      return QVariant::fromValue(shown_modulation.velocity_ratio);
    case TimelineColumn::tempo_ratio_column:
      return QVariant::fromValue(shown_modulation.tempo_ratio);
    case TimelineColumn::words_column:
      return shown_modulation.words;
    case TimelineColumn::beats_column:
      return QVariant::fromValue(beats);
    case TimelineColumn::pitched_notes_column:
      return pitched_notes.size();
    case TimelineColumn::unpitched_notes_column:
      return unpitched_notes.size();
  }
  Q_UNREACHABLE();
}

void Chord::set_data(const int column_number, const QVariant& new_value) {
  if (is_modulation_column(column_number) && !modulation.has_value()) {
    modulation = Modulation();
  }
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::number_of_columns:
      Q_UNREACHABLE();
    case TimelineColumn::interval_column:
      modulation->interval = variant_to<Interval>(new_value);
      break;
    case TimelineColumn::velocity_ratio_column:
      modulation->velocity_ratio = variant_to<Rational>(new_value);
      break;
    case TimelineColumn::tempo_ratio_column:
      modulation->tempo_ratio = variant_to<Rational>(new_value);
      break;
    case TimelineColumn::words_column:
      modulation->words = variant_to<QString>(new_value);
      break;
    case TimelineColumn::beats_column:
      beats = variant_to<Rational>(new_value);
      break;
    case TimelineColumn::pitched_notes_column:
    case TimelineColumn::unpitched_notes_column:
      // not editable; see is_column_editable
      Q_UNREACHABLE();
  }
}

void Chord::copy_column_from(const Chord& template_row,
                             const int column_number) {
  if (is_modulation_column(column_number) &&
      !template_row.modulation.has_value()) {
    modulation.reset();
    return;
  }
  // get_data only has the number of notes, so copy the notes themselves
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::pitched_notes_column:
      pitched_notes = template_row.pitched_notes;
      break;
    case TimelineColumn::unpitched_notes_column:
      unpitched_notes = template_row.unpitched_notes;
      break;
    default:
      set_data(column_number, template_row.get_data(column_number));
  }
}

void Chord::column_to_xml(xmlNode& chord_node, const int column_number) const {
  if (is_modulation_column(column_number)) {
    if (!modulation.has_value()) {
      return;
    }
    auto& modulation_node = get_modulation_node(chord_node);
    switch (static_cast<TimelineColumn>(column_number)) {
      case TimelineColumn::interval_column:
        maybe_add_interval_to_xml(modulation_node, "interval",
                                  modulation->interval);
        break;
      case TimelineColumn::velocity_ratio_column:
        maybe_add_rational_to_xml(modulation_node, "velocity_ratio",
                                  modulation->velocity_ratio);
        break;
      case TimelineColumn::tempo_ratio_column:
        maybe_add_rational_to_xml(modulation_node, "tempo_ratio",
                                  modulation->tempo_ratio);
        break;
      default:
        maybe_add_qstring_to_xml(modulation_node, "words", modulation->words);
    }
    return;
  }
  switch (static_cast<TimelineColumn>(column_number)) {
    case TimelineColumn::beats_column:
      maybe_add_rational_to_xml(chord_node, "beats", beats);
      break;
    case TimelineColumn::pitched_notes_column:
      maybe_set_xml_rows(chord_node, "pitched_notes", pitched_notes);
      break;
    case TimelineColumn::unpitched_notes_column:
      maybe_set_xml_rows(chord_node, "unpitched_notes", unpitched_notes);
      break;
    default:
      Q_UNREACHABLE();
  }
}

auto make_empty_chord_like(const Chord& chord) -> Chord {
  Chord empty_chord;
  if (chord.modulation.has_value()) {
    empty_chord.modulation = Modulation();
  }
  return empty_chord;
}

void modulate(PlayState& play_state, const Chord& chord) {
  if (!chord.modulation.has_value()) {
    return;
  }
  const auto& modulation = *chord.modulation;
  play_state.current_key =
      play_state.current_key * interval_to_double(modulation.interval);
  play_state.current_velocity = play_state.current_velocity *
                                rational_to_double(modulation.velocity_ratio);
  play_state.current_tempo =
      play_state.current_tempo * rational_to_double(modulation.tempo_ratio);
}

void move_time(PlayState& play_state, const Chord& chord) {
  play_state.current_time =
      play_state.current_time +
      get_duration_in_milliseconds(play_state.current_tempo,
                                   rational_to_double(chord.beats));
}
