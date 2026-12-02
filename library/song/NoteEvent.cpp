#include "song/NoteEvent.hpp"

void append_timeline_events(QList<NoteEvent>& events, const Song& song,
                            PlayState& play_state, const int first_row_number,
                            const int end_row_number) {
  walk_timeline(play_state, song.timeline, first_row_number, end_row_number,
                [&events, &play_state, &song](const int row_number,
                                              const Chord& chord) -> void {
                  const auto& pitched_notes = chord.pitched_notes;
                  const auto& unpitched_notes = chord.unpitched_notes;
                  append_note_events(events, song, play_state, row_number,
                                     pitched_notes, 0,
                                     static_cast<int>(pitched_notes.size()));
                  append_note_events(events, song, play_state, row_number,
                                     unpitched_notes, 0,
                                     static_cast<int>(unpitched_notes.size()));
                });
}

auto get_note_events(const Song& song) -> QList<NoteEvent> {
  QList<NoteEvent> events;
  auto play_state = get_section_start_state(song);
  append_timeline_events(events, song, play_state, 0,
                         static_cast<int>(song.timeline.size()));
  return events;
}
