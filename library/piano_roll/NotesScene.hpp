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

// for note bars. The axes' ticks/labels, the playhead, and the selection box
// aren't items -- they're painted over/under the items (see drawForeground()
// and drawBackground()), so they never need to survive a clear(), never
// inflate itemsBoundingRect(), and the axes can be drawn in device pixels,
// unaffected by the view's time zoom
struct NotesScene : public SceneWithView {
  // the playhead line's x, or nullopt while it's hidden
  std::optional<double> playhead_x_scene_units;
  // the start and end x of the shaded box drawn behind the notes over the
  // current selection's timeline extent, or nullopt while there's no
  // selection -- purely visual feedback for whatever the switch table's own
  // selection already is (see apply_selection_highlight()), so it never
  // itself drives selection and stays visible for as long as that selection
  // does, including after a drag's mouse release
  std::optional<std::pair<double, double>> selection_x_bounds_scene_units;

  QTimer& playhead_timer;
  QElapsedTimer playhead_elapsed_timer;
  double playback_start_milliseconds = 0;
  double playhead_end_milliseconds = 0;
  bool playhead_active = false;

  PlayheadTransition playhead_transition = PlayheadTransition::none;
  // the view's horizontal center, in scene coordinates, at the moment a
  // right_of_center transition began -- the fixed starting point the
  // scroll interpolates away from
  double transition_start_center_x_scene_units = 0.0;
  // true while the user is dragging the playhead with the mouse (between a
  // left-button press and release on this view); guards PianoRollWidget's
  // eventFilter MouseMove handling so ordinary mouse-move events (that
  // aren't part of a drag) don't also move the cursor
  bool playhead_dragging = false;

  // scales only this view's x axis (time), never its y axis (pitch), so
  // the time axis expands/contracts while the pitch axis stays fixed
  double pixels_per_x_scene_unit = 1.0;

  // where drawForeground() paints the time axis' ticks and labels; their
  // spacing comes from pixels_per_x_scene_unit at paint time, so a zoom change
  // only needs a repaint
  double time_axis_max_time_milliseconds = 0.0;
  double origin_y_scene_units = ORIGIN_Y_SCENE_UNITS;
  // the absolute song time (ms) that maps to this view's x == 0
  // -- 0 normally, but in notes mode (rebuild_piano_roll_scene() scoped
  // to one chord's notes) it's that chord's own start time, so the axis
  // only spans the window during which the chord's notes actually play
  // instead of dragging along every silent millisecond since the song
  // began; see milliseconds_to_x_scene_units() below
  double milliseconds_at_scene_x_0 = 0.0;

  // the pitch axis' ticks, as scene y and label, painted by drawForeground()
  // in a gutter pinned to the viewport's left edge
  QList<std::pair<double, QString>> pitch_axis_ticks;
  // the gutter's width, in device pixels
  double origin_x_pixels = 0.0;

  // rebuilt every rebuild_piano_roll_scene() call; each drawn note
  // rect stores its index into this list (via QGraphicsItem::setData) so a
  // click on the rect can be traced back to the chord/note it represents
  QList<NoteEvent> events;
  // parallel to events -- the actual drawn item for each event, so a table
  // selection can be traced forward to the bar(s) it should highlight
  QList<QGraphicsRectItem*> note_items;
  // one per chord, in chord order -- lets select_chord_at_playhead()
  // find which chord a cursor time falls in without rescanning the whole
  // song on every playback tick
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
