#pragma once

#include "common/helpers.hpp"
#include "piano_roll/SceneWithView.hpp"

// for the voice legend on the right
struct VoicesLegend : public SceneWithView {
  explicit VoicesLegend(QWidget& parent_widget);

  ~VoicesLegend() override = default;

  NO_MOVE_COPY(VoicesLegend)
};
