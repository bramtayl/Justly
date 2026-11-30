#pragma once

#include <cstdint>

enum class RowType : std::uint8_t {
  timeline_type,
  pitched_note_type,
  unpitched_note_type,
  pitched_voice_type,
  unpitched_voice_type,
  section_type,
  arrangement_type
};

[[nodiscard]] inline auto is_note_type(const RowType row_type) -> bool {
  return row_type == RowType::pitched_note_type ||
         row_type == RowType::unpitched_note_type;
}

[[nodiscard]] inline auto is_voice_type(const RowType row_type) -> bool {
  return row_type == RowType::pitched_voice_type ||
         row_type == RowType::unpitched_voice_type;
}

// whether the table's rows are in the open section, and so have a place in
// its timeline
[[nodiscard]] inline auto is_section_timeline_type(const RowType row_type)
    -> bool {
  return row_type == RowType::timeline_type || is_note_type(row_type);
}
