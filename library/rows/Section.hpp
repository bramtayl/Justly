#pragma once

#include <QtCore/QCoreApplication>

#include "rows/Chord.hpp"

// a named run of chords, which the arrangement can play any number of times
struct Section {
  QString name;
  QList<Chord> timeline;

  void from_xml(xmlNode& section_node);

  // sections can't be copied, since the open section's chords aren't in its
  // row; see Song::sections
  [[nodiscard]] static auto get_clipboard_schema() -> const char*;

  [[nodiscard]] static auto get_xml_field_name() -> const char*;

  [[nodiscard]] static auto get_number_of_columns() -> int;

  [[nodiscard]] static auto get_column_name(int column_number) -> const char*;

  [[nodiscard]] static auto get_cells_name() -> const char*;

  // the chords are edited in the timeline
  [[nodiscard]] static auto is_column_editable(int column_number) -> bool;

  [[nodiscard]] auto get_data(int column_number) const -> QVariant;

  void set_data(int column_number, const QVariant& new_value);

  void copy_column_from(const Section& template_row, int column_number);

  void column_to_xml(xmlNode& section_node, int column_number) const;

  [[nodiscard]] auto operator==(const Section& other_section) const
      -> bool = default;

  Q_DECLARE_TR_FUNCTIONS(Section)
};

// plays a section, after modulating the way a chord does. Like a chord's, the
// modulation lasts after the section, so a section that ends in a different
// key than it started plays from that key the next time
struct ArrangementRow {
  Modulation modulation;
  QString section_name;

  void from_xml(xmlNode& row_node);

  [[nodiscard]] static auto get_clipboard_schema() -> const char*;

  [[nodiscard]] static auto get_xml_field_name() -> const char*;

  [[nodiscard]] static auto get_number_of_columns() -> int;

  [[nodiscard]] static auto get_column_name(int column_number) -> const char*;

  [[nodiscard]] static auto get_cells_name() -> const char*;

  // the section's chords are edited in the timeline
  [[nodiscard]] static auto is_column_editable(int column_number) -> bool;

  // empty for the chords column; see ArrangementModel
  [[nodiscard]] auto get_data(int column_number) const -> QVariant;

  void set_data(int column_number, const QVariant& new_value);

  // the chords column isn't the row's, so copying it does nothing
  void copy_column_from(const ArrangementRow& template_row, int column_number);

  void column_to_xml(xmlNode& row_node, int column_number) const;

  [[nodiscard]] auto operator==(const ArrangementRow& other_row) const
      -> bool = default;
};

// e.g. "A"
[[nodiscard]] auto get_default_section_name() -> QString;

// the first of "A" to "Z" no section has, or else a numbered "A"
[[nodiscard]] auto get_new_section_name(const QList<Section>& sections)
    -> QString;

// the index of the section named section_name, or -1 if there isn't one
[[nodiscard]] auto get_section_number(const QList<Section>& sections,
                                      const QString& section_name) -> int;
