#include "piano_roll/PianoRollColumnScene.hpp"

#include <QtWidgets/QGraphicsView>

PianoRollColumnScene::PianoRollColumnScene(QWidget& parent_widget)
    : SceneWithView(parent_widget) {
  view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  // not interactive
  view.setFocusPolicy(Qt::NoFocus);
}
