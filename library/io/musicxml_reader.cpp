#include "io/musicxml_reader.hpp"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QMap>
#include <QtCore/QRegularExpression>
#include <algorithm>
#include <cmath>
#include <numeric>

#include "io/XMLChildren.hpp"
#include "io/XMLDocument.hpp"
#include "io/XMLValidator.hpp"
#include "io/measure_order.hpp"
#include "io/xml_helpers.hpp"
#include "io/zip_reader.hpp"

namespace {

// thrown while reading, and caught by read_musicxml
struct ScoreError {
  QString message;
};

const qint64 MAX_PART = std::numeric_limits<int>::max();
const auto HALFSTEPS_PER_OCTAVE = 12;
const auto FIFTH_HALFSTEPS = 7;
// further than any note can be transposed and stay in the midi range
const auto MAX_TRANSPOSITION = 1000;
const qsizetype MAX_DECIMAL_DIGITS = 9;
const auto DECIMAL_BASE = 10;

auto get_attribute_qstring(const xmlNode& node, const char* const name)
    -> QString {
  return QString::fromStdString(get_maybe_attribute(node, name).value_or(""));
}

auto find_child(xmlNode& node, const char* const name) -> xmlNode* {
  for (auto& child : get_xml_children(node)) {
    if (get_xml_name(child) == name) {
      return &child;
    }
  }
  return nullptr;
}

auto get_child_text(xmlNode& node, const char* const name) -> QString {
  auto* const child_pointer = find_child(node, name);
  return child_pointer == nullptr ? QString()
                                  : get_qstring_content(*child_pointer);
}

// the double in text, or nullopt if it isn't one
auto to_maybe_double(const QString& text) -> std::optional<double> {
  auto is_double = false;
  const auto value = text.trimmed().toDouble(&is_double);
  if (!is_double || !std::isfinite(value)) {
    return std::nullopt;
  }
  return value;
}

auto is_whole(const double value) -> bool { return value == std::round(value); }

auto positive_modulo(const qint64 value, const int modulus) -> int {
  return static_cast<int>(((value % modulus) + modulus) % modulus);
}

// exact arithmetic on quarters, which reports a rhythm too long or too fine
// as an error in the measure being read
struct QuartersMath {
  QString measure_number;

  [[nodiscard]] auto make(const qint64 numerator,
                          const qint64 denominator) const -> Quarters {
    Q_ASSERT(denominator != 0);
    const auto divisor = std::gcd(numerator, denominator);
    auto reduced_numerator = numerator / divisor;
    auto reduced_denominator = denominator / divisor;
    if (reduced_denominator < 0) {
      reduced_numerator = -reduced_numerator;
      reduced_denominator = -reduced_denominator;
    }
    if (reduced_numerator > MAX_PART || reduced_numerator < -MAX_PART ||
        reduced_denominator > MAX_PART) {
      throw get_rhythm_error();
    }
    return {.numerator = reduced_numerator,
            .denominator = reduced_denominator};
  }

  [[nodiscard]] auto plus(const Quarters& first, const Quarters& second) const
      -> Quarters {
    return make(first.numerator * second.denominator +
                    second.numerator * first.denominator,
                first.denominator * second.denominator);
  }

  [[nodiscard]] auto minus(const Quarters& first, const Quarters& second) const
      -> Quarters {
    return plus(first, {.numerator = -second.numerator,
                        .denominator = second.denominator});
  }

  [[nodiscard]] auto divided(const Quarters& first,
                             const Quarters& second) const -> Quarters {
    Q_ASSERT(second.numerator != 0);
    return make(first.numerator * second.denominator,
                first.denominator * second.numerator);
  }

  // an xs:decimal, like "1.5", or nullopt if text isn't one
  [[nodiscard]] auto parse(const QString& text) const
      -> std::optional<Quarters> {
    static const QRegularExpression DECIMAL(
        R"(^\s*([+-]?)(\d*)(?:\.(\d*))?\s*$)");
    const auto match = DECIMAL.match(text);
    if (!match.hasMatch() ||
        (match.capturedLength(2) == 0 && match.capturedLength(3) == 0)) {
      return std::nullopt;
    }
    auto whole_digits = match.captured(2);
    auto fraction_digits = match.captured(3);
    while (fraction_digits.endsWith('0')) {
      fraction_digits.chop(1);
    }
    auto digits = whole_digits + fraction_digits;
    while (digits.startsWith('0')) {
      digits.remove(0, 1);
    }
    if (digits.size() > MAX_DECIMAL_DIGITS ||
        fraction_digits.size() > MAX_DECIMAL_DIGITS) {
      throw get_rhythm_error();
    }
    qint64 denominator = 1;
    for (auto index = 0; index < fraction_digits.size(); ++index) {
      denominator *= DECIMAL_BASE;
    }
    const auto numerator = digits.isEmpty() ? 0 : digits.toLongLong();
    return make(match.captured(1) == "-" ? -numerator : numerator,
                denominator);
  }

  [[nodiscard]] auto get_rhythm_error() const -> ScoreError {
    return {ReadScore::tr("A rhythm in measure %1 is too long or too fine to "
                          "write as a ratio")
                .arg(measure_number)};
  }
};

auto get_unfollowable_error() -> ScoreError {
  return {ReadScore::tr(
      "The score's repeats, endings, or jumps can't be followed")};
}

struct Instrument {
  QString id;
  QString name;
};

struct PartInfo {
  QString name;
  QList<Instrument> instruments;
  // 0-based
  QHash<QString, short> midi_programs;
};

struct Transposition {
  qint64 chromatic = 0;
  int octave_change = 0;
};

// the chromatic alteration and septimal quartertones an arrow accidental
// marks. Arrows mark Johnston's 7 (down) and el (up)
struct Spelling {
  int alter = 0;
  int septimal_quartertones = 0;
};

// an accidental lasts until the end of its measure, for notes on the same
// staff, step, and octave
struct WrittenPitch {
  int staff = 0;
  QChar step;
  int octave = 0;

  [[nodiscard]] auto operator==(const WrittenPitch& other) const
      -> bool = default;
};

auto qHash(const WrittenPitch& pitch, const size_t seed = 0) -> size_t {
  return qHashMulti(seed, pitch.staff, pitch.step, pitch.octave);
}

auto get_chromatic_alter(const QString& accidental) -> std::optional<int> {
  static const QHash<QString, int> ALTERS = {
      {"flat-flat", -2}, {"flat", -1},         {"natural", 0},
      {"sharp", 1},      {"double-sharp", 2},  {"sharp-sharp", 2},
      {"natural-flat", -1}, {"natural-sharp", 1}};
  const auto found = ALTERS.constFind(accidental);
  if (found == ALTERS.cend()) {
    return std::nullopt;
  }
  return found.value();
}

auto get_arrow_spelling(const QString& accidental) -> std::optional<Spelling> {
  static const QHash<QString, int> ARROW_ALTERS = {
      {"flat-flat", -2}, {"flat", -1},        {"natural", 0},
      {"sharp", 1},      {"double-sharp", 2}, {"sharp-sharp", 2}};
  for (const auto& [suffix, septimal_quartertones] :
       {std::pair{QString("-down"), -1}, std::pair{QString("-up"), 1}}) {
    if (accidental.endsWith(suffix)) {
      const auto found =
          ARROW_ALTERS.constFind(accidental.chopped(suffix.size()));
      if (found != ARROW_ALTERS.cend()) {
        return Spelling{.alter = found.value(),
                        .septimal_quartertones = septimal_quartertones};
      }
    }
  }
  return std::nullopt;
}

auto get_step_halfsteps(const QChar step) -> std::optional<int> {
  static const QHash<QChar, int> HALFSTEPS = {{'C', 0}, {'D', 2}, {'E', 4},
                                              {'F', 5}, {'G', 7}, {'A', 9},
                                              {'B', 11}};
  const auto found = HALFSTEPS.constFind(step);
  if (found == HALFSTEPS.cend()) {
    return std::nullopt;
  }
  return found.value();
}

// the quarter notes in a beat unit, like 1 for "quarter"
auto get_beat_unit_quarters(const QString& beat_unit) -> std::optional<double> {
  static const QHash<QString, double> QUARTERS = {
      {"maxima", 32},    {"long", 16},          {"breve", 8},
      {"whole", 4},      {"half", 2},           {"quarter", 1},
      {"eighth", 0.5},   {"16th", 0.25},        {"32nd", 0.125},
      {"64th", 0.0625},  {"128th", 0.03125},    {"256th", 0.015625},
      {"512th", 0.0078125}, {"1024th", 0.00390625}};
  const auto found = QUARTERS.constFind(beat_unit.trimmed());
  if (found == QUARTERS.cend()) {
    return std::nullopt;
  }
  return found.value();
}

// in quarter notes per minute, or nullopt if it doesn't say, like "c. 40", or
// is an equation between two beat units
auto read_metronome(xmlNode& metronome) -> std::optional<double> {
  std::optional<double> beat_quarters;
  std::optional<double> per_minute;
  auto dot_value = 0.5;
  for (auto& child : get_xml_children(metronome)) {
    const auto name = get_xml_name(child);
    if (name == "beat-unit") {
      if (beat_quarters.has_value()) {
        return std::nullopt;
      }
      beat_quarters = get_beat_unit_quarters(get_qstring_content(child));
      if (!beat_quarters.has_value()) {
        return std::nullopt;
      }
    } else if (name == "beat-unit-dot" && beat_quarters.has_value()) {
      // each dot adds half as much as the one before
      *beat_quarters += *beat_quarters * dot_value;
      dot_value /= 2;
    } else if (name == "per-minute") {
      per_minute = to_maybe_double(get_qstring_content(child));
    }
  }
  if (!beat_quarters.has_value() || !per_minute.has_value()) {
    return std::nullopt;
  }
  return *beat_quarters * *per_minute;
}

auto read_sound_tempo(const xmlNode& sound) -> std::optional<double> {
  const auto maybe_tempo = to_maybe_double(get_attribute_qstring(sound, "tempo"));
  // a tempo of 0 doesn't say anything
  if (!maybe_tempo.has_value() || *maybe_tempo == 0) {
    return std::nullopt;
  }
  return maybe_tempo;
}

// the sound's tempo is how fast it plays, so it wins over a metronome mark
auto read_direction_tempo(xmlNode& direction) -> std::optional<double> {
  std::optional<double> metronome_tempo;
  std::optional<double> sound_tempo;
  for (auto& child : get_xml_children(direction)) {
    const auto name = get_xml_name(child);
    if (name == "direction-type") {
      auto* const metronome_pointer = find_child(child, "metronome");
      if (metronome_pointer != nullptr && !metronome_tempo.has_value()) {
        metronome_tempo = read_metronome(*metronome_pointer);
      }
    } else if (name == "sound") {
      sound_tempo = read_sound_tempo(child);
    }
  }
  return sound_tempo.has_value() ? sound_tempo : metronome_tempo;
}

struct WrittenNote {
  Quarters offset;
  Quarters duration;
  // 1-based, within the part
  int staff = 1;
  QString voice;
  bool is_pitched = true;
  QString instrument_id;
  bool tie_start = false;
  bool tie_stop = false;
  // for pitched notes
  QChar step;
  int octave = 0;
  std::optional<double> alter;
  QString accidental;
  Transposition transposition;
  // filled in by spell_measure
  int midi_number = 0;
  int septimal_quartertones = 0;
};

struct KeyChange {
  Quarters offset;
  // 1-based, or 0 for every staff of the part
  int staff = 0;
  int tonic = 0;
};

struct WrittenMeasure {
  QString number;
  Quarters length;
  QList<WrittenNote> notes;
  QList<KeyChange> keys;
  QList<ScoreChange<double>> tempos;
};

struct WrittenPart {
  PartInfo info;
  int number_of_staves = 1;
  QList<WrittenMeasure> measures;
};

class PartReader {
 public:
  explicit PartReader(PartInfo info_input) { part.info = std::move(info_input); }

  auto read(xmlNode& part_node) -> WrittenPart {
    auto measure_index = 0;
    for (auto& measure_node : get_xml_children(part_node)) {
      if (get_xml_name(measure_node) == "measure") {
        read_measure(measure_node, measure_index);
        ++measure_index;
      }
    }
    return std::move(part);
  }

 private:
  WrittenPart part;
  QuartersMath math;
  Quarters divisions{.numerator = 1, .denominator = 1};
  // by staff, or 0 for every staff
  QHash<int, Transposition> transpositions;
  // the arrow spelling of each tie in progress
  QHash<WrittenPitch, std::optional<Spelling>> tied_spellings;

  [[nodiscard]] auto get_transposition(const int staff) const
      -> Transposition {
    return transpositions.value(staff, transpositions.value(0));
  }

  [[nodiscard]] auto read_duration(xmlNode& node) const -> Quarters {
    const auto maybe_duration = math.parse(get_child_text(node, "duration"));
    if (!maybe_duration.has_value() || maybe_duration->numerator < 0) {
      return {};
    }
    return math.divided(*maybe_duration, divisions);
  }

  void read_transpose(xmlNode& transpose) {
    Transposition transposition;
    const auto maybe_chromatic =
        to_maybe_double(get_child_text(transpose, "chromatic"));
    if (maybe_chromatic.has_value()) {
      if (!is_whole(*maybe_chromatic)) {
        throw ScoreError{
            ReadScore::tr("The transposition in measure %1 isn't a whole "
                          "number of half steps")
                .arg(math.measure_number)};
      }
      transposition.chromatic = static_cast<qint64>(std::clamp(
          *maybe_chromatic, -1.0 * MAX_TRANSPOSITION, 1.0 * MAX_TRANSPOSITION));
    }
    transposition.octave_change = std::clamp(
        get_child_text(transpose, "octave-change").toInt(),
        -MAX_TRANSPOSITION, MAX_TRANSPOSITION);
    transpositions[get_attribute_qstring(transpose, "number").toInt()] =
        transposition;
  }

  void read_attributes(xmlNode& attributes, const Quarters& cursor,
                       WrittenMeasure& measure) {
    // a key comes before its transposition, but sounds transposed by it
    for (auto& child : get_xml_children(attributes)) {
      if (get_xml_name(child) == "transpose") {
        read_transpose(child);
      }
    }
    for (auto& child : get_xml_children(attributes)) {
      const auto name = get_xml_name(child);
      if (name == "divisions") {
        // positive, by the schema
        const auto maybe_divisions = math.parse(get_qstring_content(child));
        Q_ASSERT(maybe_divisions.has_value() &&
                 maybe_divisions->numerator > 0);
        divisions = *maybe_divisions;
      } else if (name == "staves") {
        part.number_of_staves =
            std::max(part.number_of_staves, get_qstring_content(child).toInt());
      } else if (name == "key") {
        auto* const fifths_pointer = find_child(child, "fifths");
        if (fifths_pointer == nullptr) {
          continue;
        }
        const auto staff = get_attribute_qstring(child, "number").toInt();
        const auto fifths = get_qstring_content(*fifths_pointer).toInt();
        measure.keys.push_back(
            {.offset = cursor,
             .staff = staff,
             .tonic = positive_modulo(
                 static_cast<qint64>(FIFTH_HALFSTEPS) * fifths +
                     get_transposition(staff == 0 ? 1 : staff).chromatic,
                 HALFSTEPS_PER_OCTAVE)});
      }
    }
  }

  // nullopt for notes that don't sound, like grace notes and rests, which
  // still take up time
  auto read_note(xmlNode& note_node, Quarters& cursor,
                 Quarters& chord_offset) -> std::optional<WrittenNote> {
    if (find_child(note_node, "grace") != nullptr) {
      return std::nullopt;
    }
    WrittenNote note;
    note.duration = read_duration(note_node);
    if (find_child(note_node, "chord") != nullptr) {
      note.offset = chord_offset;
    } else {
      note.offset = cursor;
      chord_offset = cursor;
      cursor = math.plus(cursor, note.duration);
    }
    if (find_child(note_node, "rest") != nullptr ||
        find_child(note_node, "cue") != nullptr ||
        note.duration.numerator == 0) {
      return std::nullopt;
    }
    const auto staff_text = get_child_text(note_node, "staff");
    note.staff = staff_text.isEmpty() ? 1 : std::max(1, staff_text.toInt());
    part.number_of_staves = std::max(part.number_of_staves, note.staff);
    note.voice = get_child_text(note_node, "voice").trimmed();
    auto* const instrument_pointer = find_child(note_node, "instrument");
    if (instrument_pointer != nullptr) {
      note.instrument_id = get_attribute_qstring(*instrument_pointer, "id");
    }
    for (auto& child : get_xml_children(note_node)) {
      if (get_xml_name(child) == "tie") {
        const auto type = get_attribute_qstring(child, "type");
        note.tie_start = note.tie_start || type == "start";
        note.tie_stop = note.tie_stop || type == "stop";
      }
    }
    auto* const pitch_pointer = find_child(note_node, "pitch");
    note.is_pitched = pitch_pointer != nullptr;
    if (note.is_pitched) {
      auto& pitch = *pitch_pointer;
      const auto step = get_child_text(pitch, "step").trimmed();
      note.step = step.isEmpty() ? QChar('C') : step.at(0);
      note.octave = get_child_text(pitch, "octave").toInt();
      if (find_child(pitch, "alter") != nullptr) {
        note.alter = to_maybe_double(get_child_text(pitch, "alter"));
      }
      note.accidental = get_child_text(note_node, "accidental").trimmed();
      note.transposition = get_transposition(note.staff);
    }
    return note;
  }

  [[nodiscard]] auto get_unsupported_error(const WrittenNote& note) const
      -> ScoreError {
    if (note.accidental.isEmpty()) {
      return {ReadScore::tr("A microtonal alter in measure %1 is not supported")
                  .arg(math.measure_number)};
    }
    return {ReadScore::tr("Accidental %1 in measure %2 is not supported")
                .arg(note.accidental, math.measure_number)};
  }

  // the alter of a note without an arrow
  [[nodiscard]] auto get_plain_alter(const WrittenNote& note) const -> int {
    if (note.alter.has_value()) {
      if (!is_whole(*note.alter)) {
        throw get_unsupported_error(note);
      }
      return static_cast<int>(*note.alter);
    }
    if (note.accidental.isEmpty()) {
      return 0;
    }
    const auto maybe_alter = get_chromatic_alter(note.accidental);
    if (!maybe_alter.has_value()) {
      throw get_unsupported_error(note);
    }
    return *maybe_alter;
  }

  // spells each pitched note with an arrow from its accidental, since an
  // alter can't hold a 7 or el, so files leave them out or get them wrong. A
  // tied note keeps the spelling it's tied from
  void spell_measure(QList<WrittenNote>& notes) {
    QList<WrittenNote*> in_order;
    for (auto& note : notes) {
      if (note.is_pitched) {
        in_order.push_back(&note);
      }
    }
    std::ranges::stable_sort(in_order, [](const WrittenNote* const first,
                                          const WrittenNote* const second)
                                           -> bool {
      return first->offset < second->offset;
    });
    QHash<WrittenPitch, std::optional<Spelling>> in_effect;
    for (auto* const note_pointer : in_order) {
      auto& note = *note_pointer;
      const WrittenPitch written{
          .staff = note.staff, .step = note.step, .octave = note.octave};
      if (!note.accidental.isEmpty()) {
        in_effect[written] = get_arrow_spelling(note.accidental);
      } else if (note.tie_stop && tied_spellings.contains(written)) {
        in_effect[written] = tied_spellings.value(written);
      }
      const auto spelling = in_effect.value(written);
      const auto alter =
          spelling.has_value() ? spelling->alter : get_plain_alter(note);
      note.septimal_quartertones =
          spelling.has_value() ? spelling->septimal_quartertones : 0;
      if (note.tie_start) {
        tied_spellings[written] = spelling;
      } else {
        tied_spellings.remove(written);
      }
      // A to G, by the schema
      const auto maybe_step_halfsteps = get_step_halfsteps(note.step);
      Q_ASSERT(maybe_step_halfsteps.has_value());
      const auto midi_number =
          static_cast<qint64>(note.octave + 1) * HALFSTEPS_PER_OCTAVE +
          *maybe_step_halfsteps + alter + note.transposition.chromatic +
          static_cast<qint64>(note.transposition.octave_change) *
              HALFSTEPS_PER_OCTAVE;
      // still outside the midi range, which is checked later
      note.midi_number =
          static_cast<int>(std::clamp(midi_number, qint64{-1}, qint64{128}));
    }
  }

  void read_measure(xmlNode& measure_node, const int measure_index) {
    WrittenMeasure measure;
    measure.number = get_attribute_qstring(measure_node, "number");
    if (measure.number.isEmpty()) {
      measure.number = QString::number(measure_index + 1);
    }
    math.measure_number = measure.number;
    Quarters cursor;
    Quarters chord_offset;
    Quarters end;
    for (auto& child : get_xml_children(measure_node)) {
      const auto name = get_xml_name(child);
      if (name == "attributes") {
        read_attributes(child, cursor, measure);
      } else if (name == "note") {
        auto maybe_note = read_note(child, cursor, chord_offset);
        if (maybe_note.has_value()) {
          measure.notes.push_back(std::move(*maybe_note));
        }
      } else if (name == "backup") {
        cursor = math.minus(cursor, read_duration(child));
        if (cursor.numerator < 0) {
          cursor = {};
        }
      } else if (name == "forward") {
        cursor = math.plus(cursor, read_duration(child));
      } else if (name == "direction") {
        const auto maybe_tempo = read_direction_tempo(child);
        if (maybe_tempo.has_value()) {
          measure.tempos.push_back({.time = cursor, .value = *maybe_tempo});
        }
      } else if (name == "sound") {
        const auto maybe_tempo = read_sound_tempo(child);
        if (maybe_tempo.has_value()) {
          measure.tempos.push_back({.time = cursor, .value = *maybe_tempo});
        }
      }
      if (end < cursor) {
        end = cursor;
      }
    }
    measure.length = end;
    spell_measure(measure.notes);
    part.measures.push_back(std::move(measure));
  }
};

auto read_part_list(xmlNode& score) -> QHash<QString, PartInfo> {
  QHash<QString, PartInfo> infos;
  auto* const part_list_pointer = find_child(score, "part-list");
  if (part_list_pointer == nullptr) {
    return infos;
  }
  for (auto& score_part : get_xml_children(*part_list_pointer)) {
    if (get_xml_name(score_part) != "score-part") {
      continue;
    }
    PartInfo info;
    info.name = get_child_text(score_part, "part-name").trimmed();
    for (auto& child : get_xml_children(score_part)) {
      const auto name = get_xml_name(child);
      if (name == "score-instrument") {
        info.instruments.push_back(
            {.id = get_attribute_qstring(child, "id"),
             .name = get_child_text(child, "instrument-name").trimmed()});
      } else if (name == "midi-instrument") {
        auto is_int = false;
        const auto program =
            get_child_text(child, "midi-program").trimmed().toInt(&is_int);
        // 1-based in musicxml
        if (is_int && program >= 1 && program <= 128) {
          info.midi_programs[get_attribute_qstring(child, "id")] =
              static_cast<short>(program - 1);
        }
      }
    }
    infos[get_attribute_qstring(score_part, "id")] = std::move(info);
  }
  return infos;
}

// a note as it plays, before ties are combined
struct PlayedNote {
  ScoreNote note;
  QString voice;
  bool tie_start = false;
  bool tie_stop = false;
};

// tied notes are combined with notes of the same staff, voice, and pitch
struct TieKey {
  int staff = 0;
  QString voice;
  int midi_number = 0;
  int septimal_quartertones = 0;

  [[nodiscard]] auto operator==(const TieKey& other) const -> bool = default;
};

auto qHash(const TieKey& key, const size_t seed = 0) -> size_t {
  return qHashMulti(seed, key.staff, key.voice, key.midi_number,
                    key.septimal_quartertones);
}

auto combine_ties(const QList<PlayedNote>& played_notes, QuartersMath& math)
    -> QList<ScoreNote> {
  QList<ScoreNote> notes;
  QHash<TieKey, qsizetype> open_ties;
  for (const auto& played_note : played_notes) {
    const auto& note = played_note.note;
    const TieKey key{.staff = note.staff,
                     .voice = played_note.voice,
                     .midi_number = note.is_pitched ? note.midi_number : 0,
                     .septimal_quartertones = note.septimal_quartertones};
    const auto open_tie = open_ties.constFind(key);
    if (played_note.tie_stop && open_tie != open_ties.cend()) {
      auto& tied_note = notes[open_tie.value()];
      tied_note.duration = math.plus(tied_note.duration, note.duration);
      if (!played_note.tie_start) {
        open_ties.remove(key);
      }
      continue;
    }
    if (played_note.tie_start) {
      open_ties[key] = notes.size();
    } else {
      open_ties.remove(key);
    }
    notes.push_back(note);
  }
  // sorted by staff, so voices are numbered in staff order
  std::ranges::stable_sort(notes, [](const ScoreNote& first,
                                     const ScoreNote& second) -> bool {
    return first.staff < second.staff;
  });
  return notes;
}

auto get_most_recent_measure(const QList<ScoreChange<QString>>& measure_numbers,
                             const Quarters& time) -> QString {
  QString number = "1";
  for (const auto& change : measure_numbers) {
    if (time < change.time) {
      break;
    }
    number = change.value;
  }
  return number;
}

// Justly has one key at a time, so every pitched staff has to change keys
// together. Unpitched staves' keys don't matter
auto get_keys(const QList<QList<ScoreChange<int>>>& staff_keys,
              const QList<ScoreChange<QString>>& measure_numbers)
    -> QList<ScoreChange<int>> {
  QList<Quarters> times;
  for (const auto& keys : staff_keys) {
    for (const auto& key : keys) {
      times.push_back(key.time);
    }
  }
  std::sort(times.begin(), times.end());
  times.erase(std::unique(times.begin(), times.end()), times.end());

  QList<ScoreChange<int>> keys;
  for (const auto& time : times) {
    std::optional<int> tonic;
    for (const auto& staff_changes : staff_keys) {
      std::optional<int> staff_tonic;
      for (const auto& change : staff_changes) {
        if (time < change.time) {
          break;
        }
        staff_tonic = change.value;
      }
      // a staff without a key yet doesn't disagree
      if (!staff_tonic.has_value()) {
        continue;
      }
      if (tonic.has_value() && tonic != staff_tonic) {
        throw ScoreError{
            ReadScore::tr("The key signatures in measure %1 don't match")
                .arg(get_most_recent_measure(measure_numbers, time))};
      }
      tonic = staff_tonic;
    }
    if (tonic.has_value()) {
      keys.push_back({.time = time, .value = *tonic});
    }
  }
  return keys;
}

auto read_score_bytes(const QString& filename) -> QByteArray {
  QFile file(filename);
  if (!file.open(QIODevice::ReadOnly)) {
    throw ScoreError{ReadScore::tr("Couldn't open the file")};
  }
  const auto bytes = file.readAll();
  if (QFileInfo(filename).suffix().toLower() != "mxl") {
    return bytes;
  }
  if (!bytes.startsWith("PK")) {
    throw ScoreError{
        ReadScore::tr("The file isn't a compressed MusicXML score")};
  }
  const auto missing_score_error = ScoreError{
      ReadScore::tr("The compressed score doesn't say where its score is")};
  const auto maybe_container =
      read_zip_entry(bytes, "META-INF/container.xml");
  if (!maybe_container.has_value()) {
    throw missing_score_error;
  }
  static XMLValidator container_validator("musicxml/container.xsd");
  auto container = read_xml_document(*maybe_container);
  if (container == nullptr ||
      get_schema_error(container_validator, container).has_value()) {
    throw missing_score_error;
  }
  // the first rootfile is the score
  auto& rootfile = get_reference(
      find_child(get_reference(find_child(get_root(container), "rootfiles")),
                 "rootfile"));
  const auto maybe_score = read_zip_entry(
      bytes, get_attribute_qstring(rootfile, "full-path").toUtf8());
  if (!maybe_score.has_value()) {
    throw missing_score_error;
  }
  return *maybe_score;
}

auto read_score(const QString& filename) -> ReadScore {
  static XMLValidator score_validator("musicxml/musicxml.xsd");
  auto document = read_xml_document(read_score_bytes(filename));
  if (document == nullptr) {
    throw ScoreError{ReadScore::tr("The file isn't a MusicXML score")};
  }
  auto& score = get_root(document);
  const auto root_name = get_xml_name(score);
  if (root_name != "score-partwise" && root_name != "score-timewise") {
    throw ScoreError{ReadScore::tr("The file isn't a MusicXML score")};
  }
  // so everything below can rely on the schema
  const auto maybe_schema_error = get_schema_error(score_validator, document);
  if (maybe_schema_error.has_value()) {
    throw ScoreError{
        ReadScore::tr("The score doesn't follow the MusicXML schema:\n%1")
            .arg(*maybe_schema_error)};
  }
  if (root_name == "score-timewise") {
    throw ScoreError{
        ReadScore::tr("Timewise MusicXML scores aren't supported")};
  }

  const auto marks = read_measure_marks(score);
  if (!marks.error.isEmpty()) {
    throw ScoreError{marks.error};
  }
  const auto maybe_order = get_measure_order(marks.measures);
  if (!maybe_order.has_value()) {
    throw get_unfollowable_error();
  }
  const auto& order = *maybe_order;

  const auto part_infos = read_part_list(score);
  QList<WrittenPart> parts;
  for (auto& part_node : get_xml_children(score)) {
    if (get_xml_name(part_node) == "part") {
      PartReader reader(part_infos.value(get_attribute_qstring(part_node, "id")));
      parts.push_back(reader.read(part_node));
    }
  }

  ReadScore result;
  QList<int> first_staves;
  for (auto part_number = 0; part_number < parts.size(); ++part_number) {
    const auto& part = parts.at(part_number);
    first_staves.push_back(static_cast<int>(result.staves.size()));
    for (auto staff = 0; staff < part.number_of_staves; ++staff) {
      result.staves.push_back(
          {.part_number = part_number, .part_name = part.info.name});
    }
  }

  // every staff's measures start at the same times
  QuartersMath math;
  const auto number_of_measures = marks.measures.size();
  QList<Quarters> lengths(number_of_measures);
  QList<QString> numbers(number_of_measures);
  for (auto index = number_of_measures - 1; index >= 0; --index) {
    for (auto part_index = parts.size() - 1; part_index >= 0; --part_index) {
      const auto& measures = parts.at(part_index).measures;
      if (index < measures.size()) {
        const auto& measure = measures.at(index);
        if (lengths[index] < measure.length) {
          lengths[index] = measure.length;
        }
        // the first part's
        numbers[index] = measure.number;
      }
    }
  }

  QList<PlayedNote> played_notes;
  QList<QList<ScoreChange<int>>> staff_keys(result.staves.size());
  QList<bool> staff_is_pitched(result.staves.size(), false);
  Quarters start;
  for (const auto index : order) {
    math.measure_number = numbers.at(index);
    result.measure_numbers.push_back({.time = start, .value = numbers.at(index)});
    for (auto part_index = 0; part_index < parts.size(); ++part_index) {
      const auto& part = parts.at(part_index);
      if (index >= part.measures.size()) {
        continue;
      }
      const auto& measure = part.measures.at(index);
      const auto first_staff = first_staves.at(part_index);
      for (const auto& written_note : measure.notes) {
        PlayedNote played_note;
        auto& note = played_note.note;
        note.time = math.plus(start, written_note.offset);
        note.duration = written_note.duration;
        note.staff = first_staff + written_note.staff - 1;
        note.is_pitched = written_note.is_pitched;
        // unpitched notes can each name their own instrument
        const auto& instruments = part.info.instruments;
        const auto instrument = std::ranges::find_if(
            instruments, [&written_note](const Instrument& instrument) -> bool {
              return instrument.id == written_note.instrument_id;
            });
        if (instrument != instruments.cend()) {
          note.instrument_name = instrument->name;
          note.midi_program = part.info.midi_programs.value(instrument->id, -1);
        } else if (!instruments.empty()) {
          note.instrument_name = instruments.first().name;
          note.midi_program =
              part.info.midi_programs.value(instruments.first().id, -1);
        }
        if (note.midi_program == -1) {
          note.midi_program.reset();
        }
        note.midi_number = written_note.midi_number;
        note.septimal_quartertones = written_note.septimal_quartertones;
        played_note.voice = written_note.voice;
        played_note.tie_start = written_note.tie_start;
        played_note.tie_stop = written_note.tie_stop;
        if (note.is_pitched) {
          staff_is_pitched[note.staff] = true;
        }
        played_notes.push_back(std::move(played_note));
      }
      for (const auto& key : measure.keys) {
        const auto time = math.plus(start, key.offset);
        for (auto staff = 1; staff <= part.number_of_staves; ++staff) {
          if (key.staff == 0 || key.staff == staff) {
            staff_keys[first_staff + staff - 1].push_back(
                {.time = time, .value = key.tonic});
          }
        }
      }
      for (const auto& tempo : measure.tempos) {
        result.tempos.push_back(
            {.time = math.plus(start, tempo.time), .value = tempo.value});
      }
    }
    start = math.plus(start, lengths.at(index));
  }

  result.notes = combine_ties(played_notes, math);
  QList<QList<ScoreChange<int>>> pitched_staff_keys;
  for (auto staff = 0; staff < staff_keys.size(); ++staff) {
    if (staff_is_pitched.at(staff)) {
      pitched_staff_keys.push_back(staff_keys.at(staff));
    }
  }
  result.keys = get_keys(pitched_staff_keys, result.measure_numbers);
  return result;
}

}  // namespace

auto read_musicxml(const QString& filename) -> ReadScore {
  try {
    return read_score(filename);
  } catch (const ScoreError& error) {
    ReadScore result;
    result.error = error.message;
    return result;
  }
}
