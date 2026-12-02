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

// a chord as it plays, before it's put into a section, with the absolute key
// and tempo it plays in
struct PlayedChord {
  int time = 0;
  int midi_key = 0;
  int tempo = 0;
  QString measure_words;
  Chord chord;
};

// a section as the score plays it
struct SectionPlay {
  // the section's first measure in the score, which identifies it
  int first_measure_index = 0;
  // its last
  int last_measure_index = 0;
  // the written numbers of its first and last measures
  QString first_measure_number;
  QString last_measure_number;
  // when it plays, in song divisions
  int time = 0;
};

// the sections the score plays, in the order it plays them. Each jump, e.g.
// a repeat, an ending, or a da capo, cuts the score where it jumps from and
// to, and every part of the score between cuts is a section, so each
// section always plays the same measures
template <typename ToDivisions>
[[nodiscard]] auto get_section_plays(const ReadScore& read,
                                     const ToDivisions& to_divisions)
    -> QList<SectionPlay> {
  const auto& measure_indexes = read.measure_indexes;
  const auto number_of_played_measures =
      static_cast<int>(measure_indexes.size());
  const auto jumps_to = [&measure_indexes](const int played_number) -> bool {
    return played_number == 0 || measure_indexes.at(played_number) !=
                                     measure_indexes.at(played_number - 1) + 1;
  };
  // the measures sections start at
  QSet<int> cuts;
  for (auto played_number = 0; played_number < number_of_played_measures;
       ++played_number) {
    if (jumps_to(played_number)) {
      cuts.insert(measure_indexes.at(played_number));
      if (played_number > 0) {
        // where it jumped from
        cuts.insert(measure_indexes.at(played_number - 1) + 1);
      }
    }
  }
  // where it ends, e.g. at a fine
  if (number_of_played_measures > 0) {
    cuts.insert(measure_indexes.back() + 1);
  }
  QList<SectionPlay> plays;
  for (auto played_number = 0; played_number < number_of_played_measures;
       ++played_number) {
    const auto measure_index = measure_indexes.at(played_number);
    const auto& measure_number = read.measure_numbers.at(played_number);
    if (jumps_to(played_number) || cuts.contains(measure_index)) {
      plays.push_back({.first_measure_index = measure_index,
                       .last_measure_index = measure_index,
                       .first_measure_number = measure_number.value,
                       .last_measure_number = measure_number.value,
                       .time = to_divisions(measure_number.time)});
    } else {
      auto& play = plays.back();
      play.last_measure_index = measure_index;
      play.last_measure_number = measure_number.value;
    }
  }
  return plays;
}

// how to go from one key and tempo to another, or no modulation if they're
// the same
[[nodiscard]] auto make_modulation(const int from_midi_key,
                                   const int from_tempo, const int to_midi_key,
                                   const int to_tempo,
                                   const QString& measure_words) -> Modulation {
  Modulation modulation;
  if (from_midi_key != to_midi_key || from_tempo != to_tempo) {
    modulation.interval = get_interval(to_midi_key - from_midi_key);
    modulation.tempo_ratio = Rational(to_tempo, from_tempo);
    modulation.words = measure_words;
  }
  return modulation;
}

// e.g. "m. 1–8", or, for one measure, "m. 4"
[[nodiscard]] auto get_measures_words(const QString& first_measure_number,
                                      const QString& last_measure_number)
    -> QString {
  if (first_measure_number == last_measure_number) {
    return get_measure_words(first_measure_number);
  }
  return ImportedScore::tr("m. %1–%2")
      .arg(first_measure_number, last_measure_number);
}

// puts the played chords into the sections the score plays, and the
// arrangement that plays them. Notes are relative to the key, so every time
// a section plays, it starts with the key and tempo it first played with,
// and the arrangement row that plays it modulates there from wherever the
// section before it ended. Only the first time a section plays is used, so
// e.g. a tie across a jump is only kept where it first plays
void arrange_played_chords(ImportedScore& score,
                           const QList<PlayedChord>& played_chords,
                           const QList<SectionPlay>& plays) {
  // the number of a section's first chord, by when it plays
  const auto get_first_chord_number = [&played_chords](const int time) -> int {
    return static_cast<int>(
        std::ranges::lower_bound(played_chords, time, {}, &PlayedChord::time) -
        played_chords.cbegin());
  };
  struct ArrangedSection {
    int start_midi_key = 0;
    int start_tempo = 0;
    int end_midi_key = 0;
    int end_tempo = 0;
  };
  QMap<int, int> section_numbers;
  QList<ArrangedSection> arranged_sections;
  auto current_midi_key = score.starting_midi_key;
  auto current_tempo = score.starting_tempo;
  for (auto play_number = 0; play_number < plays.size(); ++play_number) {
    const auto& play = plays.at(play_number);
    const auto first_chord_number = get_first_chord_number(play.time);
    const auto end_chord_number =
        play_number + 1 < plays.size()
            ? get_first_chord_number(plays.at(play_number + 1).time)
            : static_cast<int>(played_chords.size());
    auto section_iterator = section_numbers.constFind(play.first_measure_index);
    if (section_iterator == section_numbers.cend()) {
      // the first time the section plays
      Section section;
      ArrangedSection arranged_section{.start_midi_key = current_midi_key,
                                       .start_tempo = current_tempo};
      if (first_chord_number < end_chord_number) {
        const auto& first_chord = played_chords.at(first_chord_number);
        arranged_section.start_midi_key = first_chord.midi_key;
        arranged_section.start_tempo = first_chord.tempo;
      }
      auto last_midi_key = arranged_section.start_midi_key;
      auto last_tempo = arranged_section.start_tempo;
      for (auto chord_number = first_chord_number;
           chord_number < end_chord_number; ++chord_number) {
        const auto& played_chord = played_chords.at(chord_number);
        auto chord = played_chord.chord;
        // a modulation only where the key or tempo changes
        chord.modulation =
            make_modulation(last_midi_key, last_tempo, played_chord.midi_key,
                            played_chord.tempo, played_chord.measure_words);
        section.timeline.push_back(std::move(chord));
        last_midi_key = played_chord.midi_key;
        last_tempo = played_chord.tempo;
      }
      arranged_section.end_midi_key = last_midi_key;
      arranged_section.end_tempo = last_tempo;
      // named after its measures, unless it's the only section
      if (plays.size() > 1) {
        section.name = get_unused_name(
            score.sections, get_measures_words(play.first_measure_number,
                                               play.last_measure_number));
      } else {
        section.name = get_default_section_name();
      }
      section_iterator = section_numbers.insert(
          play.first_measure_index, static_cast<int>(score.sections.size()));
      score.sections.push_back(std::move(section));
      arranged_sections.push_back(arranged_section);
    }
    const auto section_number = section_iterator.value();
    const auto& arranged_section = arranged_sections.at(section_number);
    ArrangementRow arrangement_row;
    arrangement_row.section_name = score.sections.at(section_number).name;
    arrangement_row.modulation = make_modulation(
        current_midi_key, current_tempo, arranged_section.start_midi_key,
        arranged_section.start_tempo,
        first_chord_number < end_chord_number
            ? played_chords.at(first_chord_number).measure_words
            : QString());
    score.arrangement.push_back(std::move(arrangement_row));
    current_midi_key = arranged_section.end_midi_key;
    current_tempo = arranged_section.end_tempo;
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
    song_divisions =
        std::min(MAX_INT + 1, std::lcm(song_divisions, time.denominator));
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
    const auto divisions = time.numerator * (song_divisions / time.denominator);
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
  const auto get_measure_number =
      [&measure_numbers](const int time) -> QString {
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

  const auto plays = get_section_plays(read, to_divisions);
  // every section has to start with a chord, so add empty ones where
  // sections start with a rest. Without repeats, there's one section, which
  // starts with its first chord, as before
  if (plays.size() > 1) {
    for (const auto& play : plays) {
      chords_dict[play.time];
    }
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

  // when the last note ends
  auto end_time = 0;
  for (auto iterator = chords_dict.cbegin(); iterator != chords_dict.cend();
       ++iterator) {
    const auto& chord = iterator.value();
    end_time = std::max(
        end_time,
        iterator.key() + std::max(get_max_duration(chord.pitched_notes),
                                  get_max_duration(chord.unpitched_notes)));
  }

  // every chord as it plays, without modulations yet
  QList<PlayedChord> played_chords;
  for (auto iterator = chords_dict.cbegin(); iterator != chords_dict.cend();
       ++iterator) {
    const auto time = iterator.key();
    const auto& chord = iterator.value();
    const auto next_iterator = std::next(iterator);
    const auto midi_key =
        get_most_recent(midi_keys, time).value_or(DEFAULT_STARTING_MIDI);
    const auto measure_number = get_measure_number(time);
    auto time_delta = next_iterator == chords_dict.cend()
                          ? std::max(get_max_duration(chord.pitched_notes),
                                     get_max_duration(chord.unpitched_notes))
                          : next_iterator.key() - time;
    // a last chord without notes, added to start a section, lasts until the
    // notes still playing end, or, if none are, isn't needed
    if (time_delta == 0) {
      time_delta = end_time - time;
      if (time_delta <= 0) {
        continue;
      }
    }
    const auto measure_words = get_measure_words(measure_number);
    PlayedChord played_chord;
    played_chord.time = time;
    played_chord.midi_key = midi_key;
    played_chord.tempo =
        get_most_recent(tempos, time).value_or(DEFAULT_STARTING_TEMPO);
    played_chord.measure_words = measure_words;
    auto& new_chord = played_chord.chord;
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
    played_chords.push_back(std::move(played_chord));
  }

  arrange_played_chords(score, played_chords, plays);
  return score;
}
