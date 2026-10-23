#include "piano_roll/PitchAxis.hpp"

#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtWidgets/QGraphicsView>

#include "piano_roll/NotesScene.hpp"
#include "rows/PitchedNote.hpp"
#include "song/Song.hpp"

namespace {
// octaves above C0, including the fractional part
[[nodiscard]] auto get_octave_fraction(const double midi_number) -> double {
  return (midi_number - C_0_MIDI) / HALFSTEPS_PER_OCTAVE;
}

// the midi number of C in the given octave, which should be rounded
[[nodiscard]] auto get_c_midi_number(const double octave) -> int {
  return C_0_MIDI + (to_int(octave) * HALFSTEPS_PER_OCTAVE);
}
}  // namespace

PitchAxis::PitchAxis(const NotesScene& notes_scene_input,
                     QWidget& parent_widget)
    : QWidget(&parent_widget), notes_scene(notes_scene_input) {
  // match the notes' background
  setBackgroundRole(
      get_reference(notes_scene.view.viewport()).backgroundRole());
  setAutoFillBackground(true);
}

void PitchAxis::paintEvent(QPaintEvent* /*event_pointer*/) {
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
  for (const auto& [tick_midi_number, label] : midi_number_labels) {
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

void set_pitch_axis(PitchAxis& pitch_axis,
                    const QList<NoteEvent>& note_events) {
  // how far the pitch axis extends above/below the top/bottom note
  static const auto NOTES_VERTICAL_MARGIN_SEMITONES = 3.0;

  auto& ticks = pitch_axis.midi_number_labels;
  ticks.clear();
  auto width_pixels = PIANO_ROLL_SCENE_MARGIN;
  pitch_axis.origin_midi_number = DEFAULT_ORIGIN_MIDI_NUMBER;

  auto min_midi_number = std::numeric_limits<double>::max();
  auto max_midi_number = std::numeric_limits<double>::lowest();
  for (const auto& event : note_events) {
    if (event.is_pitched) {
      const auto midi_number = frequency_to_midi_number(event.frequency);
      min_midi_number = std::min(min_midi_number, midi_number);
      max_midi_number = std::max(max_midi_number, midi_number);
    }
  }
  // only if there are pitched notes
  if (min_midi_number <= max_midi_number) {
    const auto origin_midi_number =
        min_midi_number - NOTES_VERTICAL_MARGIN_SEMITONES;
    const auto top_midi_number =
        max_midi_number + NOTES_VERTICAL_MARGIN_SEMITONES;
    const auto first_c_midi_number =
        get_c_midi_number(std::ceil(get_octave_fraction(origin_midi_number)));
    const auto last_c_midi_number =
        get_c_midi_number(std::floor(get_octave_fraction(top_midi_number)));

    const auto font_metrics = QFontMetricsF(pitch_axis.notes_scene.font());
    auto max_label_width = 0.0;
    for (auto midi_value = first_c_midi_number;
         midi_value <= last_c_midi_number;
         midi_value = midi_value + HALFSTEPS_PER_OCTAVE) {
      const auto label = get_note_name(midi_value);
      max_label_width =
          std::max(max_label_width, font_metrics.horizontalAdvance(label));
      ticks.emplace_back(midi_value, label);
    }
    width_pixels +=
        max_label_width + TICK_TO_TEXT_GAP_PIXELS + TICK_LENGTH_PIXELS;

    pitch_axis.origin_midi_number = origin_midi_number;
  }

  pitch_axis.setFixedWidth(static_cast<int>(std::ceil(width_pixels)));
  pitch_axis.update();
}
