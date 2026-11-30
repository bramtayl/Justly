#include "rows/Modulation.hpp"

#include "io/XMLChildren.hpp"
#include "io/xml_helpers.hpp"
#include "rows/Row.hpp"

namespace {

// node's <modulation>, added if it isn't there yet
[[nodiscard]] auto get_modulation_node(xmlNode& node) -> xmlNode& {
  for (auto& field_node : get_xml_children(node)) {
    if (get_xml_name(field_node) == "modulation") {
      return field_node;
    }
  }
  return get_new_child(node, "modulation");
}

}  // namespace

auto combine_modulations(const Modulation& first, const Modulation& second)
    -> Modulation {
  return {.interval = first.interval * second.interval,
          .velocity_ratio = first.velocity_ratio * second.velocity_ratio,
          .tempo_ratio = first.tempo_ratio * second.tempo_ratio,
          .words = second.words};
}

void modulation_from_xml(Modulation& modulation, xmlNode& modulation_node) {
  for (auto& field_node : get_xml_children(modulation_node)) {
    const auto name = get_xml_name(field_node);
    if (name == "interval") {
      set_interval_from_xml(modulation.interval, field_node);
    } else if (name == "velocity_ratio") {
      set_rational_from_xml(modulation.velocity_ratio, field_node);
    } else if (name == "tempo_ratio") {
      set_rational_from_xml(modulation.tempo_ratio, field_node);
    } else {
      Q_ASSERT(name == "words");
      modulation.words = get_qstring_content(field_node);
    }
  }
}

void maybe_add_modulation_field_to_xml(xmlNode& node,
                                       const Modulation& modulation,
                                       const ModulationField field) {
  static const Modulation unmodulated;
  switch (field) {
    case ModulationField::interval_field:
      if (modulation.interval != unmodulated.interval) {
        maybe_add_interval_to_xml(get_modulation_node(node), "interval",
                                  modulation.interval);
      }
      return;
    case ModulationField::velocity_ratio_field:
      if (modulation.velocity_ratio != unmodulated.velocity_ratio) {
        maybe_add_rational_to_xml(get_modulation_node(node), "velocity_ratio",
                                  modulation.velocity_ratio);
      }
      return;
    case ModulationField::tempo_ratio_field:
      if (modulation.tempo_ratio != unmodulated.tempo_ratio) {
        maybe_add_rational_to_xml(get_modulation_node(node), "tempo_ratio",
                                  modulation.tempo_ratio);
      }
      return;
    case ModulationField::words_field:
      if (!modulation.words.isEmpty()) {
        maybe_add_qstring_to_xml(get_modulation_node(node), "words",
                                 modulation.words);
      }
      return;
  }
  Q_UNREACHABLE();
}

void maybe_add_modulation_to_xml(xmlNode& node, const Modulation& modulation) {
  for (const auto field :
       {ModulationField::interval_field, ModulationField::velocity_ratio_field,
        ModulationField::tempo_ratio_field, ModulationField::words_field}) {
    maybe_add_modulation_field_to_xml(node, modulation, field);
  }
}
