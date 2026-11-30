#pragma once

#include <QtCore/QCoreApplication>

#include "rows/Chord.hpp"

// a named run of chords, which the arrangement can play any number of times
struct Section {
  QString name;
  QList<Chord> timeline;

  // reads a <section>
  void from_xml(xmlNode& section_node);

  // adds a <section> to sections_node
  void to_xml(xmlNode& sections_node) const;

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

  // reads an <arrangement_row>
  void from_xml(xmlNode& row_node);

  // adds an <arrangement_row> to arrangement_node
  void to_xml(xmlNode& arrangement_node) const;

  [[nodiscard]] auto operator==(const ArrangementRow& other_row) const
      -> bool = default;
};

// e.g. "A"
[[nodiscard]] auto get_default_section_name() -> QString;

// the index of the section named section_name, or -1 if there isn't one
[[nodiscard]] auto get_section_number(const QList<Section>& sections,
                                      const QString& section_name) -> int;
