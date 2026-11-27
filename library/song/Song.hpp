#pragma once

#include <QtCore/QCoreApplication>
#include <optional>

#include "rows/Note.hpp"
#include "rows/PitchedVoice.hpp"
#include "rows/UnpitchedVoice.hpp"
#include "sound/PlayState.hpp"

struct PitchedNote;
struct TimelineRow;

static const auto C_0_MIDI = 12;
static const auto DEFAULT_STARTING_MIDI = MIDDLE_C_MIDI;
static const auto DEFAULT_STARTING_TEMPO = 100;
// matches starting_tempo_type in song.xsd
static const auto MAX_TEMPO = 999;
static const auto DEFAULT_STARTING_VELOCITY = 64;

// shows only one voice's notes in the timeline
struct VoiceFilter {
  bool is_pitched = true;
  QString voice_name;

  [[nodiscard]] auto operator==(const VoiceFilter& other_filter) const
      -> bool = default;
};

struct Song {
  double starting_key;
  double starting_velocity = DEFAULT_STARTING_VELOCITY;
  double starting_tempo = DEFAULT_STARTING_TEMPO;
  // what the timeline table shows: every voice's notes, or, with a
  // voice_filter, only that voice's. Use get_full_timeline for the song
  // itself, e.g. to save it
  QList<TimelineRow> timeline;
  std::optional<VoiceFilter> voice_filter;
  // the song's timeline, while voice_filter hides part of it; otherwise empty
  QList<TimelineRow> full_timeline;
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
[[nodiscard]] auto get_full_timeline(const Song& song)
    -> const QList<TimelineRow>&;

[[nodiscard]] auto get_full_timeline(Song& song) -> QList<TimelineRow>&;

// sets the song's timeline and voice filter, and so what the timeline table
// shows; the caller has to tell the models
void set_full_timeline(Song& song, QList<TimelineRow> full_timeline,
                       const std::optional<VoiceFilter>& voice_filter);

// updates what the timeline table shows after the full timeline changes in
// place; the caller has to tell the models
void update_shown_timeline(Song& song);

// a copy of the song with every voice's notes, e.g. to export
[[nodiscard]] auto get_full_song(const Song& song) -> Song;

[[nodiscard]] auto get_octave_degree(int midi_interval) -> std::tuple<int, int>;

[[nodiscard]] auto initialize_playstate(const Song& song,
                                        double current_time = 0) -> PlayState;

// the play state once every row before row_number has played, i.e. at
// row_number's start time, but before row_number modulates it
[[nodiscard]] auto get_play_state_before_row(const Song& song, int row_number)
    -> PlayState;

// the play state once row_number has modulated it
[[nodiscard]] auto get_play_state_at_row(const Song& song, int row_number)
    -> PlayState;

// each timeline row's start time, in timeline order -- chords are laid out
// back-to-back with no gaps, so a chord's own end time is simply the next
// chord's start, and a modulation starts when the next chord does
[[nodiscard]] auto get_row_start_times(const Song& song) -> QList<double>;

[[nodiscard]] auto get_note_name(int closest_midi) -> QString;

// the status tip for chords and pitched notes, e.g. "261.626 Hz ≈ C4 + 5
// cents; Velocity 64; 100 bpm; Start at 0 ms; Duration 600 ms"
[[nodiscard]] auto get_pitched_status(double frequency,
                                      const PlayState& play_state,
                                      double velocity, double beats_double)
    -> QString;

// the status tip for modulations, e.g. "Key 261.626 Hz ≈ C4 + 5 cents;
// Velocity 64; 100 bpm; Start at 0 ms"
[[nodiscard]] auto get_modulation_status(const PlayState& play_state)
    -> QString;

// the status tip for unpitched notes, e.g. "Velocity 64; 100 bpm; Start at 0
// ms; Duration 600 ms"
[[nodiscard]] auto get_unpitched_status(const PlayState& play_state,
                                        double velocity, double beats_double)
    -> QString;
