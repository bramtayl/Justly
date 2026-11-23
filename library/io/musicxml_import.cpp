#include "io/musicxml_import.hpp"

#include <QtCore/QMap>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>
#include <limits>
#include <numeric>

#include "common/helpers.hpp"
#include "io/musicxml_reader.hpp"
#include "song/Song.hpp"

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

template <typename Value>
auto get_most_recent(const QMap<int, Value>& changes, const int time)
    -> std::optional<Value> {
  auto iterator = changes.upperBound(time);
  if (iterator == changes.cbegin()) {
    return std::nullopt;
  }
  return std::prev(iterator).value();
}

void warn_import_error(QWidget& parent, const QString& message) {
  QMessageBox::warning(&parent, ImportedScore::tr("Import error"), message);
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

// e.g. "m. 12"
auto get_measure_words(const QString& measure_number) -> QString {
  return ImportedScore::tr("m. %1").arg(measure_number);
}

// pitched notes' words are their measure and spelled pitch, e.g.
// "m. 12: C4+", and unpitched notes' words are just their measure
template <NoteInterface SubNote>
auto make_notes(const QList<ParsedNote>& parse_notes,
                const QList<MusicXMLVoice>& voices, const int key,
                const int song_divisions, const QString& measure_words)
    -> QList<SubNote> {
  QList<SubNote> new_notes;
  for (const auto& parse_note : parse_notes) {
    SubNote new_note;
    new_note.beats = Rational(parse_note.duration, song_divisions);
    new_note.voice_name = voices.at(parse_note.voice_number).name;
    if constexpr (SubNote::is_pitched()) {
      new_note.interval = get_interval(parse_note.midi_number - key,
                                       parse_note.septimal_quartertones);
      auto pitch_name = get_note_name(parse_note.midi_number);
      if (parse_note.septimal_quartertones > 0) {
        pitch_name += "+";
      } else if (parse_note.septimal_quartertones < 0) {
        pitch_name += "-";
      }
      new_note.words =
          ImportedScore::tr("%1: %2").arg(measure_words, pitch_name);
    } else {
      new_note.words = measure_words;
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

// gives repeated names a numbered suffix, and unnamed voices a default name
auto deduplicate_voice_names(const QList<MusicXMLVoice>& voices,
                             const bool is_pitched) -> QList<MusicXMLVoice> {
  // unnamed voices stay empty until the second pass, so no name matches them
  QList<MusicXMLVoice> named_voices;
  // named voices first, so a default name can't take a name from the score
  for (auto voice : voices) {
    if (!voice.name.isEmpty()) {
      voice.name = get_unused_name(named_voices, voice.name);
    }
    named_voices.push_back(std::move(voice));
  }
  const auto default_name = get_default_voice_name(is_pitched);
  for (auto& voice : named_voices) {
    if (voice.name.isEmpty()) {
      voice.name = get_unused_name(named_voices, default_name);
    }
  }
  return named_voices;
}

// deduplicate_voice_names names the added voice
void add_default_voice_if_empty(QList<MusicXMLVoice>& voices) {
  if (voices.empty()) {
    voices.push_back(MusicXMLVoice());
  }
}

}  // namespace

auto import_score(QWidget& parent, const QString& filename)
    -> std::optional<ImportedScore> {
  static const auto MAX_MIDI_NUMBER = 127;

  QApplication::setOverrideCursor(Qt::WaitCursor);
  const auto read = read_musicxml(filename);
  QApplication::restoreOverrideCursor();
  if (!read.error.isEmpty()) {
    warn_import_error(parent, read.error);
    return std::nullopt;
  }

  // every time as a whole number of song divisions per quarter note
  static const qint64 MAX_INT = std::numeric_limits<int>::max();
  qint64 song_divisions = 1;
  const auto add_time = [&song_divisions](const Quarters& time) -> void {
    song_divisions = std::min(MAX_INT + 1,
                              std::lcm(song_divisions, time.denominator));
  };
  for (const auto& note : read.notes) {
    add_time(note.time);
    add_time(note.duration);
  }
  for (const auto& change : read.keys) {
    add_time(change.time);
  }
  for (const auto& change : read.measure_numbers) {
    add_time(change.time);
  }
  for (const auto& change : read.tempos) {
    add_time(change.time);
  }
  const auto too_fine_error = ImportedScore::tr(
      "The score's rhythms are too long or too fine to write as ratios");
  if (song_divisions > MAX_INT) {
    warn_import_error(parent, too_fine_error);
    return std::nullopt;
  }
  const auto quarter_divisions = static_cast<int>(song_divisions);
  auto fits = true;
  const auto to_divisions = [song_divisions,
                             &fits](const Quarters& time) -> int {
    const auto divisions =
        time.numerator * (song_divisions / time.denominator);
    if (divisions > MAX_INT || divisions < -MAX_INT) {
      fits = false;
      return 0;
    }
    return static_cast<int>(divisions);
  };

  QMap<int, QString> measure_numbers;
  for (const auto& change : read.measure_numbers) {
    measure_numbers[to_divisions(change.time)] = change.value;
  }
  const auto get_measure_number = [&measure_numbers](const int time) -> QString {
    return get_most_recent(measure_numbers, time).value_or("1");
  };
  QMap<int, int> tempos;
  for (const auto& change : read.tempos) {
    const auto time = to_divisions(change.time);
    const auto tempo = to_int(change.value);
    if (tempo > MAX_TEMPO) {
      warn_import_error(
          parent,
          ImportedScore::tr("The tempo in measure %1 is faster than %2 bpm")
              .arg(get_measure_number(time))
              .arg(MAX_TEMPO));
      return std::nullopt;
    }
    if (tempo < 1) {
      warn_import_error(
          parent,
          ImportedScore::tr("The tempo in measure %1 is slower than 1 bpm")
              .arg(get_measure_number(time)));
      return std::nullopt;
    }
    tempos[time] = tempo;
  }

  QMap<int, int> midi_keys;
  for (const auto& change : read.keys) {
    midi_keys[to_divisions(change.time)] = MIDDLE_C_MIDI + change.value;
  }

  QMap<int, ParsedChord> chords_dict;
  MusicXMLVoices voices;
  QMap<std::pair<int, QString>, int> pitched_voice_numbers;
  QMap<std::pair<int, QString>, int> unpitched_voice_numbers;
  for (const auto& score_note : read.notes) {
    const auto time = to_divisions(score_note.time);
    const auto is_pitched = score_note.is_pitched;
    ParsedNote note;
    note.duration = to_divisions(score_note.duration);

    // make voices and assign notes to voices
    auto& kind_voices = is_pitched ? voices.pitched : voices.unpitched;
    auto& voice_numbers =
        is_pitched ? pitched_voice_numbers : unpitched_voice_numbers;
    const auto& staff = read.staves.at(score_note.staff);
    const auto& part_name = staff.part_name;
    const auto& instrument_name = score_note.instrument_name;
    const auto part_instrument =
        std::make_pair(staff.part_number, instrument_name);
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
      voice.midi_program = score_note.midi_program;
      kind_voices.push_back(std::move(voice));
    }

    auto& chord = chords_dict[time];
    if (is_pitched) {
      if (score_note.midi_number < 0 ||
          score_note.midi_number > MAX_MIDI_NUMBER) {
        warn_import_error(
            parent,
            ImportedScore::tr("A note in measure %1 is outside the midi range")
                .arg(get_measure_number(time)));
        return std::nullopt;
      }
      note.midi_number = score_note.midi_number;
      note.septimal_quartertones = score_note.septimal_quartertones;
      chord.pitched_notes.push_back(std::move(note));
    } else {
      chord.unpitched_notes.push_back(std::move(note));
    }
  }
  if (!fits) {
    warn_import_error(parent, too_fine_error);
    return std::nullopt;
  }

  if (chords_dict.empty()) {
    QMessageBox::warning(&parent, ImportedScore::tr("Empty MusicXML error"),
                         ImportedScore::tr("No chords"));
    return std::nullopt;
  }

  // need at least one pitched/unpitched voice
  add_default_voice_if_empty(voices.pitched);
  add_default_voice_if_empty(voices.unpitched);

  ImportedScore score;
  score.voices.pitched = deduplicate_voice_names(voices.pitched, true);
  score.voices.unpitched = deduplicate_voice_names(voices.unpitched, false);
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
    const auto measure_number = get_measure_number(time);
    const auto time_delta =
        next_iterator == chords_dict.cend()
            ? std::max(get_max_duration(chord.pitched_notes),
                       get_max_duration(chord.unpitched_notes))
            : next_iterator.key() - time;
    const auto measure_words = get_measure_words(measure_number);
    // a modulation only where the key or tempo changes
    if (midi_key != last_midi_key || tempo != last_tempo) {
      Modulation modulation;
      modulation.interval = get_interval(midi_key - last_midi_key);
      modulation.tempo_ratio = Rational(tempo, last_tempo);
      modulation.words = measure_words;
      score.timeline.push_back({.content = std::move(modulation)});
    }
    Chord new_chord;
    new_chord.beats = Rational(time_delta, quarter_divisions);
    new_chord.pitched_notes =
        make_notes<PitchedNote>(chord.pitched_notes, score.voices.pitched,
                                midi_key, quarter_divisions, measure_words);
    new_chord.unpitched_notes =
        make_notes<UnpitchedNote>(chord.unpitched_notes, score.voices.unpitched,
                                  midi_key, quarter_divisions, measure_words);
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
    score.timeline.push_back({.content = std::move(new_chord)});
    last_midi_key = midi_key;
    last_tempo = tempo;
  }
  return score;
}
