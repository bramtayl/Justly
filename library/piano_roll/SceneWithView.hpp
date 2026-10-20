#pragma once

#include <QtWidgets/QGraphicsScene>

#include "common/helpers.hpp"

// a scene with its own view, both parented to parent_widget
struct SceneWithView : public QGraphicsScene {
  QGraphicsView& view;

  explicit SceneWithView(QWidget& parent_widget);

  ~SceneWithView() override = default;

  NO_MOVE_COPY(SceneWithView)
};
