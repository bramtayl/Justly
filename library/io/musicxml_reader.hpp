#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QList>
#include <QtCore/QString>
#include <optional>

// an exact time or duration in quarter notes, as a reduced fraction whose
// numerator and denominator fit in an int
struct Quarters {
  qint64 numerator = 0;
  qint64 denominator = 1;

  // can't overflow, since both parts fit in an int
  [[nodiscard]] auto operator<(const Quarters& other) const -> bool {
    return numerator * other.denominator < other.numerator * denominator;
  }
  [[nodiscard]] auto operator==(const Quarters& other) const -> bool = default;
};

struct ScoreStaff {
  // staves of the same part share a part number
  int part_number = 0;
  QString part_name;
};

struct ScoreNote {
  Quarters time;
  Quarters duration;
  // indexes staves
  int staff = 0;
  bool is_pitched = true;
  QString instrument_name;
  // 0-based, like a soundfont's preset number
  std::optional<short> midi_program;
  // only for pitched notes. Sounding, so possibly outside the midi range
  int midi_number = 0;
  int septimal_quartertones = 0;
};

template <typename Value>
struct ScoreChange {
  Quarters time;
  Value value;
};

// a musicxml score as it plays: sounding pitches, repeats and jumps unrolled,
// and tied notes combined
struct ReadScore {
  QList<ScoreStaff> staves;
  // in staff order
  QList<ScoreNote> notes;
  // the tonic's pitch class, from 0 for C to 11 for B, which every pitched
  // staff shares
  QList<ScoreChange<int>> keys;
  // the written measure numbers, like "12" or "X1", of each measure as it
  // plays
  QList<ScoreChange<QString>> measure_numbers;
  // where in the score each measure of measure_numbers is, from 0, so jumps
  // are where a measure isn't the one after the measure before
  QList<int> measure_indexes;
  // in quarter notes per minute
  QList<ScoreChange<double>> tempos;
  // empty if the score was read
  QString error;

  Q_DECLARE_TR_FUNCTIONS(ReadScore)
};

// reads a .musicxml file, or a compressed .mxl file
[[nodiscard]] auto read_musicxml(const QString& filename) -> ReadScore;
