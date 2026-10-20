#include "piano_roll/PianoRollNotesScene.hpp"

#include <QtCore/QEasingCurve>
#include <QtCore/QTimer>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtWidgets/QGraphicsView>

namespace {

// picks a "nice" (1/2/5 * 10^n) time-axis tick interval, in ms, that lands
// ticks roughly PIANO_ROLL_TARGET_TICK_PIXEL_SPACING apart on screen at
// time_zoom_factor -- so ticks land on round numbers (0.5s, 1s, 2s, ...)
// rather than an arbitrary value like 437ms, and don't crowd together
// (zooming in) or spread too far apart (zooming out)
auto get_time_axis_step_ms(const double time_zoom_factor) -> double {
  static const auto PIANO_ROLL_TARGET_TICK_PIXEL_SPACING = 80.0;
  static const auto PIANO_ROLL_NICE_STEP_ROLLOVER = 10.0;
  // the classic "nice numbers" progression, tried in increasing order
  // against each power-of-ten magnitude, then rolling over to the next
  // magnitude's 1
  static const QList<double> nice_step_multipliers{1.0, 2.0, 5.0};

  const auto raw_step_ms = PIANO_ROLL_TARGET_TICK_PIXEL_SPACING /
                           (PIANO_ROLL_PIXELS_PER_MS * time_zoom_factor);
  const auto magnitude = std::pow(PIANO_ROLL_NICE_STEP_ROLLOVER,
                                  std::floor(std::log10(raw_step_ms)));
  const auto fraction = raw_step_ms / magnitude;
  const auto nice_multiplier_iterator = std::ranges::find_if(
      nice_step_multipliers, [fraction](const double multiplier) -> auto {
        return fraction <= multiplier;
      });
  return (nice_multiplier_iterator != nice_step_multipliers.end()
              ? *nice_multiplier_iterator
              : PIANO_ROLL_NICE_STEP_ROLLOVER) *
         magnitude;
}

// formats a time-axis tick label in whichever unit best suits the tick
// spacing -- milliseconds when ticks are sub-second, and whole seconds once
// ticks are a second or more apart (a nice step that big is always a whole
// number of seconds). PIANO_ROLL_MIN_TIME_ZOOM caps the step at a few
// seconds, so ticks never get far enough apart to need minutes
auto get_time_axis_label(const double time_ms, const double step_ms)
    -> QString {
  static const auto PIANO_ROLL_MS_PER_SECOND = 1000.0;
  if (step_ms < PIANO_ROLL_MS_PER_SECOND) {
    return QString::number(std::llround(time_ms)) + "ms";
  }
  return QString::number(std::llround(time_ms / PIANO_ROLL_MS_PER_SECOND)) +
         "s";
}

// painter is in device pixels; scene_transform maps scene to device pixels
void paint_time_axis_ticks(const PianoRollNotesScene& notes_scene,
                           QPainter& painter,
                           const QTransform& scene_transform) {
  const auto step_ms = get_time_axis_step_ms(notes_scene.time_zoom_factor);
  const auto font_metrics = QFontMetricsF(painter.font());
  const auto axis_start = scene_transform.map(
      QPointF(PIANO_ROLL_AXIS_X, notes_scene.time_axis_y));
  const auto axis_y = axis_start.y();
  const auto label_baseline_y = axis_y + PIANO_ROLL_AXIS_TICK_LENGTH +
                                PIANO_ROLL_AXIS_LABEL_GAP +
                                font_metrics.ascent();
  for (auto step_number = 0;
       step_number * step_ms <= notes_scene.time_axis_max_time_ms;
       ++step_number) {
    const auto time_ms = step_number * step_ms;
    const auto tick_x =
        scene_transform.map(QPointF(time_ms * PIANO_ROLL_PIXELS_PER_MS, 0))
            .x();
    painter.drawLine(
        QLineF(tick_x, axis_y, tick_x, axis_y + PIANO_ROLL_AXIS_TICK_LENGTH));
    // centered on its tick, except that centering would push the
    // "0ms"/"0s" label partway left of the axis, so every label's left
    // edge is clamped to the axis instead
    const auto label = get_time_axis_label(time_ms, step_ms);
    painter.drawText(
        QPointF(std::max(tick_x - (font_metrics.horizontalAdvance(label) / 2),
                         axis_start.x()),
                label_baseline_y),
        label);
  }
}

// paints an opaque gutter down the viewport's left edge, with a tick +
// label at each of pitch_axis_ticks -- pinned there horizontally, so it
// stays on screen however far the notes are scrolled, but following the
// notes vertically, so each label stays lined up with its pitch. painter
// is in device pixels; scene_transform maps scene to device pixels
void paint_pitch_axis(const PianoRollNotesScene& notes_scene,
                      QPainter& painter, const QTransform& scene_transform) {
  const auto& viewport = get_reference(notes_scene.view.viewport());
  const auto gutter_width = notes_scene.pitch_axis_width;
  painter.fillRect(QRectF(0, 0, gutter_width, viewport.height()),
                   viewport.palette().brush(viewport.backgroundRole()));

  const auto font_metrics = QFontMetricsF(painter.font());
  const auto tick_left = gutter_width - PIANO_ROLL_AXIS_TICK_LENGTH;
  for (const auto& [scene_y, label] : notes_scene.pitch_axis_ticks) {
    const auto tick_y = scene_transform.map(QPointF(0, scene_y)).y();
    painter.drawLine(QLineF(tick_left, tick_y, gutter_width, tick_y));
    painter.drawText(
        QPointF(tick_left - PIANO_ROLL_AXIS_LABEL_GAP -
                    font_metrics.horizontalAdvance(label),
                tick_y - (font_metrics.height() / 2) + font_metrics.ascent()),
        label);
  }
}

}  // namespace

PianoRollNotesScene::PianoRollNotesScene(QWidget& parent_widget)
    : SceneWithView(parent_widget),
      playhead_timer(*(new QTimer(&parent_widget))) {
  // zoom centered on mouse
  view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
  view.setFrameShape(QFrame::NoFrame);
  // the pitch axis gutter is pinned to the viewport's left edge
  view.setAlignment(Qt::AlignLeft | Qt::AlignTop);
  // drawForeground() pins the pitch axis gutter to the viewport rather than
  // the scene, so a scroll can't just shift the previous frame's pixels
  // over -- that would drag the gutter along with the notes
  view.setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
}

void PianoRollNotesScene::drawBackground(QPainter* const painter_pointer,
                                         const QRectF& rect) {
  static const auto SELECTION_OUTLINE_WIDTH = 1.0;
  static const auto SELECTION_RECTANGLE_OPACITY = 60;

  QGraphicsScene::drawBackground(painter_pointer, rect);
  if (!selection_x_bounds.has_value()) {
    return;
  }
  auto& painter = get_reference(painter_pointer);
  const auto selection_rectangle_color = palette().color(QPalette::Highlight);
  auto selection_rectangle_pen =
      QPen(selection_rectangle_color, SELECTION_OUTLINE_WIDTH);
  // dont change width after zoom
  selection_rectangle_pen.setCosmetic(true);
  // same as the outline
  auto selection_rectangle_fill_color = selection_rectangle_color;
  selection_rectangle_fill_color.setAlpha(SELECTION_RECTANGLE_OPACITY);
  const auto [start_x, end_x] = *selection_x_bounds;
  const auto& scene_rect = sceneRect();
  painter.setPen(selection_rectangle_pen);
  painter.setBrush(selection_rectangle_fill_color);
  painter.drawRect(
      QRectF(start_x, scene_rect.top(), end_x - start_x, scene_rect.height()));
}

void PianoRollNotesScene::drawForeground(QPainter* const painter_pointer,
                                         const QRectF& /*rect*/) {
  auto& painter = get_reference(painter_pointer);
  if (playhead_x.has_value()) {
    auto playhead_pen = QPen(Qt::red);
    // dont change width after zoom
    playhead_pen.setCosmetic(true);
    painter.setPen(playhead_pen);
    const auto& scene_rect = sceneRect();
    painter.drawLine(QLineF(*playhead_x, scene_rect.top(), *playhead_x,
                            scene_rect.bottom()));
  }

  // the axes are drawn in device pixels, so neither their tick lengths
  // nor their labels stretch with the view's horizontal zoom
  painter.save();
  const auto scene_transform = painter.worldTransform();
  painter.resetTransform();
  painter.setFont(font());
  painter.setPen(palette().color(QPalette::WindowText));
  paint_time_axis_ticks(*this, painter, scene_transform);
  paint_pitch_axis(*this, painter, scene_transform);
  painter.restore();
}

auto to_scene_x(const PianoRollNotesScene& notes_scene, const double time_ms)
    -> double {
  return (time_ms - notes_scene.time_axis_baseline_ms) *
         PIANO_ROLL_PIXELS_PER_MS;
}

void fit_notes_view_to_scene(PianoRollNotesScene& notes_scene) {
  const auto& scene_rect = notes_scene.sceneRect();
  const auto left = PIANO_ROLL_AXIS_X - (notes_scene.pitch_axis_width /
                                         notes_scene.time_zoom_factor);
  notes_scene.view.setSceneRect(left, scene_rect.top(),
                                scene_rect.right() - left,
                                scene_rect.height());
}

void set_notes_view_time_zoom(PianoRollNotesScene& notes_scene,
                              const double new_zoom_factor) {
  notes_scene.time_zoom_factor = std::clamp(
      new_zoom_factor, PIANO_ROLL_MIN_TIME_ZOOM, PIANO_ROLL_MAX_TIME_ZOOM);
  notes_scene.view.setTransform(
      QTransform::fromScale(notes_scene.time_zoom_factor, 1.0));
  fit_notes_view_to_scene(notes_scene);
}

// draws the horizontal axis line, placed between the pitched notes above and
// the unpitched lanes below; both axes sit at x/y == PIANO_ROLL_AXIS_X, so
// the horizontal axis and the t=0 time tick meet at one corner
void draw_time_axis(PianoRollNotesScene& notes_scene, const double axis_y,
                    const double max_time_ms) {
  notes_scene.time_axis_max_time_ms = max_time_ms;
  notes_scene.time_axis_y = axis_y;
  notes_scene.addLine(PIANO_ROLL_AXIS_X, axis_y,
                      max_time_ms * PIANO_ROLL_PIXELS_PER_MS, axis_y,
                      notes_scene.palette().color(QPalette::WindowText));
}

void drag_playhead_to(PianoRollNotesScene& notes_scene,
                      const QPoint& viewport_pos) {
  notes_scene.playhead_x =
      std::max(0.0, notes_scene.view.mapToScene(viewport_pos).x());
  notes_scene.update();
}

void hide_playhead(PianoRollNotesScene& notes_scene) {
  notes_scene.playhead_x.reset();
  notes_scene.update();
}

void show_selection_rectangle(PianoRollNotesScene& notes_scene,
                              const double start_x, const double end_x) {
  Q_ASSERT(start_x <= end_x);
  notes_scene.selection_x_bounds = {start_x, end_x};
  notes_scene.update();
}

void hide_selection_rectangle(PianoRollNotesScene& notes_scene) {
  notes_scene.selection_x_bounds.reset();
  notes_scene.update();
}

void position_playhead(PianoRollNotesScene& notes_scene, const double time_ms,
                       const bool follow_view) {
  // how long the view takes to catch up to the playhead when playback
  // starts with the playhead already right of center -- long enough to read
  // as a deliberate scroll, short enough not to lag behind what's actually
  // playing
  static const auto PIANO_ROLL_PLAYHEAD_CATCHUP_MS = 400.0;

  const auto playhead_x = to_scene_x(notes_scene, time_ms);
  notes_scene.playhead_x = playhead_x;
  notes_scene.update();
  if (!follow_view) {
    return;
  }

  // eases a just-started playhead onto the view's center instead of
  // snapping there instantly (see PlayheadTransition for the two ways it
  // does that), then keeps it centered horizontally for the rest of
  // playback, without disturbing the user's vertical scroll position --
  // centerOn() can't scroll past the view's own scene rect (set in
  // fit_notes_view_to_scene()), so near the start/end of the song,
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
