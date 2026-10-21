#include "piano_roll/VoicesLegend.hpp"

#include <QtWidgets/QGraphicsSimpleTextItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QScrollBar>

#include "song/Song.hpp"

namespace {
const auto LEGEND_ROW_HEIGHT = 20;

void draw_legend_row(VoicesLegend& legend_scene, const QString& name,
                     const int global_voice_index, const double row_y) {
  static const auto PIANO_ROLL_LEGEND_SWATCH_SIZE = 10.0;
  static const auto SWATCH_TO_TEXT_GAP_PIXELS = 4.0;

  legend_scene.addRect(0, row_y, PIANO_ROLL_LEGEND_SWATCH_SIZE,
                       PIANO_ROLL_LEGEND_SWATCH_SIZE, QPen(Qt::NoPen),
                       QBrush(get_voice_color(global_voice_index)));
  auto& label = get_reference(legend_scene.addSimpleText(name));
  label.setBrush(legend_scene.palette().color(QPalette::WindowText));
  // vertically centered on the swatch
  const auto swatch_center_y = row_y + (PIANO_ROLL_LEGEND_SWATCH_SIZE / 2);
  label.setPos(PIANO_ROLL_LEGEND_SWATCH_SIZE + SWATCH_TO_TEXT_GAP_PIXELS,
               swatch_center_y - (label.boundingRect().height() / 2));
}

// wide enough for the whole legend, plus the vertical scrollbar whenever a
// long voice list needs it, so the scrollbar never covers the names
void fit_legend_width(VoicesLegend& legend_scene) {
  auto& view = legend_scene.view;
  const auto& vertical_scroll_bar = get_reference(view.verticalScrollBar());
  view.setFixedWidth(
      static_cast<int>(std::ceil(legend_scene.sceneRect().width())) +
      (2 * view.frameWidth()) +
      (vertical_scroll_bar.maximum() > vertical_scroll_bar.minimum()
           ? vertical_scroll_bar.sizeHint().width()
           : 0));
}
}  // namespace

VoicesLegend::VoicesLegend(QWidget& parent_widget)
    : SceneWithView(parent_widget) {
  view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  // a short voice list starts at the top, instead of centered vertically
  view.setAlignment(Qt::AlignHCenter | Qt::AlignTop);
  // not interactive
  view.setFocusPolicy(Qt::NoFocus);
  // the scrollbar comes and goes as the dock is resized, not just on redraw
  QObject::connect(view.verticalScrollBar(), &QScrollBar::rangeChanged, this,
                   [this]() -> void { fit_legend_width(*this); });
}

auto get_voice_color(const int global_voice_index) -> QColor {
  // fixed categorical order (never cycled) -- a voice beyond the last falls
  // back to a shared "other" color rather than reusing an earlier hue. Each
  // is a different hue family, so no two are easily confused
  static const QList<QColor> voice_colors{
      QColor("royalblue"),     QColor("darkorange"), QColor("forestgreen"),
      QColor("crimson"),       QColor("darkviolet"), QColor("sienna"),
      QColor("hotpink"),       QColor("darkturquoise"), QColor("gold"),
      QColor("black"),         QColor("limegreen"),
  };
  Q_ASSERT(global_voice_index >= 0);
  if (global_voice_index < voice_colors.size()) {
    return voice_colors.at(global_voice_index);
  }
  static const auto other_voice_color = QColor("gray");
  return other_voice_color;
}

void draw_legend(VoicesLegend& legend_scene, const Song& song) {
  static const auto PIANO_ROLL_LEGEND_GAP = 10.0;

  legend_scene.clear();
  const auto voice_names =
      get_names(song.pitched_voices) + get_names(song.unpitched_voices);
  for (auto global_voice_index = 0; global_voice_index < voice_names.size();
       ++global_voice_index) {
    draw_legend_row(legend_scene, voice_names.at(global_voice_index),
                    global_voice_index, global_voice_index * LEGEND_ROW_HEIGHT);
  }

  const auto legend_bounds = legend_scene.itemsBoundingRect().adjusted(
      -PIANO_ROLL_LEGEND_GAP, -PIANO_ROLL_LEGEND_GAP, PIANO_ROLL_LEGEND_GAP,
      PIANO_ROLL_LEGEND_GAP);
  legend_scene.setSceneRect(legend_bounds);
  fit_legend_width(legend_scene);
}
