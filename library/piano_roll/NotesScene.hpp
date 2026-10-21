#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <optional>
#include <utility>

#include "common/helpers.hpp"
#include "piano_roll/PlayheadTransition.hpp"
#include "piano_roll/SceneWithView.hpp"
#include "song/NoteEvent.hpp"

static const auto SCENE_UNITS_PER_MILLISECOND = 0.1;
static const auto ORIGIN_Y_SCENE_UNITS = 0.0;
static const auto MIN_PIXELS_PER_X_SCENE_UNIT = 0.25;
static const auto MAX_PIXELS_PER_X_SCENE_UNIT = 8.0;
static const auto TICK_LENGTH_PIXELS = 5.0;
static const auto TICK_TO_TEXT_GAP_PIXELS = 4.0;

struct NotesScene : public SceneWithView {
  std::optional<double> playhead_x_scene_units;
  std::optional<std::pair<double, double>> selection_x_bounds_scene_units;

  QTimer& playhead_timer;
  QElapsedTimer playhead_elapsed_timer;
  double playback_start_milliseconds = 0;
  double playhead_end_milliseconds = 0;
  bool playhead_active = false;

  PlayheadTransition playhead_transition = PlayheadTransition::none;
  double transition_start_center_x_scene_units = 0.0;
  bool playhead_dragging = false;
  double pixels_per_x_scene_unit = 1.0;
  double time_axis_max_time_milliseconds = 0.0;
  double origin_y_scene_units = ORIGIN_Y_SCENE_UNITS;
  double milliseconds_at_scene_x_0 = 0.0;

  // pairs of y scene units and labels
  QList<std::pair<double, QString>> pitch_axis_y_scene_unit_labels;
  double origin_x_pixels = 0.0;
  QList<NoteEvent> note_events;
  QList<QGraphicsRectItem*> note_bars;
  QList<double> chord_start_times;

  explicit NotesScene(QWidget& parent_widget);

  ~NotesScene() override = default;

  NO_MOVE_COPY(NotesScene)

  void drawBackground(QPainter* painter_pointer,
                      const QRectF& rectangle) override;
  void drawForeground(QPainter* painter_pointer,
                      const QRectF& rectangle) override;

  Q_DECLARE_TR_FUNCTIONS(NotesScene)
};

[[nodiscard]] auto milliseconds_to_x_scene_units(const NotesScene& notes_scene,
                                                 double time_milliseconds)
    -> double;

// leave extra space on the left for time axis
void fit_notes_view_to_scene(NotesScene& notes_scene);

// when zoom changes
void set_pixels_per_x_scene_unit(NotesScene& notes_scene,
                                 double new_pixels_per_x_scene_unit);

// move playhead, and possibly scroll to keep up
void move_playhead_with_scroll(NotesScene& notes_scene,
                               double time_milliseconds,
                               bool follow_view = true);

void hide_playhead(NotesScene& notes_scene);

void draw_time_axis(NotesScene& notes_scene, double origin_y_scene_units,
                    double max_time_milliseconds);

// moves the playhead to the scene point under viewport_pos, without moving
// the view, e.g. while the user drags it
void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_pos);

void show_selection_rectangle(NotesScene& notes_scene,
                              double start_x_scene_units,
                              double end_x_scene_units);

void hide_selection_rectangle(NotesScene& notes_scene);
