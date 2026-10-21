#pragma once

#include <cstdint>

enum class PlayheadTransition : std::uint8_t {
  // no transition in progress
  none,
  // hold scroll, move playhead
  left_of_center,
  // scroll right faster than playhead
  right_of_center,
};
