#pragma once

#include <libxml/tree.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QList>
#include <QtCore/QString>
#include <cstdint>
#include <optional>

enum class Jump : std::uint8_t { none, da_capo, dal_segno };

// the repeat, ending, and jump marks of one measure, gathered from every part,
// since jumps are often only written in the top part but every part follows
// them. Repeats, endings, and jumps are taken at the end of their measure
struct MeasureMarks {
  bool forward_repeat = false;
  // how many times the passes ending here play, or 0 for no backward repeat
  int backward_repeat_times = 0;
  // the passes that play the ending starting here, or empty if none starts
  QList<int> ending_numbers;
  // the last measure of an ending, from its stop or discontinue
  bool ending_stops = false;
  bool segno = false;
  // where to-coda goes
  bool coda = false;
  bool to_coda = false;
  bool fine = false;
  Jump jump = Jump::none;
};

// unrolling a repeat copies its measures this many times at most
const auto MAX_REPEAT_TIMES = 100;

struct ReadMeasureMarks {
  // one for each measure index, from every part
  QList<MeasureMarks> measures;
  // empty if the marks were read
  QString error;

  Q_DECLARE_TR_FUNCTIONS(ReadMeasureMarks)
};

// reads the marks from a score-partwise root. Jumps, segnos, codas, and fines
// come from symbols, words like "D.S. al Coda", and sound attributes. When no
// measure says "To Coda", the first of two or more codas is where to-coda goes
[[nodiscard]] auto read_measure_marks(xmlNode& score) -> ReadMeasureMarks;

// the indexes of measures in the order they play, or nullopt if they can't be
// followed. After a jump, repeats aren't taken again, only the last ending of
// each set plays, fine ends the score, and to-coda goes to the next coda.
// Each jump is taken once
[[nodiscard]] auto get_measure_order(const QList<MeasureMarks>& measures)
    -> std::optional<QList<int>>;
