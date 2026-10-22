#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <optional>
#include <utility>

#include "common/helpers.hpp"
#include "piano_roll/PlayheadTransition.hpp"
#include "piano_roll/SceneWithView.hpp"
#include "song/NoteEvent.hpp"

static const auto MILLISECONDS_PER_SECOND = 1000.0;
static const auto DEFAULT_PIXELS_PER_SECOND = 100.0;
static const auto MIN_PIXELS_PER_SECOND = 25.0;
static const auto MAX_PIXELS_PER_SECOND = 800.0;
static const auto PIXELS_PER_SEMITONE = 6.0;
static const auto ORIGIN_MIDI_NUMBER = 0.0;
static const auto TICK_LENGTH_PIXELS = 5.0;
static const auto TICK_TO_TEXT_GAP_PIXELS = 4.0;

// scene x is the song time in milliseconds, and scene y is the midi number
struct NotesScene : public SceneWithView {
  std::optional<double> playhead_milliseconds;
  std::optional<std::pair<double, double>> selection_bounds_milliseconds;

  QTimer& playhead_timer;
  // left of the view, so it stays put while the notes scroll
  QWidget& pitch_axis;
  QElapsedTimer playhead_elapsed_timer;
  double playback_start_milliseconds = 0;
  double playhead_end_milliseconds = 0;
  bool playhead_active = false;

  PlayheadTransition playhead_transition = PlayheadTransition::none;
  double transition_start_center_milliseconds = 0.0;
  bool playhead_dragging = false;
  double pixels_per_second = DEFAULT_PIXELS_PER_SECOND;
  double time_axis_max_time_milliseconds = 0.0;
  double origin_midi_number = ORIGIN_MIDI_NUMBER;
  double milliseconds_at_origin = 0.0;

  // pairs of midi numbers and labels
  QList<std::pair<double, QString>> pitch_axis_midi_number_labels;
  double pitch_axis_width_pixels = 0.0;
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

// for sizes that are fixed in pixels, like text and gaps
[[nodiscard]] auto pixels_to_semitones(double pixels) -> double;

// higher pitches are further up, so the y axis is flipped
[[nodiscard]] auto get_notes_view_transform(const NotesScene& notes_scene)
    -> QTransform;

// at least a minimum number of pixels wide at the current zoom
[[nodiscard]] auto get_note_bar_width_milliseconds(
    const NotesScene& notes_scene, double duration_milliseconds) -> double;

// after the pitch axis' ticks change
void fit_pitch_axis(NotesScene& notes_scene);

[[nodiscard]] auto get_pixels_per_millisecond(const NotesScene& notes_scene)
    -> double;

// when zoom changes
void set_pixels_per_second(NotesScene& notes_scene,
                           double new_pixels_per_second);

// move playhead, and possibly scroll to keep up
void move_playhead_with_scroll(NotesScene& notes_scene,
                               double time_milliseconds,
                               bool follow_view = true);

void hide_playhead(NotesScene& notes_scene);

void draw_time_axis(NotesScene& notes_scene, double origin_midi_number,
                    double max_time_milliseconds);

// moves the playhead without scrolling
// e.g. while the user drags the playhead
void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_position);

void show_selection_rectangle(NotesScene& notes_scene,
                              double start_milliseconds,
                              double end_milliseconds);

void hide_selection_rectangle(NotesScene& notes_scene);
