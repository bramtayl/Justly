#include "piano_roll/SceneWithView.hpp"

#include <QtWidgets/QGraphicsView>

SceneWithView::SceneWithView(QWidget& parent_widget)
    : QGraphicsScene(&parent_widget),
      view(*(new QGraphicsView(this, &parent_widget))) {}
