#pragma once

#include <QtCore/QList>

#include "rows/Chord.hpp"
#include "song/Song.hpp"

// one note as it plays, e.g. to draw in the piano roll, or to check before
// sending anything to the sequencer
struct NoteEvent {
  double start_time_milliseconds = 0;
  double duration_milliseconds = 0;
  double frequency = 0;  // only meaningful when is_pitched
  int voice_number = 0;
  double velocity = 0;
  int chord_number = 0;
  int note_number = 0;  // index within chord.pitched_notes / .unpitched_notes
  bool is_pitched = true;
};

// appends an event for each of sub_notes [first_note_number,
// first_note_number + number_of_notes), starting at play_state's current time
template <NoteInterface SubNote>
void append_note_events(QList<NoteEvent>& events, const Song& song,
                        const PlayState& play_state, const int chord_number,
                        const QList<SubNote>& sub_notes,
                        const int first_note_number,
                        const int number_of_notes) {
  for (auto note_number = first_note_number;
       note_number < first_note_number + number_of_notes; ++note_number) {
    const auto& sub_note = sub_notes.at(note_number);

    NoteEvent event;
    event.start_time_milliseconds = play_state.current_time;
    event.duration_milliseconds = get_duration_in_milliseconds(
        play_state.current_tempo, rational_to_double(sub_note.beats));
    event.velocity =
        get_note_velocity(song, sub_note, play_state.current_velocity);
    event.chord_number = chord_number;
    event.note_number = note_number;
    event.voice_number =
        get_voice_number(get_voices<SubNote>(song), sub_note.voice_name);
    event.is_pitched = SubNote::is_pitched();
    if constexpr (SubNote::is_pitched()) {
      event.frequency =
          play_state.current_key * interval_to_double(sub_note.interval);
    }
    events.push_back(event);
  }
}

// appends an event for every note of timeline rows [first_row_number,
// end_row_number), stepping play_state through them
void append_timeline_events(QList<NoteEvent>& events, const Song& song,
                            PlayState& play_state, int first_row_number,
                            int end_row_number);

// every note of the open section, from where it starts; see
// get_section_start_state
[[nodiscard]] auto get_note_events(const Song& song) -> QList<NoteEvent>;
