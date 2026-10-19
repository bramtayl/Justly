#include "io/musicxml_import.hpp"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMap>
#include <QtCore/QProcess>
#include <QtCore/QSet>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>
#include <numeric>

#include "common/helpers.hpp"
#include "song/Song.hpp"

auto get_bundled_python() -> const char* {
#if defined(JUSTLY_SYSTEM_PYTHON)
  return nullptr;
#elif defined(Q_OS_WIN)
  return "python/python.exe";
#else
  return "python/bin/python3";
#endif
}

namespace {

struct ParsedNote {
  int duration = 0;
  int voice_number = 0;
  int midi_number = 0;
  int septimal_quartertones = 0;
};

struct ParsedChord {
  QList<ParsedNote> pitched_notes;
  QList<ParsedNote> unpitched_notes;
};

const auto CONVERTER_TIMEOUT_MILLISECONDS = 5 * 60 * 1000;

auto get_most_recent(const QMap<int, int>& changes, const int time)
    -> std::optional<int> {
  auto iterator = changes.upperBound(time);
  if (iterator == changes.cbegin()) {
    return std::nullopt;
  }
  return std::prev(iterator).value();
}

void warn_import_error(QWidget& parent, const QString& message) {
  QMessageBox::warning(&parent, ImportedScore::tr("Import error"), message);
}

auto get_denominator(const QJsonValue& time_value) -> int {
  return time_value.toArray().at(1).toInt(1);
}

auto to_divisions(const int divisions, const QJsonValue& time_value) -> int {
  return time_value.toArray().at(0).toInt() *
         (divisions / get_denominator(time_value));
}

auto get_changes(const int divisions, const QJsonValue& changes_value)
    -> QMap<int, double> {
  QMap<int, double> changes;
  for (const auto& change_value : changes_value.toArray()) {
    const auto change = change_value.toArray();
    changes[to_divisions(divisions, change.at(0))] = change.at(1).toDouble();
  }
  return changes;
}

auto get_interval(const int midi_interval, const int septimal_quartertones = 0)
    -> Interval {
  static const auto SEPTIMAL_QUARTERTONE_RATIO = Rational(36, 35);
  const auto [octave, degree] = get_octave_degree(midi_interval);
  auto ratio = get_just_scale()[degree].ratio;
  if (septimal_quartertones > 0) {
    ratio = ratio * SEPTIMAL_QUARTERTONE_RATIO;
  } else if (septimal_quartertones < 0) {
    ratio = ratio / SEPTIMAL_QUARTERTONE_RATIO;
  }
  return Interval(ratio, octave);
}

auto get_max_duration(const QList<ParsedNote>& notes) -> int {
  if (notes.empty()) {
    return 0;
  }
  return std::ranges::max_element(notes,
                                  [](const ParsedNote& first_note,
                                     const ParsedNote& second_note) -> auto {
                                    return first_note.duration <
                                           second_note.duration;
                                  })
      ->duration;
}

template <NoteInterface SubNote>
auto make_notes(const QList<ParsedNote>& parse_notes,
                const QList<MusicXMLVoice>& voices, const int key,
                const int song_divisions) -> QList<SubNote> {
  QList<SubNote> new_notes;
  for (const auto& parse_note : parse_notes) {
    SubNote new_note;
    new_note.beats = Rational(parse_note.duration, song_divisions);
    new_note.voice_name = voices.at(parse_note.voice_number).name;
    if constexpr (SubNote::is_pitched()) {
      new_note.interval = get_interval(parse_note.midi_number - key,
                                       parse_note.septimal_quartertones);
      new_note.words = get_note_name(parse_note.midi_number);
      if (parse_note.septimal_quartertones > 0) {
        new_note.words += "+";
      } else if (parse_note.septimal_quartertones < 0) {
        new_note.words += "-";
      }
    }
    new_notes.push_back(std::move(new_note));
  }
  return new_notes;
}

auto rational_fits(const Rational& rational) -> bool {
  return rational.numerator <= MAX_NUMERATOR &&
         rational.denominator <= MAX_DENOMINATOR;
}

template <NoteInterface SubNote>
auto notes_fit(const QList<SubNote>& notes) -> bool {
  return std::ranges::all_of(notes, [](const SubNote& note) -> bool {
    return rational_fits(note.beats);
  });
}

auto deduplicate_voice_names(QList<MusicXMLVoice> voices)
    -> QList<MusicXMLVoice> {
  QSet<QString> used_names;
  for (auto& voice : voices) {
    auto& voice_name = voice.name;
    if (voice_name.isEmpty()) {
      voice_name = ImportedScore::tr("Unnamed instrument");
    }
    auto candidate_name = voice_name;
    auto suffix_number = 2;
    while (used_names.contains(candidate_name)) {
      candidate_name = voice_name + QString(" (%1)").arg(suffix_number);
      ++suffix_number;
    }
    voice_name = candidate_name;
    used_names.insert(candidate_name);
  }
  return voices;
}

void add_default_voice_if_empty(QList<MusicXMLVoice>& voices,
                                const QString& default_name) {
  if (voices.empty()) {
    MusicXMLVoice default_voice;
    default_voice.name = default_name;
    voices.push_back(std::move(default_voice));
  }
}

}  // namespace

auto import_score(QWidget& parent, const QString& filename)
    -> std::optional<ImportedScore> {
  static const auto FIFTH_HALFSTEPS = 7;
  static const auto MAX_MIDI_NUMBER = 127;

#if defined(JUSTLY_SYSTEM_PYTHON)
  const auto python_program = QStringLiteral(JUSTLY_SYSTEM_PYTHON);
#else
  const auto python_program = get_share_file(get_bundled_python());
#endif
  QProcess process;
  QApplication::setOverrideCursor(Qt::WaitCursor);
  process.start(python_program, {get_share_file("import_score.py"), filename});
  const auto started = process.waitForStarted();
  const auto finished =
      started && process.waitForFinished(CONVERTER_TIMEOUT_MILLISECONDS);
  if (started && !finished) {
    process.kill();
    process.waitForFinished();
  }
  QApplication::restoreOverrideCursor();
  if (!started) {
    QMessageBox::warning(
        &parent, ImportedScore::tr("Python error"),
        ImportedScore::tr("Couldn't run %1").arg(python_program));
    return std::nullopt;
  }
  if (!finished) {
    QMessageBox::warning(&parent, ImportedScore::tr("Python error"),
                         ImportedScore::tr("Reading the score took too long"));
    return std::nullopt;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    // e.g. music21 isn't installed
    QMessageBox::warning(
        &parent, ImportedScore::tr("Python error"),
        ImportedScore::tr("Couldn't read the score with music21:\n%1")
            .arg(QString::fromUtf8(process.readAllStandardError()).trimmed()));
    return std::nullopt;
  }
  const auto document =
      QJsonDocument::fromJson(process.readAllStandardOutput());
  Q_ASSERT(document.isObject());
  const auto result = document.object();
  if (result.contains("error")) {
    QMessageBox::warning(&parent, ImportedScore::tr("Import error"),
                         result.value("error").toString());
    return std::nullopt;
  }

  auto song_divisions = 1;
  const auto add_time =
      [&song_divisions](const QJsonValue& time_value) -> void {
    song_divisions = std::lcm(song_divisions, get_denominator(time_value));
  };
  const auto add_change_times =
      [&add_time](const QJsonValue& changes_value) -> void {
    for (const auto& change_value : changes_value.toArray()) {
      add_time(change_value.toArray().at(0));
    }
  };
  for (const auto& note_value : result.value("notes").toArray()) {
    const auto note_object = note_value.toObject();
    add_time(note_object.value("time"));
    add_time(note_object.value("duration"));
  }
  add_change_times(result.value("key_signatures"));
  add_change_times(result.value("measure_numbers"));
  add_change_times(result.value("tempos"));

  QMap<int, int> measure_numbers;
  const auto measure_number_changes =
      get_changes(song_divisions, result.value("measure_numbers"));
  for (auto iterator = measure_number_changes.cbegin();
       iterator != measure_number_changes.cend(); ++iterator) {
    measure_numbers[iterator.key()] = to_int(iterator.value());
  }
  QMap<int, int> tempos;
  const auto tempo_changes =
      get_changes(song_divisions, result.value("tempos"));
  for (auto iterator = tempo_changes.cbegin(); iterator != tempo_changes.cend();
       ++iterator) {
    const auto tempo = to_int(iterator.value());
    if (tempo > MAX_TEMPO) {
      warn_import_error(
          parent,
          ImportedScore::tr("The tempo in measure %1 is faster than %2 bpm")
              .arg(get_most_recent(measure_numbers, iterator.key()).value_or(1))
              .arg(MAX_TEMPO));
      return std::nullopt;
    }
    if (tempo < 1) {
      warn_import_error(
          parent,
          ImportedScore::tr("The tempo in measure %1 is slower than 1 bpm")
              .arg(get_most_recent(measure_numbers, iterator.key()).value_or(1)));
      return std::nullopt;
    }
    tempos[iterator.key()] = tempo;
  }

  QMap<int, int> midi_keys;
  const auto sharps_changes =
      get_changes(song_divisions, result.value("key_signatures"));
  for (auto iterator = sharps_changes.cbegin();
       iterator != sharps_changes.cend(); ++iterator) {
    midi_keys[iterator.key()] =
        MIDDLE_C_MIDI +
        std::get<1>(get_octave_degree(FIFTH_HALFSTEPS * to_int(iterator.value())));
  }

  const auto staves = result.value("staves").toArray();
  QMap<int, ParsedChord> chords_dict;
  MusicXMLVoices voices;
  QMap<std::pair<int, QString>, int> pitched_voice_numbers;
  QMap<std::pair<int, QString>, int> unpitched_voice_numbers;
  for (const auto& note_value : result.value("notes").toArray()) {
    const auto note_object = note_value.toObject();
    const auto time = to_divisions(song_divisions, note_object.value("time"));
    const auto staff_number = note_object.value("staff").toInt();
    const auto is_pitched = note_object.value("is_pitched").toBool();
    ParsedNote note;
    note.duration = to_divisions(song_divisions, note_object.value("duration"));

    // make voices and assign notes to voices
    auto& kind_voices = is_pitched ? voices.pitched : voices.unpitched;
    auto& voice_numbers =
        is_pitched ? pitched_voice_numbers : unpitched_voice_numbers;
    const auto staff_object = staves.at(staff_number).toObject();
    const auto part_name = staff_object.value("part_name").toString();
    const auto instrument_name =
        note_object.value("instrument_name").toString();
    const auto part_instrument = std::make_pair(
        staff_object.value("part_number").toInt(), instrument_name);
    const auto voice_iterator = voice_numbers.constFind(part_instrument);
    if (voice_iterator != voice_numbers.cend()) {
      note.voice_number = voice_iterator.value();
    } else {
      // add a new voice if it doesn't already exist
      note.voice_number = static_cast<int>(kind_voices.size());
      voice_numbers.insert(part_instrument, note.voice_number);

      MusicXMLVoice voice;
      voice.program_name =
          instrument_name.isEmpty() ? part_name : instrument_name;
      // named for both the part and instrument when they differ
      voice.name = part_name.isEmpty() || instrument_name.isEmpty() ||
                           part_name == instrument_name
                       ? voice.program_name
                       : QString("%1: %2").arg(part_name, instrument_name);
      const auto midi_program_value = note_object.value("midi_program");
      if (midi_program_value.isDouble()) {
        voice.midi_program = static_cast<short>(midi_program_value.toInt());
      }
      kind_voices.push_back(std::move(voice));
    }

    auto& chord = chords_dict[time];
    if (is_pitched) {
      // checked as a double, since toInt is 0 for anything too big for an int
      const auto midi_number = note_object.value("midi_number").toDouble();
      if (midi_number < 0 || midi_number > MAX_MIDI_NUMBER) {
        warn_import_error(
            parent,
            ImportedScore::tr("A note in measure %1 is outside the midi range")
                .arg(get_most_recent(measure_numbers, time).value_or(1)));
        return std::nullopt;
      }
      note.midi_number = static_cast<int>(midi_number);
      note.septimal_quartertones =
          note_object.value("septimal_quartertones").toInt();
      chord.pitched_notes.push_back(std::move(note));
    } else {
      chord.unpitched_notes.push_back(std::move(note));
    }
  }

  if (chords_dict.empty()) {
    QMessageBox::warning(&parent, ImportedScore::tr("Empty MusicXML error"),
                         ImportedScore::tr("No chords"));
    return std::nullopt;
  }

  // need at least one pitched/unpitched voice
  add_default_voice_if_empty(voices.pitched,
                             ImportedScore::tr("pitched voice 1"));
  add_default_voice_if_empty(voices.unpitched,
                             ImportedScore::tr("unpitched voice 1"));

  ImportedScore score;
  score.voices.pitched = deduplicate_voice_names(voices.pitched);
  score.voices.unpitched = deduplicate_voice_names(voices.unpitched);
  score.starting_midi_key = get_most_recent(midi_keys, chords_dict.firstKey())
                                .value_or(DEFAULT_STARTING_MIDI);
  score.starting_tempo = get_most_recent(tempos, chords_dict.firstKey())
                             .value_or(DEFAULT_STARTING_TEMPO);

  auto last_midi_key = score.starting_midi_key;
  auto last_tempo = score.starting_tempo;
  for (auto iterator = chords_dict.cbegin(); iterator != chords_dict.cend();
       ++iterator) {
    const auto time = iterator.key();
    const auto& chord = iterator.value();
    const auto next_iterator = std::next(iterator);
    const auto midi_key =
        get_most_recent(midi_keys, time).value_or(DEFAULT_STARTING_MIDI);
    const auto tempo =
        get_most_recent(tempos, time).value_or(DEFAULT_STARTING_TEMPO);
    const auto measure_number =
        get_most_recent(measure_numbers, time).value_or(1);
    const auto time_delta =
        next_iterator == chords_dict.cend()
            ? std::max(get_max_duration(chord.pitched_notes),
                       get_max_duration(chord.unpitched_notes))
            : next_iterator.key() - time;
    Chord new_chord;
    new_chord.beats = Rational(time_delta, song_divisions);
    new_chord.interval = get_interval(midi_key - last_midi_key);
    new_chord.tempo_ratio = Rational(tempo, last_tempo);
    new_chord.words = QString::number(measure_number);
    new_chord.pitched_notes = make_notes<PitchedNote>(
        chord.pitched_notes, score.voices.pitched, midi_key, song_divisions);
    new_chord.unpitched_notes =
        make_notes<UnpitchedNote>(chord.unpitched_notes, score.voices.unpitched,
                                  midi_key, song_divisions);
    // tempos and intervals will already fit by the checks above
    if (!rational_fits(new_chord.beats) ||
        !notes_fit(new_chord.pitched_notes) ||
        !notes_fit(new_chord.unpitched_notes)) {
      warn_import_error(
          parent,
          ImportedScore::tr("A rhythm in measure %1 is too long or too fine "
                            "to write as a ratio")
              .arg(measure_number));
      return std::nullopt;
    }
    score.chords.push_back(std::move(new_chord));
    last_midi_key = midi_key;
    last_tempo = tempo;
  }
  return score;
}
