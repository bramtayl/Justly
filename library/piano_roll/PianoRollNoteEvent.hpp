#pragma once

#include <QtCore/QList>

struct Song;

struct PianoRollNoteEvent {
  double start_time_ms = 0;
  double duration_ms = 0;
  double frequency = 0;  // only meaningful when is_pitched
  int voice_number = 0;
  double velocity = 0;
  int chord_number = 0;
  int note_number = 0;  // index within chord.pitched_notes / .unpitched_notes
  bool is_pitched = true;
};

[[nodiscard]] auto get_piano_roll_events(const Song& song)
    -> QList<PianoRollNoteEvent>;
