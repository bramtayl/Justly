#pragma once

#include <cstdint>

// like the timeline's, the modulation columns come first, and are shown
// grouped together
enum class ArrangementColumn : std::uint8_t {
  interval_column,
  velocity_ratio_column,
  tempo_ratio_column,
  words_column,
  section_name_column,
  chords_column,
  number_of_columns
};
