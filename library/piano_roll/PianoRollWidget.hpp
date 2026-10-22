#pragma once

#include <QtWidgets/QWidget>

struct VoicesLegend;
struct NotesScene;
class QBoxLayout;
struct WindowBody;

struct PianoRollWidget : public QWidget {
  const WindowBody& window_body;

  NotesScene& notes_scene;
  // the voice legend, pinned to the right edge; left free to scroll
  // vertically on its own so a long voice list stays reachable
  VoicesLegend& legend_scene;

  QBoxLayout& row_layout;

  explicit PianoRollWidget(const WindowBody& window_body_input);
};

// redraws every scene from window_body's song, e.g. after any undoable
// change, then reapplies the current selection's highlight
void rebuild_piano_roll_scene(PianoRollWidget& widget);
