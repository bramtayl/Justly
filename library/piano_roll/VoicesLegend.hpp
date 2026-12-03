#pragma once

#include <QtGui/QColor>

#include "common/helpers.hpp"
#include "piano_roll/SceneWithView.hpp"

struct Song;

// for the voice legend on the right
struct VoicesLegend : public SceneWithView {
  // refits the legend when the view's scrollbar comes and goes
  QMetaObject::Connection fit_width_connection;

  explicit VoicesLegend(QWidget& parent_widget);

  // the scrollbar can change range while the base scene is destroyed, after
  // the legend is gone
  ~VoicesLegend() override;

  NO_MOVE_COPY(VoicesLegend)
};

// the color for a voice, indexed with pitched voices first, then unpitched;
// shared by the legend's swatches and the piano roll's note bars
[[nodiscard]] auto get_voice_color(int global_voice_index) -> QColor;

// lists every voice (pitched first, then unpitched) as a colored swatch +
// name, in the same order used to assign global_voice_index for coloring,
// then sizes legend_scene to exactly fit its content (plus a margin), so
// the fixed-width column stays as narrow as the longest voice name rather
// than an arbitrary guessed width
void draw_legend(VoicesLegend& legend_scene, const Song& song);
