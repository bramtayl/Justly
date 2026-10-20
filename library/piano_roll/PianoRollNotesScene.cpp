#include "piano_roll/PianoRollNotesScene.hpp"

#include <QtCore/QEasingCurve>
#include <QtCore/QTimer>
#include <QtWidgets/QGraphicsItem>
#include <QtWidgets/QGraphicsView>

PianoRollNotesScene::PianoRollNotesScene(QWidget& parent_widget)
    : SceneWithView(parent_widget),
      playhead(*(new QGraphicsLineItem)),
      selection_rectangle(*(new QGraphicsRectItem)),
      playhead_timer(*(new QTimer(&parent_widget))) {
  static const auto SELECTION_OUTLINE_WIDTH = 1.0;
  static const auto SELECTION_RECTANGLE_OPACITY = 60;
  // background behind note bars
  static const auto SELECTION_Z = -1.0;

  // zoom centered on mouse
  view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
  view.setFrameShape(QFrame::NoFrame);
  // left side of the view is the y axis
  // y axis and notes scene need to have the same vertical alignment
  view.setAlignment(Qt::AlignLeft | Qt::AlignTop);

  auto playhead_pen = QPen(Qt::red);
  // dont change width after zoom
  playhead_pen.setCosmetic(true);
  playhead.setPen(playhead_pen);
  playhead.setZValue(1);
  // hidden until item is selected
  playhead.hide();
  addItem(&playhead);

  const auto selection_rectangle_color = palette().color(QPalette::Highlight);
  auto selection_rectangle_pen =
  QPen(selection_rectangle_color, SELECTION_OUTLINE_WIDTH);
  // dont change width after zoom
  selection_rectangle_pen.setCosmetic(true);
  selection_rectangle.setPen(selection_rectangle_pen);
  // same as the outline
  auto selection_rectangle_fill_color = selection_rectangle_color;
  selection_rectangle_fill_color.setAlpha(SELECTION_RECTANGLE_OPACITY);
  selection_rectangle.setBrush(selection_rectangle_fill_color);
  selection_rectangle.setZValue(SELECTION_Z);
  // hidden until item is selected
  selection_rectangle.hide();
  addItem(&selection_rectangle);
}

auto to_scene_x(const PianoRollNotesScene& notes_scene, const double time_ms)
    -> double {
  return (time_ms - notes_scene.time_axis_baseline_ms) *
         PIANO_ROLL_PIXELS_PER_MS;
}

namespace {

// (re)draws the time axis' ticks and labels, spaced (in ms) so they land
// roughly PIANO_ROLL_TARGET_TICK_PIXEL_SPACING apart on screen at the
// current time_zoom_factor -- called from rebuild_piano_roll_scene() for the
// initial build and from set_notes_view_time_zoom() whenever the zoom changes,
// since a spacing that looked right before a zoom change would otherwise crowd
// together (zooming in) or spread too far apart (zooming out)
void redraw_time_axis_ticks(PianoRollNotesScene& notes_scene) {
  // ticks are re-spaced on every zoom change to keep roughly this many
  // screen pixels between them, rather than a fixed time interval --
  // otherwise zooming in would crowd ticks together and zooming out would
  // spread them so far apart that most of the timeline carries no labels at
  // all
  static const auto PIANO_ROLL_TARGET_TICK_PIXEL_SPACING = 80.0;
  static const auto PIANO_ROLL_MS_PER_SECOND = 1000.0;
  static const auto PIANO_ROLL_NICE_STEP_ROLLOVER = 10.0;

  auto& scene = notes_scene;
  auto& time_axis_items = notes_scene.time_axis_items;

  qDeleteAll(time_axis_items);
  time_axis_items.clear();

  // picks a "nice" (1/2/5 * 10^n) tick interval, in ms, close to the raw
  // interval that would give PIANO_ROLL_TARGET_TICK_PIXEL_SPACING at the
  // current zoom -- so ticks land on round numbers (0.5s, 1s, 2s, ...)
  // rather than an arbitrary value like 437ms
  const auto raw_step_ms =
      PIANO_ROLL_TARGET_TICK_PIXEL_SPACING /
      (PIANO_ROLL_PIXELS_PER_MS * notes_scene.time_zoom_factor);
  const auto magnitude = std::pow(PIANO_ROLL_NICE_STEP_ROLLOVER,
                                  std::floor(std::log10(raw_step_ms)));
  const auto fraction = raw_step_ms / magnitude;
  auto nice_fraction = PIANO_ROLL_NICE_STEP_ROLLOVER;
  // candidate tick-step multipliers, tried in increasing order against
  // each power-of-ten magnitude -- the classic "nice numbers" progression
  // (1, 2, 5, then roll over to the next magnitude's 1) that keeps chosen
  // tick values round (0.5s, 1s, 2s, 5s, 10s, ...) instead of arbitrary
  static const QList<double> nice_step_multipliers{1.0, 2.0, 5.0};
  // cosmetic so the tick stroke width stays in device pixels rather than
  // stretching with the view's horizontal zoom transform (see
  // set_notes_view_time_zoom), matching the playhead/selection-box pens
  const auto text_color = scene.palette().color(QPalette::WindowText);
  auto tick_pen = QPen(text_color);
  tick_pen.setCosmetic(true);
  const auto nice_multiplier_iterator = std::ranges::find_if(
      nice_step_multipliers, [fraction](const double multiplier) -> auto {
        return fraction <= multiplier;
      });
  if (nice_multiplier_iterator != nice_step_multipliers.end()) {
    nice_fraction = *nice_multiplier_iterator;
  }
  const auto step_ms = nice_fraction * magnitude;
  const auto time_axis_y = notes_scene.time_axis_y;
  const auto time_axis_max_time_ms = notes_scene.time_axis_max_time_ms;
  for (auto step_number = 0; step_number * step_ms <= time_axis_max_time_ms;
       ++step_number) {
    const auto time_ms = step_number * step_ms;
    const auto tick_x = time_ms * PIANO_ROLL_PIXELS_PER_MS;
    time_axis_items.push_back(
        scene.addLine(tick_x, time_axis_y, tick_x,
                      time_axis_y + PIANO_ROLL_AXIS_TICK_LENGTH, tick_pen));

    // formats a time-axis tick label in whichever unit best suits the
    // current tick spacing (step_ms) -- milliseconds when ticks are
    // sub-second, and whole seconds once ticks are a second or more apart
    // (a nice step that big is always a whole number of seconds) -- so
    // labels stay round and readable at every zoom level rather than always
    // being expressed in one fixed unit. PIANO_ROLL_MIN_TIME_ZOOM caps the
    // step at a few seconds, so ticks never get far enough apart to need
    // minutes
    auto& label = get_reference(scene.addSimpleText([&]() -> QString {
      if (step_ms < PIANO_ROLL_MS_PER_SECOND) {
        return QString::number(std::llround(time_ms)) + "ms";
      }
      return QString::number(std::llround(time_ms / PIANO_ROLL_MS_PER_SECOND)) +
             "s";
    }()));
    // keeps the label's on-screen size constant across zoom levels --
    // without this, since the label lives in the same scene as the notes
    // it gets rendered through this view's time-axis-only x scale (see
    // set_notes_view_time_zoom()), stretching or squeezing its glyphs
    // horizontally instead of just moving the ticks further apart
    label.setFlag(QGraphicsItem::ItemIgnoresTransformations);
    label.setBrush(text_color);
    // centering would push the "0ms"/"0s" label partway into negative x --
    // the pitch axis' column, which this view can no longer scroll into (see
    // the view.setSceneRect() call in rebuild_piano_roll_scene()) --
    // so clamp every label's left edge to the axis line instead. the label's
    // boundingRect() is in device pixels (it ignores the view's transform --
    // see the ItemIgnoresTransformations flag above), while tick_x is in
    // scene units that the view later scales by time_zoom_factor, so the
    // half-width has to be converted into scene units before it's compared
    // against/subtracted from tick_x -- otherwise at high zoom a fixed
    // device-pixel width looks huge next to the shrunken scene-unit tick_x,
    // clamping far more than just the first tick and stacking several
    // labels on top of each other at the axis line
    label.setPos(
        std::max(tick_x - (label.boundingRect().width() / 2) /
                              notes_scene.time_zoom_factor,
                 PIANO_ROLL_AXIS_X),
        time_axis_y + PIANO_ROLL_AXIS_TICK_LENGTH + PIANO_ROLL_AXIS_LABEL_GAP);
    time_axis_items.push_back(&label);
  }
}

}  // namespace

void set_notes_view_time_zoom(PianoRollNotesScene& notes_scene,
                              const double new_zoom_factor) {
  notes_scene.time_zoom_factor = std::clamp(
      new_zoom_factor, PIANO_ROLL_MIN_TIME_ZOOM, PIANO_ROLL_MAX_TIME_ZOOM);
  notes_scene.view.setTransform(
      QTransform::fromScale(notes_scene.time_zoom_factor, 1.0));
  // the tick spacing (in ms) that keeps ticks ~evenly spaced on screen
  // depends on the zoom factor, so every zoom change needs a fresh set of
  // ticks/labels -- just the time axis, not a full
  // rebuild_piano_roll_scene()
  redraw_time_axis_ticks(notes_scene);
}

// draws the horizontal axis line, placed between the pitched notes above and
// the unpitched lanes below; both axes sit at x/y == PIANO_ROLL_AXIS_X, so
// the horizontal axis and the t=0 time tick meet at one corner. The line's
// endpoints are in scene coordinates and don't depend on zoom, so unlike the
// ticks/labels (redrawn by redraw_time_axis_ticks()) it's only ever drawn
// once per rebuild
void draw_time_axis(PianoRollNotesScene& notes_scene, const double axis_y,
                    const double max_time_ms) {
  notes_scene.time_axis_max_time_ms = max_time_ms;
  notes_scene.time_axis_y = axis_y;
  notes_scene.addLine(PIANO_ROLL_AXIS_X, axis_y,
                      max_time_ms * PIANO_ROLL_PIXELS_PER_MS, axis_y,
                      notes_scene.palette().color(QPalette::WindowText));
  redraw_time_axis_ticks(notes_scene);
}

void drag_playhead_to(PianoRollNotesScene& notes_scene,
                      const QPoint& viewport_pos) {
  const auto playhead_x =
      std::max(0.0, notes_scene.view.mapToScene(viewport_pos).x());
  const auto& scene_rect = notes_scene.sceneRect();
  auto& playhead = notes_scene.playhead;
  playhead.setLine(playhead_x, scene_rect.top(), playhead_x,
                   scene_rect.bottom());
  playhead.show();
}

void show_selection_rectangle(PianoRollNotesScene& notes_scene,
                              const double start_x, const double end_x) {
  Q_ASSERT(start_x <= end_x);
  const auto& scene_rect = notes_scene.sceneRect();
  auto& selection_rectangle = notes_scene.selection_rectangle;
  selection_rectangle.setRect(start_x, scene_rect.top(), end_x - start_x,
                              scene_rect.height());
  selection_rectangle.show();
}

void hide_selection_rectangle(PianoRollNotesScene& notes_scene) {
  notes_scene.selection_rectangle.hide();
}

void position_playhead(PianoRollNotesScene& notes_scene, const double time_ms,
                       const bool follow_view) {
  // how long the view takes to catch up to the playhead when playback
  // starts with the playhead already right of center -- long enough to read
  // as a deliberate scroll, short enough not to lag behind what's actually
  // playing
  static const auto PIANO_ROLL_PLAYHEAD_CATCHUP_MS = 400.0;

  const auto playhead_x = to_scene_x(notes_scene, time_ms);
  const auto& scene_rect = notes_scene.sceneRect();
  notes_scene.playhead.setLine(playhead_x, scene_rect.top(), playhead_x,
                               scene_rect.bottom());
  if (!follow_view) {
    return;
  }

  // eases a just-started playhead onto the view's center instead of
  // snapping there instantly (see PlayheadTransition for the two ways it
  // does that), then keeps it centered horizontally for the rest of
  // playback, without disturbing the user's vertical scroll position --
  // centerOn() can't scroll past the view's own scene rect (set in
  // rebuild_piano_roll_scene()), so near the start/end of the song,
  // where centering the playhead would need to scroll past that edge, it
  // instead settles as close to centered as the edge allows
  auto& view = notes_scene.view;
  const auto visible_scene_rect =
      view.mapToScene(get_reference(view.viewport()).rect()).boundingRect();
  const auto vertical_center = visible_scene_rect.center().y();

  auto& playhead_transition = notes_scene.playhead_transition;

  if (playhead_transition == PlayheadTransition::waiting_to_reach_center) {
    // view stays put; playback's own forward motion is what carries the
    // playhead across to the (fixed) center
    if (playhead_x < visible_scene_rect.center().x()) {
      return;
    }
    playhead_transition = PlayheadTransition::none;
  } else if (playhead_transition == PlayheadTransition::catching_up) {
    const auto elapsed_ms =
        static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
    if (elapsed_ms < PIANO_ROLL_PLAYHEAD_CATCHUP_MS) {
      // eases the view from where it started to exactly where the
      // playhead will be once the catch-up window ends, so the animated
      // scroll and the playhead's real-time motion converge together at
      // the center, rather than the view sliding at some arbitrary rate
      // and hoping it happens to line up
      const auto progress = elapsed_ms / PIANO_ROLL_PLAYHEAD_CATCHUP_MS;
      const auto eased_progress =
          QEasingCurve(QEasingCurve::InOutQuad).valueForProgress(progress);
      // clamped to playhead_end_ms so a clip shorter than the catch-up
      // window still eases toward where playback actually ends, rather
      // than toward a point in time it never reaches
      const auto catchup_end_x =
          to_scene_x(notes_scene, std::min(notes_scene.playhead_baseline_ms +
                                               PIANO_ROLL_PLAYHEAD_CATCHUP_MS,
                                           notes_scene.playhead_end_ms));
      const auto center_x =
          notes_scene.playhead_catchup_start_center_x +
          (eased_progress *
           (catchup_end_x - notes_scene.playhead_catchup_start_center_x));
      view.centerOn(center_x, vertical_center);
      return;
    }
    playhead_transition = PlayheadTransition::none;
  }

  view.centerOn(playhead_x, vertical_center);
}
