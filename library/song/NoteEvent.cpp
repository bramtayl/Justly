#include "song/NoteEvent.hpp"

void append_chord_events(QList<NoteEvent>& events, const Song& song,
                         PlayState& play_state, const int first_chord_number,
                         const int end_chord_number) {
  walk_chords(play_state, song.chords, first_chord_number, end_chord_number,
              [&events, &play_state, &song](const int chord_number,
                                            const Chord& chord) -> void {
                const auto& pitched_notes = chord.pitched_notes;
                const auto& unpitched_notes = chord.unpitched_notes;
                append_note_events(events, song, play_state, chord_number,
                                   pitched_notes, 0,
                                   static_cast<int>(pitched_notes.size()));
                append_note_events(events, song, play_state, chord_number,
                                   unpitched_notes, 0,
                                   static_cast<int>(unpitched_notes.size()));
              });
}

auto get_note_events(const Song& song) -> QList<NoteEvent> {
  QList<NoteEvent> events;
  auto play_state = initialize_playstate(song);
  append_chord_events(events, song, play_state, 0,
                      static_cast<int>(song.chords.size()));
  return events;
}
