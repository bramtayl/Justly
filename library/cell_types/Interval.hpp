#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QList>

#include "cell_types/Rational.hpp"

class QWidget;

static const auto OCTAVE_RATIO = 2.0;
static const auto MAX_OCTAVE = 20;

struct Interval {
  Rational ratio;
  int octave;

  explicit Interval(Rational ratio_input = Rational(1, 1),
                    int octave_input = 0);

  [[nodiscard]] auto operator==(const Interval& other_interval) const
      -> bool = default;

  [[nodiscard]] auto operator*(const Interval& other_interval) const
      -> Interval;

  [[nodiscard]] auto operator/(const Interval& other_interval) const
      -> Interval;

  Q_DECLARE_TR_FUNCTIONS(Interval)
};

Q_DECLARE_METATYPE(Interval);

struct NamedRatio {
  const char* name = "";
  Rational ratio;
};

static const auto MAJOR_THIRD_HALFSTEPS = 4;
static const auto PERFECT_FIFTH_HALFSTEPS = 7;

[[nodiscard]] auto get_just_scale() -> const QList<NamedRatio>&;

[[nodiscard]] auto interval_to_double(const Interval& interval) -> double;

[[nodiscard]] auto interval_to_qstring(const Interval& interval) -> QString;

void set_interval_from_xml(Interval& interval, xmlNode& node);

void maybe_add_interval_to_xml(xmlNode& node, const char* column_name,
                               const Interval& interval);

[[nodiscard]] auto check_interval(QWidget& parent_widget,
                                  const Interval& interval) -> bool;
