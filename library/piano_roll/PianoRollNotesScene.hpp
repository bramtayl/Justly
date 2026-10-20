#pragma once

#include <QtCore/QElapsedTimer>
#include <optional>
#include <utility>

#include "common/helpers.hpp"
#include "piano_roll/PlayheadTransition.hpp"
#include "piano_roll/SceneWithView.hpp"
#include "song/NoteEvent.hpp"

static const auto PIANO_ROLL_PIXELS_PER_MS = 0.1;
static const auto PIANO_ROLL_DEFAULT_AXIS_Y = 0.0;
static const auto PIANO_ROLL_MIN_TIME_ZOOM = 0.25;
static const auto PIANO_ROLL_MAX_TIME_ZOOM = 8.0;
// where both axes meet: the pitch axis gutter's right edge lines up with it
// when the view is scrolled all the way left
static const auto PIANO_ROLL_AXIS_X = 0.0;
static const auto PIANO_ROLL_AXIS_TICK_LENGTH = 5.0;
static const auto PIANO_ROLL_AXIS_LABEL_GAP = 4.0;

// for note bars. The axes' ticks/labels, the playhead, and the selection box
// aren't items -- they're painted over/under the items (see drawForeground()
// and drawBackground()), so they never need to survive a clear(), never
// inflate itemsBoundingRect(), and the axes can be drawn in device pixels,
// unaffected by the view's time zoom
struct PianoRollNotesScene : public SceneWithView {
  // the playhead line's x, or nullopt while it's hidden
  std::optional<double> playhead_x;
  // the start and end x of the shaded box drawn behind the notes over the
  // current selection's timeline extent, or nullopt while there's no
  // selection -- purely visual feedback for whatever the switch table's own
  // selection already is (see apply_selection_highlight()), so it never
  // itself drives selection and stays visible for as long as that selection
  // does, including after a drag's mouse release
  std::optional<std::pair<double, double>> selection_x_bounds;

  QTimer& playhead_timer;
  QElapsedTimer playhead_elapsed_timer;
  double playhead_baseline_ms = 0;
  double playhead_end_ms = 0;
  bool playhead_active = false;

  PlayheadTransition playhead_transition = PlayheadTransition::none;
  // the view's horizontal center, in scene coordinates, at the moment a
  // catching_up transition began -- the fixed starting point the eased
  // scroll interpolates away from
  double playhead_catchup_start_center_x = 0.0;
  // true while the user is dragging the playhead with the mouse (between a
  // left-button press and release on this view); guards PianoRollWidget's
  // eventFilter MouseMove handling so ordinary mouse-move events (that
  // aren't part of a drag) don't also move the cursor
  bool playhead_dragging = false;

  // scales only this view's x axis (time), never its y axis (pitch), so
  // the time axis expands/contracts while the pitch axis stays fixed
  double time_zoom_factor = 1.0;

  // where drawForeground() paints the time axis' ticks and labels; their
  // spacing comes from time_zoom_factor at paint time, so a zoom change
  // only needs a repaint
  double time_axis_max_time_ms = 0.0;
  double time_axis_y = PIANO_ROLL_DEFAULT_AXIS_Y;
  // the absolute song time (ms) that maps to this view's x == PIANO_ROLL_AXIS_X
  // -- 0 normally, but in notes mode (rebuild_piano_roll_scene() scoped
  // to one chord's notes) it's that chord's own start time, so the axis
  // only spans the window during which the chord's notes actually play
  // instead of dragging along every silent millisecond since the song
  // began; see to_scene_x() below
  double time_axis_baseline_ms = 0.0;

  // the pitch axis' ticks, as scene y and label, painted by drawForeground()
  // in a gutter pinned to the viewport's left edge
  QList<std::pair<double, QString>> pitch_axis_ticks;
  // the gutter's width, in device pixels
  double pitch_axis_width = 0.0;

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

  explicit PianoRollNotesScene(QWidget& parent_widget);

  ~PianoRollNotesScene() override = default;

  NO_MOVE_COPY(PianoRollNotesScene)

  void drawBackground(QPainter* painter_pointer, const QRectF& rect) override;
  void drawForeground(QPainter* painter_pointer, const QRectF& rect) override;
};

// converts an absolute song time (ms) to this scene's x coordinate --
// offset by time_axis_baseline_ms, which is 0 outside notes mode (see that
// field above)
[[nodiscard]] auto to_scene_x(const PianoRollNotesScene& notes_scene,
                              double time_ms) -> double;

// sets the view's scene rect to the scene's, extended left far enough that
// the pitch axis gutter (a fixed device-pixel width, so a zoom-dependent
// scene width) covers only empty space when scrolled all the way left
void fit_notes_view_to_scene(PianoRollNotesScene& notes_scene);

// sets notes_scene's horizontal scale directly (rather than accumulating
// via QGraphicsView::scale()) so repeated zoom_in()/zoom_out() calls can't
// drift and clamping is just one std::clamp on the absolute factor; the
// vertical scale is always left at 1, so the pitch axis stays fixed while
// only the time axis expands/contracts
void set_notes_view_time_zoom(PianoRollNotesScene& notes_scene,
                              double new_zoom_factor);

// follow_view lets a caller move the playhead line without recentering the
// view on it -- used when playback has already stopped (see
// apply_selection_highlight()), where forcibly
// recentering would yank the view away from wherever the user had it
// scrolled
void position_playhead(PianoRollNotesScene& notes_scene, double time_ms,
                       bool follow_view = true);

void hide_playhead(PianoRollNotesScene& notes_scene);

// draws the time axis line at axis_y, out to max_time_ms; drawForeground()
// adds its ticks
void draw_time_axis(PianoRollNotesScene& notes_scene, double axis_y,
                    double max_time_ms);

// moves the playhead to the scene point under viewport_pos, without moving
// the view, e.g. while the user drags it
void drag_playhead_to(PianoRollNotesScene& notes_scene,
                      const QPoint& viewport_pos);

void show_selection_rectangle(PianoRollNotesScene& notes_scene, double start_x,
                              double end_x);

void hide_selection_rectangle(PianoRollNotesScene& notes_scene);
