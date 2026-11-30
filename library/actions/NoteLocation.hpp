#pragma once

#include "rows/Chord.hpp"
#include "song/Song.hpp"

template <NoteInterface SubNote>
[[nodiscard]] auto get_notes(Chord& chord) -> QList<SubNote>& {
  if constexpr (SubNote::is_pitched()) {
    return chord.pitched_notes;
  } else {
    return chord.unpitched_notes;
  }
}

template <NoteInterface SubNote>
[[nodiscard]] auto get_notes(const Chord& chord) -> const QList<SubNote>& {
  if constexpr (SubNote::is_pitched()) {
    return chord.pitched_notes;
  } else {
    return chord.unpitched_notes;
  }
}

template <NoteInterface SubNote>
[[nodiscard]] auto get_note(Chord& chord, const int note_number) -> SubNote& {
  return get_notes<SubNote>(chord)[note_number];
}

struct NoteLocation {
  int section_number;
  int chord_number;
  int note_number;
};

// calls function(location, voice_name) for every note in every section, with
// every voice's notes
template <NoteInterface SubNote, typename Function>
void for_each_note(const Song& song, Function function) {
  for (auto section_number = 0; section_number < song.sections.size();
       ++section_number) {
    const auto& timeline = get_section_timeline(song, section_number);
    for (auto chord_number = 0; chord_number < timeline.size();
         ++chord_number) {
      const auto& notes = get_notes<SubNote>(timeline.at(chord_number));
      for (auto note_number = 0; note_number < notes.size(); ++note_number) {
        function(NoteLocation{.section_number = section_number,
                              .chord_number = chord_number,
                              .note_number = note_number},
                 notes.at(note_number).voice_name);
      }
    }
  }
}

// sets the voice name of the note at location in the song's full timelines;
// the caller has to update the shown timeline
template <NoteInterface SubNote>
void set_voice_name(Song& song, const NoteLocation& location,
                    const QString& voice_name) {
  get_note<SubNote>(get_section_timeline(
                        song, location.section_number)[location.chord_number],
                    location.note_number)
      .voice_name = voice_name;
}
