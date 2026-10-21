#include "piano_roll/VoicesLegend.hpp"

#include <QtWidgets/QGraphicsView>

VoicesLegend::VoicesLegend(QWidget& parent_widget)
    : SceneWithView(parent_widget) {
  view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  // not interactive
  view.setFocusPolicy(Qt::NoFocus);
}
