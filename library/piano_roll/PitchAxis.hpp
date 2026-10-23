#pragma once

#include <QtWidgets/QWidget>
#include <utility>

#include "common/helpers.hpp"
#include "song/NoteEvent.hpp"

struct NotesScene;

static const auto DEFAULT_ORIGIN_MIDI_NUMBER = 0.0;

struct PitchAxis : public QWidget {
  const NotesScene& notes_scene;

  double origin_midi_number = DEFAULT_ORIGIN_MIDI_NUMBER;
  
  QList<std::pair<double, QString>> midi_number_labels;

  PitchAxis(const NotesScene& notes_scene_input, QWidget& parent_widget);

  ~PitchAxis() override = default;

  NO_MOVE_COPY(PitchAxis)

  void paintEvent(QPaintEvent* event_pointer) override;
};

// sets the origin midi number and the labels, and fits the width to them
void set_pitch_axis(PitchAxis& pitch_axis, const QList<NoteEvent>& note_events);
