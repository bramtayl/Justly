#pragma once

#include <optional>

#include "rows/Modulation.hpp"
#include "rows/PitchedNote.hpp"
#include "rows/UnpitchedNote.hpp"

struct PlayState;

// notes that start together, and the beats until the next chord starts. A
// chord can also modulate, changing the key, velocity, and tempo from its
// start on
struct Chord {
  std::optional<Modulation> modulation;
  Rational beats;
  QList<PitchedNote> pitched_notes;
  QList<UnpitchedNote> unpitched_notes;

  void from_xml(xmlNode& node);

  [[nodiscard]] static auto get_clipboard_schema() -> const char*;

  [[nodiscard]] static auto get_xml_field_name() -> const char*;

  [[nodiscard]] static auto get_number_of_columns() -> int;

  [[nodiscard]] static auto get_column_name(int column_number) -> const char*;

  [[nodiscard]] static auto get_cells_name() -> const char*;

  // the notes are edited in their own tables
  [[nodiscard]] static auto is_column_editable(int column_number) -> bool;

  // modulation columns get the modulation's values, or, without a
  // modulation, an unmodulated value, e.g. for an editor to start from
  [[nodiscard]] auto get_data(int column_number) const -> QVariant;

  // setting a modulation column of a chord without a modulation adds one
  void set_data(int column_number, const QVariant& new_value);

  // copying a modulation column from a chord without a modulation removes
  // this chord's modulation, so undoing an edit that added one removes it
  void copy_column_from(const Chord& template_row, int column_number);

  void column_to_xml(xmlNode& chord_node, int column_number) const;

  [[nodiscard]] auto operator==(const Chord& other) const -> bool = default;
};

[[nodiscard]] auto is_modulation_column(int column_number) -> bool;

// an empty chord that modulates if chord does, e.g. for deleting cells,
// which resets a modulation, but doesn't remove it
[[nodiscard]] auto make_empty_chord_like(const Chord& chord) -> Chord;

// applies the chord's modulation, if it has one
void modulate(PlayState& play_state, const Chord& chord);

void move_time(PlayState& play_state, const Chord& chord);

// steps play_state through chords [first_chord_number, end_chord_number),
// calling visit(chord_number, chord) once each chord has modulated
// play_state, before its time moves on. If visit returns a bool, false stops
// the walk at that chord, before its time moves on; returns whether every
// chord was visited
template <typename Visit>
auto walk_timeline(PlayState& play_state, const QList<Chord>& timeline,
                   const int first_chord_number, const int end_chord_number,
                   Visit visit) -> bool {
  for (auto chord_number = first_chord_number; chord_number < end_chord_number;
       ++chord_number) {
    const auto& chord = timeline.at(chord_number);
    modulate(play_state, chord);
    if constexpr (std::same_as<decltype(visit(chord_number, chord)), bool>) {
      if (!visit(chord_number, chord)) {
        return false;
      }
    } else {
      visit(chord_number, chord);
    }
    move_time(play_state, chord);
  }
  return true;
}
