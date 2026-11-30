#include "rows/Section.hpp"

#include "io/XMLChildren.hpp"
#include "io/xml_helpers.hpp"
#include "rows/Row.hpp"

void Section::from_xml(xmlNode& section_node) {
  for (auto& field_node : get_xml_children(section_node)) {
    const auto name_of_field = get_xml_name(field_node);
    if (name_of_field == "name") {
      name = get_qstring_content(field_node);
    } else {
      Q_ASSERT(name_of_field == "timeline");
      xml_to_rows(timeline, field_node);
    }
  }
}

void Section::to_xml(xmlNode& sections_node) const {
  auto& section_node = get_new_child(sections_node, "section");
  maybe_add_qstring_to_xml(section_node, "name", name);
  maybe_set_xml_rows(section_node, "timeline", timeline);
}

void ArrangementRow::from_xml(xmlNode& row_node) {
  for (auto& field_node : get_xml_children(row_node)) {
    const auto name_of_field = get_xml_name(field_node);
    if (name_of_field == "modulation") {
      modulation_from_xml(modulation, field_node);
    } else {
      Q_ASSERT(name_of_field == "section_name");
      section_name = get_qstring_content(field_node);
    }
  }
}

void ArrangementRow::to_xml(xmlNode& arrangement_node) const {
  auto& row_node = get_new_child(arrangement_node, "arrangement_row");
  maybe_add_modulation_to_xml(row_node, modulation);
  set_xml_string(row_node, "section_name", section_name.toStdString());
}

auto get_default_section_name() -> QString { return Section::tr("A"); }

auto get_section_number(const QList<Section>& sections,
                        const QString& section_name) -> int {
  const auto section_iterator = std::ranges::find_if(
      sections, [&section_name](const Section& section) -> bool {
        return section.name == section_name;
      });
  if (section_iterator == sections.cend()) {
    return -1;
  }
  return static_cast<int>(section_iterator - sections.cbegin());
}
