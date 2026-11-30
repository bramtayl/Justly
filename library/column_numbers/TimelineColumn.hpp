#pragma once

#include <cstdint>

// the modulation columns come first, and are shown grouped together
enum class TimelineColumn : std::uint8_t {
  interval_column,
  velocity_ratio_column,
  tempo_ratio_column,
  words_column,
  beats_column,
  pitched_notes_column,
  unpitched_notes_column,
  number_of_columns
};
