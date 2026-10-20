#include "piano_roll/PianoRollNoteEvent.hpp"

#include "rows/Chord.hpp"
#include "song/Song.hpp"

namespace {

template <NoteInterface SubNote>
void append_piano_roll_events(QList<PianoRollNoteEvent>& events,
                              const PlayState& play_state, const Song& song,
                              const int chord_number,
                              const QList<SubNote>& sub_notes) {
  for (auto note_number = 0; note_number < sub_notes.size(); ++note_number) {
    const auto& sub_note = sub_notes.at(note_number);

    PianoRollNoteEvent event;
    event.start_time_ms = play_state.current_time;
    event.duration_ms = get_duration_in_milliseconds(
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

}  // namespace

auto get_piano_roll_events(const Song& song) -> QList<PianoRollNoteEvent> {
  QList<PianoRollNoteEvent> events;

  auto play_state = initialize_playstate(song);
  walk_chords(play_state, song.chords, 0, static_cast<int>(song.chords.size()),
              [&events, &play_state, &song](const int chord_number,
                                            const Chord& chord) -> void {
                append_piano_roll_events(events, play_state, song, chord_number,
                                         chord.pitched_notes);
                append_piano_roll_events(events, play_state, song, chord_number,
                                         chord.unpitched_notes);
              });
  return events;
}
