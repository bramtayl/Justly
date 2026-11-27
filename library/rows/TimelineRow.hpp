#pragma once

#include <variant>

#include "rows/Chord.hpp"
#include "rows/Modulation.hpp"

struct PlayState;

// a row of the timeline: either a chord, or a modulation between chords
struct TimelineRow {
  std::variant<Chord, Modulation> content;

  void from_xml(xmlNode& node);

  [[nodiscard]] static auto get_clipboard_schema() -> const char*;

  // "chord" or "modulation"
  [[nodiscard]] auto get_xml_field_name() const -> const char*;

  [[nodiscard]] static auto get_number_of_columns() -> int;

  [[nodiscard]] static auto get_column_name(int column_number) -> const char*;

  [[nodiscard]] static auto get_cells_name() -> const char*;

  // whether any row can edit the column, e.g. to size its editor
  [[nodiscard]] static auto is_column_editable(int column_number) -> bool;

  // whether this row can edit the column: chords only use the beats column,
  // and modulations only use the modulation columns
  [[nodiscard]] auto is_cell_editable(int column_number) const -> bool;

  // empty for columns the row doesn't use
  [[nodiscard]] auto get_data(int column_number) const -> QVariant;

  void set_data(int column_number, const QVariant& new_value);

  // a template_row of the other kind replaces this row entirely, so pasting a
  // modulation over a chord turns it into a modulation, and undoing turns it
  // back
  void copy_column_from(const TimelineRow& template_row, int column_number);

  void column_to_xml(xmlNode& row_node, int column_number) const;

  [[nodiscard]] auto operator==(const TimelineRow& other) const
      -> bool = default;
};

// an empty row of the same kind as row
[[nodiscard]] auto make_empty_timeline_row_like(const TimelineRow& row)
    -> TimelineRow;

[[nodiscard]] inline auto get_chord_pointer(const TimelineRow& row)
    -> const Chord* {
  return std::get_if<Chord>(&row.content);
}

[[nodiscard]] inline auto get_chord_pointer(TimelineRow& row) -> Chord* {
  return std::get_if<Chord>(&row.content);
}

[[nodiscard]] inline auto get_modulation_pointer(const TimelineRow& row)
    -> const Modulation* {
  return std::get_if<Modulation>(&row.content);
}

[[nodiscard]] inline auto get_modulation_pointer(TimelineRow& row)
    -> Modulation* {
  return std::get_if<Modulation>(&row.content);
}

[[nodiscard]] inline auto is_chord(const TimelineRow& row) -> bool {
  return get_chord_pointer(row) != nullptr;
}

// only call this for a row that is a chord
[[nodiscard]] inline auto get_chord(const TimelineRow& row) -> const Chord& {
  return get_reference(get_chord_pointer(row));
}

// only call this for a row that is a chord
[[nodiscard]] inline auto get_chord(TimelineRow& row) -> Chord& {
  return get_reference(get_chord_pointer(row));
}

// the nearest chord in direction (1 or -1) from row_number, not including
// row_number itself, or -1 if there isn't one
[[nodiscard]] auto find_chord_number(const QList<TimelineRow>& timeline,
                                     int row_number, int direction) -> int;

// applies a modulation; chords don't change play_state
void modulate(PlayState& play_state, const TimelineRow& row);

// moves past a chord; modulations take no time
void move_time(PlayState& play_state, const TimelineRow& row);

// steps play_state through rows [first_row_number, end_row_number), calling
// visit(row_number, row) once each row has modulated play_state, before its
// time moves on. If visit returns a bool, false stops the walk at that row,
// before its time moves on; returns whether every row was visited
template <typename Visit>
auto walk_timeline(PlayState& play_state, const QList<TimelineRow>& timeline,
                   const int first_row_number, const int end_row_number,
                   Visit visit) -> bool {
  for (auto row_number = first_row_number; row_number < end_row_number;
       ++row_number) {
    const auto& row = timeline.at(row_number);
    modulate(play_state, row);
    if constexpr (std::same_as<decltype(visit(row_number, row)), bool>) {
      if (!visit(row_number, row)) {
        return false;
      }
    } else {
      visit(row_number, row);
    }
    move_time(play_state, row);
  }
  return true;
}
