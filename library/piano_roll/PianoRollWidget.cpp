#include "piano_roll/PianoRollWidget.hpp"

#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QScrollBar>

#include "piano_roll/NotesScene.hpp"
#include "piano_roll/VoicesLegend.hpp"
#include "widgets/WindowBody.hpp"

namespace {

// sizes the pitch axis, and the widget itself, to the freshly drawn scenes
void fit_views_to_scenes(PianoRollWidget& widget) {
  auto& notes_scene = widget.notes_scene;
  fit_pitch_axis(notes_scene);

  // the widget is exactly as tall as its content (plus the chrome around
  // it): never squeezed so the notes need vertical scrolling, and never
  // stretched into blank gray space below the last note. The legend counts
  // as content too, so adding a voice makes room for its row even before it
  // has any notes
  auto& notes_scene_view = notes_scene.view;
  const auto notes_height =
      (notes_scene.sceneRect().height() * PIXELS_PER_SEMITONE) +
      (2 * notes_scene_view.frameWidth()) +
      get_reference(notes_scene_view.horizontalScrollBar()).sizeHint().height();
  const auto& legend_scene = widget.legend_scene;
  const auto legend_height =
      legend_scene.sceneRect().height() + (2 * legend_scene.view.frameWidth());
  const auto& row_margins = widget.row_layout.contentsMargins();
  const auto content_height =
      static_cast<int>(std::ceil(std::max(notes_height, legend_height) +
                                 row_margins.top() + row_margins.bottom()));
  widget.setFixedHeight(content_height);
}

}  // namespace

void rebuild_piano_roll_scene(PianoRollWidget& widget) {
  auto& notes_scene = widget.notes_scene;
  rebuild_notes_scene(notes_scene);
  draw_legend(widget.legend_scene, widget.window_body.song);
  fit_views_to_scenes(widget);
  apply_selection_highlight(notes_scene);
}

PianoRollWidget::PianoRollWidget(const WindowBody& window_body_input)
    : window_body(window_body_input),
      notes_scene(*(new NotesScene(window_body_input, *this))),
      legend_scene(*(new VoicesLegend(*this))),
      row_layout(*(new QHBoxLayout(this))) {
  // the height is set by fit_views_to_scenes() in
  // rebuild_piano_roll_scene() below
  row_layout.setSpacing(0);
  row_layout.addWidget(&notes_scene.pitch_axis);
  row_layout.addWidget(&notes_scene.view);
  row_layout.addWidget(&legend_scene.view);

  rebuild_piano_roll_scene(*this);
}
