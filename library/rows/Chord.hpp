#pragma once

#include "rows/PitchedNote.hpp"
#include "rows/UnpitchedNote.hpp"

// notes that start together, and the beats until the next chord starts
struct Chord {
  Rational beats;
  QList<PitchedNote> pitched_notes;
  QList<UnpitchedNote> unpitched_notes;

  [[nodiscard]] auto operator==(const Chord& other) const -> bool = default;
};
