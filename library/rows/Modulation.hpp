#pragma once

#include <QtCore/QString>

#include "cell_types/Interval.hpp"
#include "cell_types/Rational.hpp"

// changes the key, velocity, and tempo for everything after it; takes no time
struct Modulation {
  Interval interval;
  Rational velocity_ratio;
  Rational tempo_ratio;
  QString words;

  [[nodiscard]] auto operator==(const Modulation& other_modulation) const
      -> bool = default;
};
