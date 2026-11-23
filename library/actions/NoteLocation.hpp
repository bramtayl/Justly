#pragma once

#include "rows/TimelineRow.hpp"

template <NoteInterface SubNote>
[[nodiscard]] auto get_notes(Chord& chord) -> QList<SubNote>& {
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

// visits every note of every chord, skipping modulations
template <NoteInterface SubNote, typename Function>
void for_each_note(QList<TimelineRow>& timeline, Function function) {
  for (auto chord_number = 0; chord_number < timeline.size(); ++chord_number) {
    auto* const chord_pointer = get_chord_pointer(timeline[chord_number]);
    if (chord_pointer == nullptr) {
      continue;
    }
    auto& notes = get_notes<SubNote>(*chord_pointer);
    for (auto note_number = 0; note_number < notes.size(); ++note_number) {
      function(chord_number, note_number, notes.at(note_number).voice_name);
    }
  }
}

struct NoteLocation {
  int chord_number;
  int note_number;
};

template <NoteInterface SubNote>
void set_voice_name(QList<TimelineRow>& timeline, const NoteLocation& location,
                    const QString& voice_name) {
  get_note<SubNote>(get_chord(timeline[location.chord_number]),
                    location.note_number)
      .voice_name = voice_name;
}
