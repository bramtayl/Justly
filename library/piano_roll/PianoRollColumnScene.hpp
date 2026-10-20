#pragma once

#include "common/helpers.hpp"
#include "piano_roll/SceneWithView.hpp"

// for the axis on the left and the voice legend on the right
struct PianoRollColumnScene : public SceneWithView {
  explicit PianoRollColumnScene(QWidget& parent_widget);

  ~PianoRollColumnScene() override = default;

  NO_MOVE_COPY(PianoRollColumnScene)
};
