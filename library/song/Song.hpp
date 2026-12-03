#pragma once

#include <QtCore/QCoreApplication>
#include <optional>

#include "rows/Note.hpp"
#include "rows/PitchedVoice.hpp"
#include "rows/Section.hpp"
#include "rows/UnpitchedVoice.hpp"
#include "sound/PlayState.hpp"

struct PitchedNote;

static const auto C_0_MIDI = 12;
static const auto DEFAULT_STARTING_MIDI = MIDDLE_C_MIDI;
static const auto DEFAULT_STARTING_TEMPO = 100;
// matches starting_tempo_type in song.xsd
static const auto MAX_TEMPO = 999;
static const auto DEFAULT_STARTING_VELOCITY = 64;

// shows only some voices' notes in the timeline: the named voices, in the
// order the voices tables list them. At least one name, of either kind
struct VoiceFilter {
  QStringList pitched_voice_names = {};
  QStringList unpitched_voice_names = {};

  [[nodiscard]] auto operator==(const VoiceFilter& other_filter) const
      -> bool = default;
};

// the filter's names of SubNote's kind of voice
template <NoteInterface SubNote>
[[nodiscard]] auto get_filter_names(const VoiceFilter& voice_filter)
    -> const QStringList& {
  if constexpr (SubNote::is_pitched()) {
    return voice_filter.pitched_voice_names;
  } else {
    return voice_filter.unpitched_voice_names;
  }
}

template <NoteInterface SubNote>
[[nodiscard]] auto get_filter_names(VoiceFilter& voice_filter) -> QStringList& {
  if constexpr (SubNote::is_pitched()) {
    return voice_filter.pitched_voice_names;
  } else {
    return voice_filter.unpitched_voice_names;
  }
}

// every name in the filter, pitched first
[[nodiscard]] auto get_all_filter_names(const VoiceFilter& voice_filter)
    -> QStringList;

struct Song {
  double starting_key;
  double starting_velocity = DEFAULT_STARTING_VELOCITY;
  double starting_tempo = DEFAULT_STARTING_TEMPO;
  // what the timeline table shows: every voice's notes, or, with a
  // voice_filter, only its voices'. Use get_full_timeline for the song
  // itself, e.g. to save it
  QList<Chord> timeline;
  std::optional<VoiceFilter> voice_filter;
  // the song's timeline, while voice_filter hides part of it; otherwise empty
  QList<Chord> full_timeline;
  // the open section's chords are the full timeline, and its timeline here
  // is empty; see get_section_timeline. There is always at least one section
  QList<Section> sections;
  int section_number = 0;
  // the arrangement row the open section was opened through, which sets the
  // key, velocity, and tempo its chords start with; see
  // get_opening_arrangement_row
  int arrangement_row_number = -1;
  // the sections in the order they play; see get_arranged_timeline
  QList<ArrangementRow> arrangement;
  QList<PitchedVoice> pitched_voices;
  QList<UnpitchedVoice> unpitched_voices;

  Song();

  Q_DECLARE_TR_FUNCTIONS(Song)
};

// the voices that a SubNote's voice_name refers to
template <NoteInterface SubNote>
[[nodiscard]] auto get_voices(const Song& song) -> const auto& {
  if constexpr (SubNote::is_pitched()) {
    return song.pitched_voices;
  } else {
    return song.unpitched_voices;
  }
}

// the voice a note's voice_name refers to; see get_voice
template <NoteInterface SubNote>
[[nodiscard]] auto get_note_voice(const Song& song, const SubNote& note)
    -> const auto& {
  return get_voice(get_voices<SubNote>(song), note.voice_name);
}

template <NoteInterface SubNote>
[[nodiscard]] auto get_note_program(const Song& song, const SubNote& note)
    -> const Program& {
  const auto& voice = get_note_voice(song, note);
  return get_voice_program(
      get_some_programs(std::remove_cvref_t<decltype(voice)>::is_pitched()),
      voice);
}

// scales the chord's velocity by the note's ratio and its voice's ratio
template <NoteInterface SubNote>
[[nodiscard]] auto get_note_velocity(const Song& song, const SubNote& note,
                                     const double current_velocity) -> double {
  return current_velocity * rational_to_double(note.velocity_ratio) *
         rational_to_double(get_note_voice(song, note).velocity_ratio);
}

// every voice's notes, whether or not a voice_filter hides some of them
[[nodiscard]] auto get_full_timeline(const Song& song) -> const QList<Chord>&;

[[nodiscard]] auto get_full_timeline(Song& song) -> QList<Chord>&;

// sets the song's timeline and voice filter, and so what the timeline table
// shows; the caller has to tell the models
void set_full_timeline(Song& song, QList<Chord> full_timeline,
                       const std::optional<VoiceFilter>& voice_filter);

// updates what the timeline table shows after the full timeline changes in
// place; the caller has to tell the models
void update_shown_timeline(Song& song);

// the chords of section_number, whether or not it's open
[[nodiscard]] auto get_section_timeline(const Song& song, int section_number)
    -> const QList<Chord>&;

[[nodiscard]] auto get_section_timeline(Song& song, int section_number)
    -> QList<Chord>&;

// every section, each with its chords, e.g. to save
[[nodiscard]] auto get_full_sections(const Song& song) -> QList<Section>;

// opens section_number, through arrangement_row_number, keeping the voice
// filter; the caller has to tell the models
void open_section(Song& song, int section_number,
                  int arrangement_row_number = -1);

// arrangement_row_number, if it plays the open section; or else the first
// arrangement row that does, or -1 if none does
[[nodiscard]] auto get_opening_arrangement_row(const Song& song) -> int;

// the play state once every arrangement row before row_number has played,
// and row_number has modulated it
[[nodiscard]] auto get_arrangement_play_state(const Song& song, int row_number)
    -> PlayState;

// replaces every section and the arrangement, and opens the first section,
// showing every voice; the caller has to tell the models. Every section name
// must be unique, and every arrangement row's section must exist
void set_sections(Song& song, QList<Section> sections,
                  QList<ArrangementRow> arrangement);

// one section with the default name, holding timeline
[[nodiscard]] auto make_single_section(QList<Chord> timeline) -> QList<Section>;

// plays the one section make_single_section makes once
[[nodiscard]] auto make_single_section_arrangement() -> QList<ArrangementRow>;

// the chords the arrangement plays, in order, with every voice's notes. Each
// arrangement row's modulation is combined into the first chord after it
[[nodiscard]] auto get_arranged_timeline(const Song& song) -> QList<Chord>;

// a copy of the song as it plays, e.g. to export: one open section, holding
// get_arranged_timeline, played once
[[nodiscard]] auto get_arranged_song(const Song& song) -> Song;

// the song as the piano roll draws it and the play menu plays it: like
// get_arranged_song, but, while viewing some voices, only with their notes,
// and with its chords merged the way the timeline table shows them
struct ShownSong {
  // one open section, played once
  Song song;
  // the number in song.timeline of each arrangement row's first chord, then
  // the number of chords; empty if the shown song is only the open section
  QList<int> row_chord_numbers;
  // the number in song.timeline of the open section's first chord, where the
  // opening arrangement row plays it, or -1 if the arrangement doesn't
  // play it
  int open_chord_number = -1;
};

// every chord the arrangement plays; see ShownSong
[[nodiscard]] auto get_shown_arrangement(const Song& song) -> ShownSong;

// get_shown_arrangement, or, if the arrangement doesn't play the open
// section, only the open section, from the start
[[nodiscard]] auto get_shown_song(const Song& song) -> ShownSong;

[[nodiscard]] auto get_octave_degree(int midi_interval) -> std::tuple<int, int>;

// the starting key, velocity, and tempo
[[nodiscard]] auto get_starting_play_state(const Song& song,
                                           double current_time = 0)
    -> PlayState;

// where the open section starts: when, and with the key, velocity, and
// tempo, the opening arrangement row plays it (see
// get_opening_arrangement_row), or, if the arrangement doesn't play it, at
// the start
[[nodiscard]] auto get_section_start_state(const Song& song) -> PlayState;

// get_section_start_state, but at current_time, e.g. to play from now
[[nodiscard]] auto initialize_playstate(const Song& song,
                                        double current_time = 0) -> PlayState;

// the play state once every row before row_number has played, i.e. at
// row_number's start time, but before row_number modulates it
[[nodiscard]] auto get_play_state_before_row(const Song& song, int row_number)
    -> PlayState;

// the play state once row_number has modulated it
[[nodiscard]] auto get_play_state_at_row(const Song& song, int row_number)
    -> PlayState;

// each chord's start time, in timeline order -- chords are laid out
// back-to-back with no gaps, so a chord's own end time is simply the next
// chord's start
[[nodiscard]] auto get_row_start_times(const Song& song) -> QList<double>;

[[nodiscard]] auto get_note_name(int closest_midi) -> QString;

// the status tip for chords and pitched notes, e.g. "261.626 Hz ≈ C4 + 5
// cents; Velocity 64; 100 bpm; Start at 0 ms; Duration 600 ms"
[[nodiscard]] auto get_pitched_status(double frequency,
                                      const PlayState& play_state,
                                      double velocity, double beats_double)
    -> QString;

// the status tip for arrangement rows, e.g. "Key 261.626 Hz ≈ C4 + 5 cents;
// Velocity 64; 100 bpm; Start at 0 ms"
[[nodiscard]] auto get_modulation_status(const PlayState& play_state)
    -> QString;

// the status tip for sections: how a section changes the key, velocity, and
// tempo, and how long it lasts, in beats of the tempo it starts with, e.g.
// "Interval 81/5o-4 (+22 cents); Velocity ratio 1; Tempo ratio 1; 5 beats
// at the starting tempo". Ratios too big to write exactly are approximate
[[nodiscard]] auto get_section_status(const QList<Chord>& timeline) -> QString;

// the status tip for unpitched notes, e.g. "Velocity 64; 100 bpm; Start at 0
// ms; Duration 600 ms"
[[nodiscard]] auto get_unpitched_status(const PlayState& play_state,
                                        double velocity, double beats_double)
    -> QString;
