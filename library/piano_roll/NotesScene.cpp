#include "piano_roll/NotesScene.hpp"

#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QPainterStateGuard>
#include <QtWidgets/QGraphicsView>

namespace {

// painter is in device pixels; scene_transform maps scene to device pixels
void paint_time_axis_ticks(const NotesScene& notes_scene, QPainter& painter,
                           const QTransform& scene_transform) {
  static const auto TARGET_PIXELS_PER_TICK = 80.0;
  static const auto TWO = 2.0;
  static const auto FIVE = 5.0;
  static const auto TEN = 10.0;
  static const auto MILLISECONDS_PER_SECOND = 1000.0;
  static const auto MIN_MILLISECONDS_PER_TICK_FOR_SECONDS = 100.0;

  const auto target_milliseconds_per_tick =
      TARGET_PIXELS_PER_TICK /
      (SCENE_UNITS_PER_MILLISECOND * notes_scene.pixels_per_x_scene_unit);
  // find the nearest upper bound which is 1/2/5 followed by 0s
  const auto floor_power_of_ten =
      std::pow(TEN, std::floor(std::log10(target_milliseconds_per_tick)));
  auto milliseconds_per_tick = TEN * floor_power_of_ten;
  if (target_milliseconds_per_tick <= floor_power_of_ten) {
    milliseconds_per_tick = floor_power_of_ten;
  } else if (target_milliseconds_per_tick <= TWO * floor_power_of_ten) {
    milliseconds_per_tick = TWO * floor_power_of_ten;
  } else if (target_milliseconds_per_tick <= FIVE * floor_power_of_ten) {
    milliseconds_per_tick = FIVE * floor_power_of_ten;
  }

  const auto origin_y_pixels =
      scene_transform.map(QPointF(0, notes_scene.origin_y_scene_units)).y();
  // positive is downwards
  const auto text_top_y_pixels =
      origin_y_pixels + TICK_LENGTH_PIXELS + TICK_TO_TEXT_GAP_PIXELS;
  for (auto step_number = 0; step_number * milliseconds_per_tick <=
                             notes_scene.time_axis_max_time_milliseconds;
       ++step_number) {
    const auto time_milliseconds = step_number * milliseconds_per_tick;
    const auto tick_x_pixels =
        scene_transform
            .map(QPointF(time_milliseconds * SCENE_UNITS_PER_MILLISECOND, 0))
            .x();
    painter.drawLine(QLineF(tick_x_pixels, origin_y_pixels, tick_x_pixels,
                            origin_y_pixels + TICK_LENGTH_PIXELS));
    // if ticks are more than 100 ms, show units of seconds instead
    const auto label =
        milliseconds_per_tick < MIN_MILLISECONDS_PER_TICK_FOR_SECONDS
            ? NotesScene::tr("%1 ms").arg(to_int(time_milliseconds))
            : NotesScene::tr("%1 s").arg(
                  QString::number(time_milliseconds / MILLISECONDS_PER_SECOND));
    // centered on tick, except the first, which shouldn't go left of the pitch.
    // empty rectangle is anchor point
    painter.drawText(
        QRectF(tick_x_pixels, text_top_y_pixels, 0, 0),
        static_cast<int>((step_number == 0 ? Qt::AlignLeft : Qt::AlignHCenter) |
                         Qt::AlignTop | Qt::TextDontClip),
        label);
  }
}

void paint_pitch_axis(const NotesScene& notes_scene, QPainter& painter,
                      const QTransform& scene_transform) {
  const auto& viewport = get_reference(notes_scene.view.viewport());
  const auto origin_x_pixels = notes_scene.origin_x_pixels;
  painter.fillRect(QRectF(0, 0, origin_x_pixels, viewport.height()),
                   viewport.palette().brush(viewport.backgroundRole()));

  const auto tick_left_x_pixels = origin_x_pixels - TICK_LENGTH_PIXELS;
  for (const auto& [tick_y_scene_units, label] : notes_scene.pitch_axis_ticks) {
    const auto tick_y_pixels =
        scene_transform.map(QPointF(0, tick_y_scene_units)).y();
    painter.drawLine(QLineF(tick_left_x_pixels, tick_y_pixels, origin_x_pixels,
                            tick_y_pixels));
    // empty rectangle is anchor point
    painter.drawText(QRectF(tick_left_x_pixels - TICK_TO_TEXT_GAP_PIXELS,
                            tick_y_pixels, 0, 0),
                     Qt::AlignRight | Qt::AlignVCenter | Qt::TextDontClip,
                     label);
  }
}

}  // namespace

NotesScene::NotesScene(QWidget& parent_widget)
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

void NotesScene::drawBackground(QPainter* const painter_pointer,
                                const QRectF& rectangle) {
  static const auto SELECTION_OUTLINE_WIDTH = 1.0;
  static const auto SELECTION_RECTANGLE_OPACITY = 60;

  QGraphicsScene::drawBackground(painter_pointer, rectangle);
  if (!selection_x_bounds_scene_units.has_value()) {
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
  const auto [start_x_scene_units, end_x_scene_units] =
      *selection_x_bounds_scene_units;
  const auto& scene_rectangle = sceneRect();
  painter.setPen(selection_rectangle_pen);
  painter.setBrush(selection_rectangle_fill_color);
  painter.drawRect(
      QRectF(QPointF(start_x_scene_units, scene_rectangle.top()),
             QPointF(end_x_scene_units, scene_rectangle.bottom())));
}

void NotesScene::drawForeground(QPainter* const painter_pointer,
                                const QRectF& /*rectangle*/) {
  auto& painter = get_reference(painter_pointer);
  if (playhead_x_scene_units.has_value()) {
    auto playhead_pen = QPen(Qt::red);
    // dont change width after zoom
    playhead_pen.setCosmetic(true);
    painter.setPen(playhead_pen);
    const auto& scene_rectangle = sceneRect();
    painter.drawLine(QLineF(*playhead_x_scene_units, scene_rectangle.top(),
                            *playhead_x_scene_units, scene_rectangle.bottom()));
  }

  // undo changes to transform, font, and pen below
  const QPainterStateGuard painter_state_guard(&painter);
  const auto scene_transform = painter.worldTransform();
  // essentially puts into device pixel mode
  painter.resetTransform();
  // make sure that the painter's font matches the scene's font
  painter.setFont(font());
  painter.setPen(palette().color(QPalette::WindowText));
  paint_time_axis_ticks(*this, painter, scene_transform);
  paint_pitch_axis(*this, painter, scene_transform);
}

auto milliseconds_to_x_scene_units(const NotesScene& notes_scene,
                                   const double time_milliseconds) -> double {
  return (time_milliseconds - notes_scene.milliseconds_at_scene_x_0) *
         SCENE_UNITS_PER_MILLISECOND;
}

void fit_notes_view_to_scene(NotesScene& notes_scene) {
  const auto& scene_rectangle = notes_scene.sceneRect();
  const auto widget_left_x_scene_units =
      -(notes_scene.origin_x_pixels / notes_scene.pixels_per_x_scene_unit);
  notes_scene.view.setSceneRect(
      widget_left_x_scene_units, scene_rectangle.top(),
      scene_rectangle.right() - widget_left_x_scene_units,
      scene_rectangle.height());
}

void set_pixels_per_x_scene_unit(NotesScene& notes_scene,
                                 const double new_pixels_per_x_scene_unit) {
  notes_scene.pixels_per_x_scene_unit =
      std::clamp(new_pixels_per_x_scene_unit, MIN_PIXELS_PER_X_SCENE_UNIT,
                 MAX_PIXELS_PER_X_SCENE_UNIT);
  notes_scene.view.setTransform(
      QTransform::fromScale(notes_scene.pixels_per_x_scene_unit, 1.0));
  fit_notes_view_to_scene(notes_scene);
}

void draw_time_axis(NotesScene& notes_scene, const double origin_y_scene_units,
                    const double max_time_milliseconds) {
  notes_scene.time_axis_max_time_milliseconds = max_time_milliseconds;
  notes_scene.origin_y_scene_units = origin_y_scene_units;
  notes_scene.addLine(0, origin_y_scene_units,
                      max_time_milliseconds * SCENE_UNITS_PER_MILLISECOND,
                      origin_y_scene_units,
                      notes_scene.palette().color(QPalette::WindowText));
}

void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_pos) {
  notes_scene.playhead_x_scene_units =
      std::max(0.0, notes_scene.view.mapToScene(viewport_pos).x());
  notes_scene.update();
}

void hide_playhead(NotesScene& notes_scene) {
  notes_scene.playhead_x_scene_units.reset();
  notes_scene.update();
}

void show_selection_rectangle(NotesScene& notes_scene,
                              const double start_x_scene_units,
                              const double end_x_scene_units) {
  Q_ASSERT(start_x_scene_units <= end_x_scene_units);
  notes_scene.selection_x_bounds_scene_units = {start_x_scene_units,
                                                end_x_scene_units};
  notes_scene.update();
}

void hide_selection_rectangle(NotesScene& notes_scene) {
  notes_scene.selection_x_bounds_scene_units.reset();
  notes_scene.update();
}

void move_playhead_with_scroll(NotesScene& notes_scene,
                               const double time_milliseconds,
                               const bool follow_view) {
  // how long the view takes to catch up to the playhead
  // if playback is shorter than this, the view won't fully catch up
  static const auto PLAYHEAD_CATCHUP_MILLISECONDS = 400.0;

  const auto playhead_x_scene_units =
      milliseconds_to_x_scene_units(notes_scene, time_milliseconds);
  notes_scene.playhead_x_scene_units = playhead_x_scene_units;
  notes_scene.update();
  if (!follow_view) {
    return;
  }

  auto& view = notes_scene.view;
  const auto visible_rectangle_scene_units =
      view.mapToScene(get_reference(view.viewport()).rect()).boundingRect();
  const auto center_y_scene_units = visible_rectangle_scene_units.center().y();

  auto& playhead_transition = notes_scene.playhead_transition;

  if (playhead_transition == PlayheadTransition::left_of_center) {
    // hold scroll, wait for playhead to move
    if (playhead_x_scene_units < visible_rectangle_scene_units.center().x()) {
      return;
    }
    playhead_transition = PlayheadTransition::none;
  } else if (playhead_transition == PlayheadTransition::right_of_center) {
    // scroll faster than the playhead is moving
    const auto elapsed_milliseconds =
        static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
    if (elapsed_milliseconds < PLAYHEAD_CATCHUP_MILLISECONDS) {
      // scroll based on transition progress
      const auto transition_start_center_x_scene_units =
          notes_scene.transition_start_center_x_scene_units;
      view.centerOn(
          transition_start_center_x_scene_units +
              (elapsed_milliseconds / PLAYHEAD_CATCHUP_MILLISECONDS *
               (milliseconds_to_x_scene_units(
                    notes_scene, notes_scene.playback_start_milliseconds +
                                     PLAYHEAD_CATCHUP_MILLISECONDS) -
                transition_start_center_x_scene_units)),
          center_y_scene_units);
      return;
    }
    playhead_transition = PlayheadTransition::none;
  }

  view.centerOn(playhead_x_scene_units, center_y_scene_units);
}
