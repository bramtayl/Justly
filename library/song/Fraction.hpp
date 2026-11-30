#pragma once

#include <QtCore/QtGlobal>
#include <limits>
#include <numeric>
#include <optional>

#include "cell_types/Rational.hpp"

// exact time, which, unlike a Rational, can have any numerator and
// denominator, e.g. to add up beats
struct Fraction {
  qint64 numerator = 0;
  qint64 denominator = 1;
};

[[nodiscard]] inline auto make_fraction(const qint64 numerator,
                                        const qint64 denominator) -> Fraction {
  Q_ASSERT(denominator > 0);
  const auto common_divisor = std::gcd(numerator, denominator);
  if (common_divisor == 0) {
    return {};
  }
  return {.numerator = numerator / common_divisor,
          .denominator = denominator / common_divisor};
}

[[nodiscard]] inline auto to_fraction(const Rational& rational) -> Fraction {
  return make_fraction(rational.numerator, rational.denominator);
}

[[nodiscard]] inline auto operator+(const Fraction& first,
                                    const Fraction& second) -> Fraction {
  return make_fraction(first.numerator * second.denominator +
                           second.numerator * first.denominator,
                       first.denominator * second.denominator);
}

[[nodiscard]] inline auto operator-(const Fraction& first,
                                    const Fraction& second) -> Fraction {
  return make_fraction(first.numerator * second.denominator -
                           second.numerator * first.denominator,
                       first.denominator * second.denominator);
}

[[nodiscard]] inline auto operator<(const Fraction& first,
                                    const Fraction& second) -> bool {
  return first.numerator * second.denominator <
         second.numerator * first.denominator;
}

[[nodiscard]] inline auto operator==(const Fraction& first,
                                     const Fraction& second) -> bool {
  // fractions are always reduced
  return first.numerator == second.numerator &&
         first.denominator == second.denominator;
}

// for beats in a voice timeline, which only shows them, so they don't have
// to be writable
[[nodiscard]] inline auto to_shown_rational(const Fraction& fraction)
    -> Rational {
  Q_ASSERT(fraction.numerator > 0);
  Q_ASSERT(fraction.numerator <= std::numeric_limits<int>::max());
  Q_ASSERT(fraction.denominator <= std::numeric_limits<int>::max());
  return Rational(static_cast<int>(fraction.numerator),
                  static_cast<int>(fraction.denominator));
}

// nullopt unless the fraction is positive and can be written as a ratio
[[nodiscard]] inline auto to_writable_rational(const Fraction& fraction)
    -> std::optional<Rational> {
  if (fraction.numerator <= 0 || fraction.numerator > MAX_NUMERATOR ||
      fraction.denominator > MAX_DENOMINATOR) {
    return std::nullopt;
  }
  return Rational(static_cast<int>(fraction.numerator),
                  static_cast<int>(fraction.denominator));
}

// nullopt if the product's numerator or denominator would be too big to fit
// in an int, which keeps later products from overflowing
[[nodiscard]] inline auto multiply_fractions(const Fraction& first,
                                             const Fraction& second)
    -> std::optional<Fraction> {
  const auto product = make_fraction(first.numerator * second.numerator,
                                     first.denominator * second.denominator);
  if (std::abs(product.numerator) > std::numeric_limits<int>::max() ||
      product.denominator > std::numeric_limits<int>::max()) {
    return std::nullopt;
  }
  return product;
}

// the inverse of a non-zero fraction
[[nodiscard]] inline auto invert_fraction(const Fraction& fraction)
    -> Fraction {
  Q_ASSERT(fraction.numerator != 0);
  return fraction.numerator > 0
             ? make_fraction(fraction.denominator, fraction.numerator)
             : make_fraction(-fraction.denominator, -fraction.numerator);
}
