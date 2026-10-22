#include "piano_roll/NotesScene.hpp"

#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QPainterStateGuard>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QScrollBar>

namespace {

// painter is in device pixels; scene_transform maps scene to device pixels
void paint_time_axis_ticks(const NotesScene& notes_scene, QPainter& painter,
                           const QTransform& scene_transform) {
  static const auto TARGET_PIXELS_PER_TICK = 80.0;
  static const auto TWO = 2.0;
  static const auto FIVE = 5.0;
  static const auto TEN = 10.0;

  const auto target_milliseconds_per_tick = TARGET_PIXELS_PER_TICK *
                                            MILLISECONDS_PER_SECOND /
                                            notes_scene.pixels_per_second;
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

  const auto origin_midi_number = notes_scene.origin_midi_number;
  // lower pitches are further down
  const auto tick_bottom_midi_number =
      origin_midi_number - pixels_to_semitones(TICK_LENGTH_PIXELS);
  for (auto step_number = 0; step_number * milliseconds_per_tick <=
                             notes_scene.time_axis_max_time_milliseconds;
       ++step_number) {
    // relative to the start of the axis
    const auto time_milliseconds = step_number * milliseconds_per_tick;
    const auto tick_milliseconds =
        notes_scene.milliseconds_at_origin + time_milliseconds;
    // map lines instead of drawing in scene units so the pen isn't scaled
    painter.drawLine(
        scene_transform.map(QLineF(tick_milliseconds, origin_midi_number,
                                   tick_milliseconds, tick_bottom_midi_number)));
    const auto tick_bottom_pixels = scene_transform.map(
        QPointF(tick_milliseconds, tick_bottom_midi_number));
    const auto label = NotesScene::tr("%1 s").arg(
        QString::number(time_milliseconds / MILLISECONDS_PER_SECOND));
    // centered on tick, except the first, which shouldn't go left of the pitch.
    // empty rectangle is anchor point
    painter.drawText(
        QRectF(tick_bottom_pixels.x(),
               tick_bottom_pixels.y() + TICK_TO_TEXT_GAP_PIXELS, 0, 0),
        static_cast<int>((step_number == 0 ? Qt::AlignLeft : Qt::AlignHCenter) |
                         Qt::AlignTop | Qt::TextDontClip),
        label);
  }
}

struct PitchAxis : public QWidget {
  const NotesScene& notes_scene;

  PitchAxis(const NotesScene& notes_scene_input, QWidget& parent_widget)
      : QWidget(&parent_widget), notes_scene(notes_scene_input) {
    // match the notes' background
    setBackgroundRole(
        get_reference(notes_scene.view.viewport()).backgroundRole());
    setAutoFillBackground(true);
  }

  void paintEvent(QPaintEvent* /*event_pointer*/) override {
    QPainter painter(this);
    // the scene's font, which set_pitch_axis measured the labels with
    painter.setFont(notes_scene.font());
    painter.setPen(notes_scene.palette().color(QPalette::WindowText));
    const auto& view = notes_scene.view;
    const auto viewport_transform = view.viewportTransform();
    // the axis is level with the view
    const auto viewport_top_pixels =
        get_reference(view.viewport()).geometry().top();
    // the ticks touch the notes' left edge
    const auto tick_right_x_pixels = static_cast<double>(width());
    const auto tick_left_x_pixels = tick_right_x_pixels - TICK_LENGTH_PIXELS;
    for (const auto& [tick_midi_number, label] :
         notes_scene.pitch_axis_midi_number_labels) {
      const auto tick_y_pixels =
          viewport_top_pixels +
          viewport_transform.map(QPointF(0, tick_midi_number)).y();
      painter.drawLine(QLineF(tick_left_x_pixels, tick_y_pixels,
                              tick_right_x_pixels, tick_y_pixels));
      // empty rectangle is anchor point
      painter.drawText(QRectF(tick_left_x_pixels - TICK_TO_TEXT_GAP_PIXELS,
                              tick_y_pixels, 0, 0),
                       Qt::AlignRight | Qt::AlignVCenter | Qt::TextDontClip,
                       label);
    }
  }
};

}  // namespace

NotesScene::NotesScene(QWidget& parent_widget)
    : SceneWithView(parent_widget),
      playhead_timer(*(new QTimer(&parent_widget))),
      pitch_axis(*(new PitchAxis(*this, parent_widget))) {
  // zoom centered on mouse
  view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
  view.setFrameShape(QFrame::NoFrame);
  // a narrow song starts right at the pitch axis, instead of centered
  view.setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  view.setTransform(get_notes_view_transform(*this));
  QObject::connect(view.verticalScrollBar(), &QScrollBar::valueChanged,
                   &pitch_axis, [this]() -> void { pitch_axis.update(); });
}

void NotesScene::drawBackground(QPainter* const painter_pointer,
                                const QRectF& rectangle) {
  static const auto SELECTION_OUTLINE_WIDTH = 1.0;
  static const auto SELECTION_RECTANGLE_OPACITY = 60;

  QGraphicsScene::drawBackground(painter_pointer, rectangle);
  if (!selection_bounds_milliseconds.has_value()) {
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
  const auto [start_milliseconds, end_milliseconds] =
      *selection_bounds_milliseconds;
  const auto& scene_rectangle = sceneRect();
  painter.setPen(selection_rectangle_pen);
  painter.setBrush(selection_rectangle_fill_color);
  painter.drawRect(QRectF(QPointF(start_milliseconds, scene_rectangle.top()),
                          QPointF(end_milliseconds, scene_rectangle.bottom())));
}

void NotesScene::drawForeground(QPainter* const painter_pointer,
                                const QRectF& /*rectangle*/) {
  auto& painter = get_reference(painter_pointer);
  if (playhead_milliseconds.has_value()) {
    auto playhead_pen = QPen(Qt::red);
    // dont change width after zoom
    playhead_pen.setCosmetic(true);
    painter.setPen(playhead_pen);
    const auto& scene_rectangle = sceneRect();
    painter.drawLine(QLineF(*playhead_milliseconds, scene_rectangle.top(),
                            *playhead_milliseconds, scene_rectangle.bottom()));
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
}

auto pixels_to_semitones(const double pixels) -> double {
  return pixels / PIXELS_PER_SEMITONE;
}

auto get_notes_view_transform(const NotesScene& notes_scene) -> QTransform {
  return QTransform::fromScale(get_pixels_per_millisecond(notes_scene),
                               -PIXELS_PER_SEMITONE);
}

void fit_pitch_axis(NotesScene& notes_scene) {
  auto& pitch_axis = notes_scene.pitch_axis;
  pitch_axis.setFixedWidth(
      static_cast<int>(std::ceil(notes_scene.pitch_axis_width_pixels)));
  pitch_axis.update();
}

auto get_pixels_per_millisecond(const NotesScene& notes_scene) -> double {
  return notes_scene.pixels_per_second / MILLISECONDS_PER_SECOND;
}

auto get_note_bar_width_milliseconds(const NotesScene& notes_scene,
                                     const double duration_milliseconds)
    -> double {
  static const auto MIN_NOTE_BAR_WIDTH_PIXELS = 1.0;
  return std::max(
      MIN_NOTE_BAR_WIDTH_PIXELS / get_pixels_per_millisecond(notes_scene),
      duration_milliseconds);
}

void set_pixels_per_second(NotesScene& notes_scene,
                           const double new_pixels_per_second) {
  notes_scene.pixels_per_second = std::clamp(
      new_pixels_per_second, MIN_PIXELS_PER_SECOND, MAX_PIXELS_PER_SECOND);
  notes_scene.view.setTransform(get_notes_view_transform(notes_scene));
  // keep the minimum bar width in pixels
  const auto& note_events = notes_scene.note_events;
  const auto& note_bars = notes_scene.note_bars;
  Q_ASSERT(note_bars.size() == note_events.size());
  for (auto event_index = 0; event_index < note_bars.size(); ++event_index) {
    auto& note_bar = get_reference(note_bars.at(event_index));
    auto bar_rectangle = note_bar.rect();
    bar_rectangle.setWidth(get_note_bar_width_milliseconds(
        notes_scene, note_events.at(event_index).duration_milliseconds));
    note_bar.setRect(bar_rectangle);
  }
}

void draw_time_axis(NotesScene& notes_scene, const double origin_midi_number,
                    const double max_time_milliseconds) {
  notes_scene.time_axis_max_time_milliseconds = max_time_milliseconds;
  notes_scene.origin_midi_number = origin_midi_number;
  auto axis_pen = QPen(notes_scene.palette().color(QPalette::WindowText));
  // dont change width after zoom
  axis_pen.setCosmetic(true);
  const auto milliseconds_at_origin = notes_scene.milliseconds_at_origin;
  notes_scene.addLine(milliseconds_at_origin, origin_midi_number,
                      milliseconds_at_origin + max_time_milliseconds,
                      origin_midi_number, axis_pen);
}

void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_position) {
  notes_scene.playhead_milliseconds =
      std::max(notes_scene.milliseconds_at_origin,
               notes_scene.view.mapToScene(viewport_position).x());
  notes_scene.update();
}

void hide_playhead(NotesScene& notes_scene) {
  notes_scene.playhead_milliseconds.reset();
  notes_scene.update();
}

void show_selection_rectangle(NotesScene& notes_scene,
                              const double start_milliseconds,
                              const double end_milliseconds) {
  Q_ASSERT(start_milliseconds <= end_milliseconds);
  notes_scene.selection_bounds_milliseconds = {start_milliseconds,
                                               end_milliseconds};
  notes_scene.update();
}

void hide_selection_rectangle(NotesScene& notes_scene) {
  notes_scene.selection_bounds_milliseconds.reset();
  notes_scene.update();
}

void move_playhead_with_scroll(NotesScene& notes_scene,
                               const double time_milliseconds,
                               const bool follow_view) {
  // how long the view takes to catch up to the playhead
  // if playback is shorter than this, the view won't fully catch up
  static const auto PLAYHEAD_CATCHUP_MILLISECONDS = 400.0;

  notes_scene.playhead_milliseconds = time_milliseconds;
  notes_scene.update();
  if (!follow_view) {
    return;
  }

  auto& view = notes_scene.view;
  const auto visible_center =
      view.mapToScene(get_reference(view.viewport()).rect())
          .boundingRect()
          .center();
  const auto center_midi_number = visible_center.y();

  auto& playhead_transition = notes_scene.playhead_transition;

  if (playhead_transition == PlayheadTransition::left_of_center) {
    // hold scroll, wait for playhead to move
    if (time_milliseconds < visible_center.x()) {
      return;
    }
    playhead_transition = PlayheadTransition::none;
  } else if (playhead_transition == PlayheadTransition::right_of_center) {
    // scroll faster than the playhead is moving
    const auto elapsed_milliseconds =
        static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
    if (elapsed_milliseconds < PLAYHEAD_CATCHUP_MILLISECONDS) {
      // scroll based on transition progress
      const auto transition_start_center_milliseconds =
          notes_scene.transition_start_center_milliseconds;
      const auto center_milliseconds =
          transition_start_center_milliseconds +
          (elapsed_milliseconds / PLAYHEAD_CATCHUP_MILLISECONDS *
           (notes_scene.playback_start_milliseconds +
            PLAYHEAD_CATCHUP_MILLISECONDS -
            transition_start_center_milliseconds));
      view.centerOn(center_milliseconds, center_midi_number);
      return;
    }
    playhead_transition = PlayheadTransition::none;
  }

  view.centerOn(time_milliseconds, center_midi_number);
}
