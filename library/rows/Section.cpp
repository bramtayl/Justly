#include "rows/Section.hpp"

#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/SectionColumn.hpp"
#include "common/helpers.hpp"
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

auto Section::get_clipboard_schema() -> const char* { return ""; }

auto Section::get_xml_field_name() -> const char* { return "section"; }

auto Section::get_number_of_columns() -> int {
  return static_cast<int>(SectionColumn::number_of_columns);
}

auto Section::get_column_name(const int column_number) -> const char* {
  switch (static_cast<SectionColumn>(column_number)) {
    case SectionColumn::name_column:
      return "Name";
    case SectionColumn::chords_column:
      return "Chords";
    case SectionColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

auto Section::get_cells_name() -> const char* { return "sections"; }

auto Section::is_column_editable(const int column_number) -> bool {
  return column_number == static_cast<int>(SectionColumn::name_column);
}

auto Section::get_data(const int column_number) const -> QVariant {
  switch (static_cast<SectionColumn>(column_number)) {
    case SectionColumn::name_column:
      return name;
    case SectionColumn::chords_column:
      return timeline.size();
    case SectionColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

void Section::set_data(const int column_number, const QVariant& new_value) {
  Q_ASSERT(column_number == static_cast<int>(SectionColumn::name_column));
  name = variant_to<QString>(new_value);
}

void Section::copy_column_from(const Section& template_row,
                               const int column_number) {
  switch (static_cast<SectionColumn>(column_number)) {
    case SectionColumn::name_column:
      name = template_row.name;
      return;
    case SectionColumn::chords_column:
      timeline = template_row.timeline;
      return;
    case SectionColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

void Section::column_to_xml(xmlNode& section_node,
                            const int column_number) const {
  switch (static_cast<SectionColumn>(column_number)) {
    case SectionColumn::name_column:
      maybe_add_qstring_to_xml(section_node, "name", name);
      return;
    case SectionColumn::chords_column:
      maybe_set_xml_rows(section_node, "timeline", timeline);
      return;
    case SectionColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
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

auto ArrangementRow::get_clipboard_schema() -> const char* {
  return "arrangement_clipboard.xsd";
}

auto ArrangementRow::get_xml_field_name() -> const char* {
  return "arrangement_row";
}

auto ArrangementRow::get_number_of_columns() -> int {
  return static_cast<int>(ArrangementColumn::number_of_columns);
}

auto ArrangementRow::get_column_name(const int column_number) -> const char* {
  switch (static_cast<ArrangementColumn>(column_number)) {
    case ArrangementColumn::interval_column:
      return "Interval";
    case ArrangementColumn::velocity_ratio_column:
      return "Velocity ratio";
    case ArrangementColumn::tempo_ratio_column:
      return "Tempo ratio";
    case ArrangementColumn::words_column:
      return "Words";
    case ArrangementColumn::section_name_column:
      return "Section";
    case ArrangementColumn::chords_column:
      return "Chords";
    case ArrangementColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

auto ArrangementRow::get_cells_name() -> const char* { return "arrangement"; }

auto ArrangementRow::is_column_editable(const int column_number) -> bool {
  return column_number != static_cast<int>(ArrangementColumn::chords_column);
}

auto ArrangementRow::get_data(const int column_number) const -> QVariant {
  switch (static_cast<ArrangementColumn>(column_number)) {
    case ArrangementColumn::interval_column:
      return QVariant::fromValue(modulation.interval);
    case ArrangementColumn::velocity_ratio_column:
      return QVariant::fromValue(modulation.velocity_ratio);
    case ArrangementColumn::tempo_ratio_column:
      return QVariant::fromValue(modulation.tempo_ratio);
    case ArrangementColumn::words_column:
      return modulation.words;
    case ArrangementColumn::section_name_column:
      return section_name;
    case ArrangementColumn::chords_column:
      return {};
    case ArrangementColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

void ArrangementRow::set_data(const int column_number,
                              const QVariant& new_value) {
  switch (static_cast<ArrangementColumn>(column_number)) {
    case ArrangementColumn::interval_column:
      modulation.interval = variant_to<Interval>(new_value);
      return;
    case ArrangementColumn::velocity_ratio_column:
      modulation.velocity_ratio = variant_to<Rational>(new_value);
      return;
    case ArrangementColumn::tempo_ratio_column:
      modulation.tempo_ratio = variant_to<Rational>(new_value);
      return;
    case ArrangementColumn::words_column:
      modulation.words = variant_to<QString>(new_value);
      return;
    case ArrangementColumn::section_name_column:
      section_name = variant_to<QString>(new_value);
      return;
    case ArrangementColumn::chords_column:
    case ArrangementColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

void ArrangementRow::copy_column_from(const ArrangementRow& template_row,
                                      const int column_number) {
  if (column_number != static_cast<int>(ArrangementColumn::chords_column)) {
    set_data(column_number, template_row.get_data(column_number));
  }
}

void ArrangementRow::column_to_xml(xmlNode& row_node,
                                   const int column_number) const {
  switch (static_cast<ArrangementColumn>(column_number)) {
    case ArrangementColumn::interval_column:
      maybe_add_modulation_field_to_xml(row_node, modulation,
                                        ModulationField::interval_field);
      return;
    case ArrangementColumn::velocity_ratio_column:
      maybe_add_modulation_field_to_xml(row_node, modulation,
                                        ModulationField::velocity_ratio_field);
      return;
    case ArrangementColumn::tempo_ratio_column:
      maybe_add_modulation_field_to_xml(row_node, modulation,
                                        ModulationField::tempo_ratio_field);
      return;
    case ArrangementColumn::words_column:
      maybe_add_modulation_field_to_xml(row_node, modulation,
                                        ModulationField::words_field);
      return;
    case ArrangementColumn::section_name_column:
      set_xml_string(row_node, "section_name", section_name.toStdString());
      return;
    case ArrangementColumn::chords_column:
      return;
    case ArrangementColumn::number_of_columns:
      break;
  }
  Q_UNREACHABLE();
}

auto get_default_section_name() -> QString { return Section::tr("A"); }

auto get_new_section_name(const QList<Section>& sections) -> QString {
  for (auto letter = 'A'; letter <= 'Z'; ++letter) {
    const auto name = QString(QChar(letter));
    if (get_section_number(sections, name) < 0) {
      return name;
    }
  }
  return get_unused_name(sections, get_default_section_name());
}

auto get_section_number(const QList<Section>& sections,
                        const QString& section_name) -> int {
  const auto section_iterator = get_named_index(sections, section_name);
  if (section_iterator == sections.cend()) {
    return -1;
  }
  return static_cast<int>(section_iterator - sections.cbegin());
}
