#pragma once

#include <QtCore/QString>
#include <cstdint>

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

enum class ModulationField : std::uint8_t {
  interval_field,
  velocity_ratio_field,
  tempo_ratio_field,
  words_field
};

// first, then second: the intervals and ratios multiply, and the words are
// second's
[[nodiscard]] auto combine_modulations(const Modulation& first,
                                       const Modulation& second) -> Modulation;

// reads a <modulation>
void modulation_from_xml(Modulation& modulation, xmlNode& modulation_node);

// adds the field to node's <modulation>, adding that first if node doesn't
// have one yet, unless the field is its default
void maybe_add_modulation_field_to_xml(xmlNode& node,
                                       const Modulation& modulation,
                                       ModulationField field);

// adds a <modulation> to node with every field that isn't its default, if any
void maybe_add_modulation_to_xml(xmlNode& node, const Modulation& modulation);
