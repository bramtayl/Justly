#include "piano_roll/NotesScene.hpp"

#include <QtCore/QTimer>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtGui/QPainterStateGuard>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QScrollBar>

#include "piano_roll/VoicesLegend.hpp"
#include "widgets/SwitchColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/WindowBody.hpp"

namespace {
const auto PIANO_ROLL_SCENE_MARGIN = 10.0;
const auto UNPITCHED_LANE_HEIGHT = 20;

template <NoteInterface SubNote>
[[nodiscard]] auto get_notes_end_milliseconds(const PlayState& play_state,
                                              const QList<SubNote>& notes,
                                              const int first_note_number,
                                              const int number_of_notes,
                                              double end_milliseconds)
    -> double {
  const auto end_note_number = std::min(first_note_number + number_of_notes,
                                        static_cast<int>(notes.size()));
  for (auto note_number = first_note_number; note_number < end_note_number;
       ++note_number) {
    end_milliseconds =
        std::max(end_milliseconds,
                 play_state.current_time +
                     get_duration_in_milliseconds(
                         play_state.current_tempo,
                         rational_to_double(notes.at(note_number).beats)));
  }
  return end_milliseconds;
}

auto get_chord_number_at_time(const QList<double>& chord_start_times,
                              const double time_milliseconds) -> int {
  // callers skip songs with no chords, and the first chord starts at 0
  Q_ASSERT(!chord_start_times.empty());
  Q_ASSERT(time_milliseconds >= chord_start_times.front());
  // upper_bound returns end() (size) for times past the last chord
  return static_cast<int>(std::ranges::distance(
             chord_start_times.begin(),
             std::ranges::upper_bound(chord_start_times, time_milliseconds))) -
         1;
}

// the number (in notes_scene.note_events) of the note bar at the
// position, if there is one
auto get_note_event_number_at_position(const NotesScene& notes_scene,
                                       const QPoint& viewport_position)
    -> std::optional<int> {
  const auto& view = notes_scene.view;
  for (auto* const item_pointer : notes_scene.items(
           view.mapToScene(viewport_position), Qt::IntersectsItemShape,
           Qt::DescendingOrder, view.transform())) {
    const auto note_event_number_data = get_reference(item_pointer).data(0);
    if (note_event_number_data.isValid()) {
      return note_event_number_data.toInt();
    }
  }
  return std::nullopt;
}

auto get_chord_number_at_position(const NotesScene& notes_scene,
                                  const QPoint& viewport_position) -> int {
  const auto maybe_note_event_number =
      get_note_event_number_at_position(notes_scene, viewport_position);
  if (maybe_note_event_number.has_value()) {
    return notes_scene.note_events.at(*maybe_note_event_number).chord_number;
  }
  const auto scene_position = notes_scene.view.mapToScene(viewport_position);
  // if position is to the left of the origin, the chord containing the origin
  return get_chord_number_at_time(
      notes_scene.chord_start_times,
      std::max(notes_scene.milliseconds_at_origin, scene_position.x()));
}

void select_chord_rows(NotesScene& notes_scene, const int from_chord_number,
                       const int to_chord_number) {
  auto& switch_table = notes_scene.window_body.switch_column.switch_table;
  if (switch_table.delegate.current_row_type != RowType::chord_type) {
    return;
  }
  const auto number_of_chords =
      static_cast<int>(notes_scene.chord_start_times.size());
  Q_ASSERT(from_chord_number >= 0 && from_chord_number < number_of_chords);
  Q_ASSERT(to_chord_number >= 0 && to_chord_number < number_of_chords);
  const auto first_chord_number = std::min(from_chord_number, to_chord_number);
  const auto last_chord_number = std::max(from_chord_number, to_chord_number);

  // for performance, skip if the right rows are already selected
  if (!get_selection_model(switch_table).selection().empty()) {
    const auto& range = get_only_range(switch_table);
    if (range.top() == first_chord_number &&
        range.bottom() == last_chord_number) {
      return;
    }
  }

  auto& chords_model = switch_table.chords_model;
  notes_scene.selecting_chord_from_playhead = true;
  select_rows_and_scroll(switch_table,
                         chords_model.index(first_chord_number, 0),
                         chords_model.index(last_chord_number, 0),
                         chords_model.index(to_chord_number, 0));
  notes_scene.selecting_chord_from_playhead = false;
}

// do not call within move_playhead_with_scroll
// because move_playhead_with_scroll can be called after a table selection
// doing so would override user selection
void select_chord_row_at_time(NotesScene& notes_scene,
                              const double time_milliseconds) {
  const auto& chord_start_times = notes_scene.chord_start_times;
  if (chord_start_times.empty()) {
    return;
  }
  const auto chord_number =
      get_chord_number_at_time(chord_start_times, time_milliseconds);
  select_chord_rows(notes_scene, chord_number, chord_number);
}

void select_note_row_for_bar(SwitchTable& switch_table,
                             const NoteEvent& event) {
  const auto is_pitched = event.is_pitched;
  Q_ASSERT(
      switch_table.delegate.current_row_type ==
      (is_pitched ? RowType::pitched_note_type : RowType::unpitched_note_type));
  Q_ASSERT((is_pitched
                ? switch_table.pitched_notes_model.parent_chord_number
                : switch_table.unpitched_notes_model.parent_chord_number) ==
           event.chord_number);

  const auto note_index =
      is_pitched
          ? switch_table.pitched_notes_model.index(event.note_number, 0)
          : switch_table.unpitched_notes_model.index(event.note_number, 0);
  // for performance, skip if right row is already selected
  if (!get_selection_model(switch_table).selection().empty()) {
    const auto& range = get_only_range(switch_table);
    const auto note_number = event.note_number;
    if (range.top() == note_number && range.bottom() == note_number) {
      return;
    }
  }
  select_row_and_scroll(switch_table, note_index);
}

// scrolling disbaled during move_playhead_with_scroll to prevent conflict
void enable_scrolling(NotesScene& notes_scene, const bool enabled) {
  get_reference(notes_scene.view.horizontalScrollBar()).setEnabled(enabled);
}

// in notes mode the switch table only shows one chord's notes at a time, so
// the piano roll mirrors that rather than keep drawing every other chord's
// notes alongside them
auto get_shown_events(const Song& song, const int notes_mode_chord_number)
    -> QList<NoteEvent> {
  auto events = get_note_events(song);
  if (notes_mode_chord_number != -1) {
    events.removeIf([notes_mode_chord_number](const NoteEvent& event) -> bool {
      return event.chord_number != notes_mode_chord_number;
    });
  }
  return events;
}

// greedily packs unpitched notes into the fewest lanes with no time overlap,
// rather than giving every unpitched voice its own fixed lane -- voice
// identity is carried by bar color (+ the legend) instead. Parallel to
// events, with -1 for pitched events
auto get_unpitched_lanes(const QList<NoteEvent>& events) -> QList<int> {
  QList<int> lanes;
  QList<double> lane_end_times;
  for (const auto& event : events) {
    if (event.is_pitched) {
      lanes.push_back(-1);
      continue;
    }
    const auto lane = static_cast<int>(
        std::ranges::find_if(lane_end_times,
                             [&event](const double end_time) -> bool {
                               return end_time <= event.start_time_milliseconds;
                             }) -
        lane_end_times.begin());
    if (lane == lane_end_times.size()) {
      lane_end_times.push_back(0);
    }
    lane_end_times[lane] =
        event.start_time_milliseconds + event.duration_milliseconds;
    lanes.push_back(lane);
  }
  return lanes;
}

// sets the pitch axis' ticks to a note-name label at every octave (C) at or
// above the lowest pitched note present, up through the highest octave that
// still fits within a fixed margin above the highest note -- ticks beyond
// either margin would just sit off the visible graph, so they're skipped --
// and sizes its gutter to fit the widest label. Returns the horizontal axis'
// midi number, a fixed few semitones below the lowest note (not snapped to
// any tick), so the lowest note's bar never reads as glued to the axis line
auto set_pitch_axis(NotesScene& notes_scene) -> double {
  // how far below the lowest note the horizontal axis sits -- enough that
  // the lowest note's bar never reads as glued to (or nearly touching) the
  // axis line, without wasting a full octave of empty space underneath it
  static const auto PIANO_ROLL_AXIS_PITCH_MARGIN_SEMITONES = 3.0;

  auto& ticks = notes_scene.pitch_axis_midi_number_labels;
  ticks.clear();
  notes_scene.pitch_axis_width_pixels = PIANO_ROLL_SCENE_MARGIN;

  auto min_midi = std::numeric_limits<double>::max();
  auto max_midi = std::numeric_limits<double>::lowest();
  for (const auto& event : notes_scene.note_events) {
    if (event.is_pitched) {
      const auto midi_number = frequency_to_midi_number(event.frequency);
      min_midi = std::min(min_midi, midi_number);
      max_midi = std::max(max_midi, midi_number);
    }
  }
  if (min_midi > max_midi) {
    return ORIGIN_MIDI_NUMBER;
  }

  const auto axis_pitch = min_midi - PIANO_ROLL_AXIS_PITCH_MARGIN_SEMITONES;
  const auto top_pitch = max_midi + PIANO_ROLL_AXIS_PITCH_MARGIN_SEMITONES;
  const auto first_octave =
      C_0_MIDI +
      to_int(std::ceil((axis_pitch - C_0_MIDI) / HALFSTEPS_PER_OCTAVE)) *
          HALFSTEPS_PER_OCTAVE;
  const auto last_octave =
      C_0_MIDI +
      to_int(std::floor((top_pitch - C_0_MIDI) / HALFSTEPS_PER_OCTAVE)) *
          HALFSTEPS_PER_OCTAVE;

  const auto font_metrics = QFontMetricsF(notes_scene.font());
  auto max_label_width = 0.0;
  for (auto midi_value = first_octave; midi_value <= last_octave;
       midi_value = midi_value + HALFSTEPS_PER_OCTAVE) {
    const auto label = get_note_name(midi_value);
    max_label_width =
        std::max(max_label_width, font_metrics.horizontalAdvance(label));
    ticks.emplace_back(midi_value, label);
  }
  notes_scene.pitch_axis_width_pixels +=
      max_label_width + TICK_TO_TEXT_GAP_PIXELS + TICK_LENGTH_PIXELS;

  return axis_pitch;
}

void draw_note_bars(NotesScene& notes_scene, const int number_of_pitched_voices,
                    const double origin_midi_number) {
  static const auto PIANO_ROLL_NOTE_BAR_THICKNESS = 4.0;
  static const auto PIANO_ROLL_UNPITCHED_LANE_GAP = 30.0;

  const auto& note_events = notes_scene.note_events;
  const auto unpitched_lanes = get_unpitched_lanes(note_events);
  const auto bar_thickness_semitones =
      pixels_to_semitones(PIANO_ROLL_NOTE_BAR_THICKNESS);
  const auto lane_height_semitones = pixels_to_semitones(UNPITCHED_LANE_HEIGHT);
  // unpitched lanes stack downwards from here
  const auto unpitched_lanes_top_midi_number =
      origin_midi_number - pixels_to_semitones(PIANO_ROLL_UNPITCHED_LANE_GAP);

  auto& note_bars = notes_scene.note_bars;
  for (auto event_index = 0; event_index < note_events.size(); ++event_index) {
    const auto& event = note_events.at(event_index);
    const auto width = get_note_bar_width_milliseconds(
        notes_scene, event.duration_milliseconds);

    const auto is_pitched = event.is_pitched;
    // pitched bars center on their exact pitch line (one semitone = 6px);
    // unpitched lanes are much taller 20px bands, so their bars center
    // within the band instead. Using the band offset for pitched notes too
    // would push low notes' bars several pixels below their true pitch line
    // -- enough to dip below the horizontal axis for the lowest notes in a
    // song.
    const auto bar_center_midi_number =
        is_pitched
            ? frequency_to_midi_number(event.frequency)
            : unpitched_lanes_top_midi_number -
                  (unpitched_lanes.at(event_index) * lane_height_semitones) -
                  (lane_height_semitones / 2);

    const auto global_voice_index =
        is_pitched ? event.voice_number
                   : number_of_pitched_voices + event.voice_number;
    auto& note_bar = get_reference(notes_scene.addRect(
        event.start_time_milliseconds,
        bar_center_midi_number - (bar_thickness_semitones / 2), width,
        bar_thickness_semitones, QPen(Qt::NoPen),
        QBrush(get_voice_color(global_voice_index))));
    // lets the double-click event filter trace a clicked rect back to the
    // NoteEvent (and thus chord/note) it represents
    note_bar.setData(0, event_index);
    note_bars.push_back(&note_bar);
  }
}

// stops the playback timer driving the playhead, and gives scrolling back
// to the user; shared by stopping playback early and reaching its end
void end_playhead_animation(NotesScene& notes_scene) {
  notes_scene.playhead_timer.stop();
  notes_scene.playhead_active = false;
  enable_scrolling(notes_scene, true);
}

// painter is in device pixels; scene_transform maps scene to device pixels
void paint_time_axis_ticks(const NotesScene& notes_scene, QPainter& painter,
                           const QTransform& scene_transform) {
  static const auto TARGET_PIXELS_PER_TICK = 80.0;
  static const auto TWO = 2.0;
  static const auto FIVE = 5.0;
  static const auto TEN = 10.0;

  const auto target_milliseconds_per_tick = TARGET_PIXELS_PER_TICK *
                                            MILLISECONDS_PER_SECOND /
                                            notes_scene.pixels_per_second;
  // find the nearest upper bound which is 1/2/5 followed by 0s
  const auto floor_power_of_ten =
      std::pow(TEN, std::floor(std::log10(target_milliseconds_per_tick)));
  auto milliseconds_per_tick = TEN * floor_power_of_ten;
  if (target_milliseconds_per_tick <= floor_power_of_ten) {
    milliseconds_per_tick = floor_power_of_ten;
  } else if (target_milliseconds_per_tick <= TWO * floor_power_of_ten) {
    milliseconds_per_tick = TWO * floor_power_of_ten;
  } else if (target_milliseconds_per_tick <= FIVE * floor_power_of_ten) {
    milliseconds_per_tick = FIVE * floor_power_of_ten;
  }

  const auto origin_midi_number = notes_scene.origin_midi_number;
  // lower pitches are further down
  const auto tick_bottom_midi_number =
      origin_midi_number - pixels_to_semitones(TICK_LENGTH_PIXELS);
  for (auto step_number = 0; step_number * milliseconds_per_tick <=
                             notes_scene.time_axis_max_time_milliseconds;
       ++step_number) {
    // relative to the start of the axis
    const auto time_milliseconds = step_number * milliseconds_per_tick;
    const auto tick_milliseconds =
        notes_scene.milliseconds_at_origin + time_milliseconds;
    // map lines instead of drawing in scene units so the pen isn't scaled
    painter.drawLine(scene_transform.map(
        QLineF(tick_milliseconds, origin_midi_number, tick_milliseconds,
               tick_bottom_midi_number)));
    const auto tick_bottom_pixels = scene_transform.map(
        QPointF(tick_milliseconds, tick_bottom_midi_number));
    const auto label = NotesScene::tr("%1 s").arg(
        QString::number(time_milliseconds / MILLISECONDS_PER_SECOND));
    // centered on tick, except the first, which shouldn't go left of the pitch.
    // empty rectangle is anchor point
    painter.drawText(
        QRectF(tick_bottom_pixels.x(),
               tick_bottom_pixels.y() + TICK_TO_TEXT_GAP_PIXELS, 0, 0),
        static_cast<int>((step_number == 0 ? Qt::AlignLeft : Qt::AlignHCenter) |
                         Qt::AlignTop | Qt::TextDontClip),
        label);
  }
}

struct PitchAxis : public QWidget {
  const NotesScene& notes_scene;

  PitchAxis(const NotesScene& notes_scene_input, QWidget& parent_widget)
      : QWidget(&parent_widget), notes_scene(notes_scene_input) {
    // match the notes' background
    setBackgroundRole(
        get_reference(notes_scene.view.viewport()).backgroundRole());
    setAutoFillBackground(true);
  }

  void paintEvent(QPaintEvent* /*event_pointer*/) override {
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
    for (const auto& [tick_midi_number, label] :
         notes_scene.pitch_axis_midi_number_labels) {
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
};

}  // namespace

void apply_selection_highlight(NotesScene& notes_scene) {
  static const auto PIANO_ROLL_HIGHLIGHT_PEN_WIDTH = 2.0;

  const auto& song = notes_scene.window_body.song;
  const auto& selection = notes_scene.selection;
  const auto& note_events = notes_scene.note_events;

  const auto row_type = selection.row_type;
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;
  const auto is_chord_selection = row_type == RowType::chord_type;
  const auto is_note_selection = is_note_type(row_type);

  const auto in_selected_rows = [first_row_number,
                                 number_of_rows](const int row_number) -> bool {
    return row_number >= first_row_number &&
           row_number < first_row_number + number_of_rows;
  };
  // a chord-row selection highlights every note in the selected chords, a
  // note-row selection highlights only same-kind notes at those row
  // numbers within their one parent chord. Voice-row selections (and no
  // selection at all, encoded as number_of_rows == 0) have no timeline
  // position and always highlight nothing.
  const auto is_selected = [&](const NoteEvent& event) -> bool {
    if (is_chord_selection) {
      return in_selected_rows(event.chord_number);
    }
    return is_note_selection && event.chord_number == selection.chord_number &&
           event.is_pitched == (row_type == RowType::pitched_note_type) &&
           in_selected_rows(event.note_number);
  };

  // styles each note bar's pen (note_bars is parallel to note_events), leaving
  // highlighted_bounds as the union of the highlighted bars' scene bounds (a
  // null rect if none are highlighted) so it can be scrolled into view below
  QRectF highlighted_bounds;
  auto& note_bars = notes_scene.note_bars;
  Q_ASSERT(note_bars.size() == note_events.size());
  for (auto event_index = 0; event_index < note_bars.size(); ++event_index) {
    auto& note_bar = get_reference(note_bars.at(event_index));
    if (is_selected(note_events.at(event_index))) {
      // cosmetic so the highlight stroke stays a constant device-pixel
      // width instead of stretching with the notes view's horizontal zoom
      // transform (see set_pixels_per_second) -- otherwise at high zoom
      // the selected note's right edge is oversized enough to look like a
      // stray, unlabeled extra tick past the note's true end time
      auto highlight_pen =
          QPen(notes_scene.palette().color(QPalette::WindowText),
               PIANO_ROLL_HIGHLIGHT_PEN_WIDTH);
      highlight_pen.setCosmetic(true);
      note_bar.setPen(highlight_pen);
      highlighted_bounds =
          highlighted_bounds.united(note_bar.sceneBoundingRect());
    } else {
      note_bar.setPen(QPen(Qt::NoPen));
    }
  }

  const auto has_selection =
      (is_chord_selection || is_note_selection) && number_of_rows > 0;

  if (!has_selection) {
    if (!notes_scene.playhead_active) {
      hide_playhead(notes_scene);
    }
    return;
  }

  const auto range_start_milliseconds =
      get_selection_time_bounds(song, selection).first;

  // playback already owns the cursor line while it's running, and so does
  // an in-progress manual drag (which set it more precisely than a chord's
  // start time); a selection change caused by select_chord_rows() itself
  // shouldn't reposition the cursor either, since it's just
  // reporting where the cursor already is -- don't yank it away from any
  // of the three just because the table selection changed underneath it
  if (!notes_scene.playhead_active && !notes_scene.playhead_dragging &&
      !notes_scene.selecting_chord_from_playhead) {
    move_playhead_with_scroll(notes_scene, range_start_milliseconds, false);
  }
  if (!highlighted_bounds.isNull()) {
    notes_scene.view.ensureVisible(highlighted_bounds,
                                   static_cast<int>(PIANO_ROLL_SCENE_MARGIN),
                                   static_cast<int>(PIANO_ROLL_SCENE_MARGIN));
  }
}

void rebuild_notes_scene(NotesScene& notes_scene) {
  const auto& song = notes_scene.window_body.song;

  notes_scene.clear();
  notes_scene.note_bars.clear();

  const auto notes_mode_chord_number = get_parent_chord_number(
      notes_scene.window_body.switch_column.switch_table);
  notes_scene.note_events = get_shown_events(song, notes_mode_chord_number);
  notes_scene.chord_start_times = get_chord_start_times(song);

  // in notes mode the axis should only span the window during which this
  // chord's own notes play, not every silent millisecond since the song
  // began -- so start the axis, labeled 0, at the chord's own start time (0
  // outside notes mode, leaving the axis as the whole song's timeline)
  const auto& chord_start_times = notes_scene.chord_start_times;
  Q_ASSERT(notes_mode_chord_number <
           static_cast<int>(chord_start_times.size()));
  const auto milliseconds_at_origin =
      notes_mode_chord_number != -1
          ? chord_start_times.at(notes_mode_chord_number)
          : 0.0;
  notes_scene.milliseconds_at_origin = milliseconds_at_origin;

  auto max_time_milliseconds = 0.0;
  for (const auto& event : notes_scene.note_events) {
    max_time_milliseconds =
        std::max(max_time_milliseconds, event.start_time_milliseconds +
                                            event.duration_milliseconds -
                                            milliseconds_at_origin);
  }

  const auto origin_midi_number = set_pitch_axis(notes_scene);
  draw_time_axis(notes_scene, origin_midi_number, max_time_milliseconds);
  draw_note_bars(notes_scene, static_cast<int>(song.pitched_voices.size()),
                 origin_midi_number);

  // the axes' labels aren't items, so make room for them by hand: the time
  // axis' below the axis line, and the pitch axis' half a label above and
  // below its outermost ticks
  const auto label_height_semitones =
      pixels_to_semitones(QFontMetricsF(notes_scene.font()).height());
  const auto time_axis_labels_height_semitones =
      pixels_to_semitones(TICK_LENGTH_PIXELS + TICK_TO_TEXT_GAP_PIXELS) +
      label_height_semitones;
  auto content_rect = notes_scene.itemsBoundingRect().united(
      QRectF(milliseconds_at_origin,
             origin_midi_number - time_axis_labels_height_semitones, 0,
             time_axis_labels_height_semitones));
  const auto& pitch_axis_midi_number_labels =
      notes_scene.pitch_axis_midi_number_labels;
  if (!pitch_axis_midi_number_labels.empty()) {
    // ticks go from the lowest pitch up
    const auto lowest_midi_number =
        pitch_axis_midi_number_labels.front().first -
        (label_height_semitones / 2);
    const auto highest_midi_number =
        pitch_axis_midi_number_labels.back().first +
        (label_height_semitones / 2);
    content_rect = content_rect.united(
        QRectF(milliseconds_at_origin, lowest_midi_number, 0,
               highest_midi_number - lowest_midi_number));
  }
  // in pixels at the default zoom
  const auto x_margin_milliseconds = PIANO_ROLL_SCENE_MARGIN *
                                     MILLISECONDS_PER_SECOND /
                                     DEFAULT_PIXELS_PER_SECOND;
  const auto y_margin_semitones = pixels_to_semitones(PIANO_ROLL_SCENE_MARGIN);
  content_rect.adjust(0, -y_margin_semitones, x_margin_milliseconds,
                      y_margin_semitones);
  // no margin on the left, so the origin meets the pitch axis' ticks
  content_rect.setLeft(milliseconds_at_origin);
  notes_scene.setSceneRect(content_rect);
}

auto get_chords_time_bounds(const Song& song, const int first_chord_number,
                            const int number_of_chords)
    -> std::pair<double, double> {
  // walks the chords directly rather than building every note's
  // NoteEvent, since only the selected chords' note end times matter
  const auto& chords = song.chords;
  auto play_state = get_play_state_before_chord(song, first_chord_number);
  const auto baseline_milliseconds = play_state.current_time;
  auto end_milliseconds = baseline_milliseconds;
  walk_chords(
      play_state, chords, first_chord_number,
      std::min(first_chord_number + number_of_chords,
               static_cast<int>(chords.size())),
      [&](int /*chord_number*/, const Chord& chord) -> void {
        end_milliseconds = get_notes_end_milliseconds(
            play_state, chord.pitched_notes, 0,
            static_cast<int>(chord.pitched_notes.size()), end_milliseconds);
        end_milliseconds = get_notes_end_milliseconds(
            play_state, chord.unpitched_notes, 0,
            static_cast<int>(chord.unpitched_notes.size()), end_milliseconds);
      });
  return {baseline_milliseconds, end_milliseconds};
}

auto get_selection_time_bounds(const Song& song,
                               const TableSelection& selection)
    -> std::pair<double, double> {
  const auto row_type = selection.row_type;
  if (row_type == RowType::chord_type) {
    return get_chords_time_bounds(song, selection.first_row_number,
                                  selection.number_of_rows);
  }
  // voice rows have no timeline position
  Q_ASSERT(is_note_type(row_type));
  const auto chord_number = selection.chord_number;
  const auto play_state = get_play_state_at_chord(song, chord_number);
  const auto baseline_milliseconds = play_state.current_time;
  const auto& chord = song.chords.at(chord_number);
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;
  return {baseline_milliseconds,
          row_type == RowType::pitched_note_type
              ? get_notes_end_milliseconds(play_state, chord.pitched_notes,
                                           first_row_number, number_of_rows,
                                           baseline_milliseconds)
              : get_notes_end_milliseconds(play_state, chord.unpitched_notes,
                                           first_row_number, number_of_rows,
                                           baseline_milliseconds)};
}

void zoom_in_piano_roll(NotesScene& notes_scene) {
  set_pixels_per_second(
      notes_scene, notes_scene.pixels_per_second * PIANO_ROLL_TIME_ZOOM_STEP);
}

void zoom_out_piano_roll(NotesScene& notes_scene) {
  set_pixels_per_second(
      notes_scene, notes_scene.pixels_per_second / PIANO_ROLL_TIME_ZOOM_STEP);
}

void set_piano_roll_selection(NotesScene& notes_scene,
                              const TableSelection& selection) {
  notes_scene.selection = selection;
  apply_selection_highlight(notes_scene);
}

void start_piano_roll_playhead(NotesScene& notes_scene,
                               const double baseline_milliseconds,
                               const double end_milliseconds) {
  static const auto PIANO_ROLL_TIMER_INTERVAL_MILLISECONDS = 33;

  enable_scrolling(notes_scene, false);

  notes_scene.playback_start_milliseconds = baseline_milliseconds;
  notes_scene.playhead_end_milliseconds = end_milliseconds;
  notes_scene.playhead_elapsed_timer.restart();
  notes_scene.playhead_active = true;

  // decides which transition move_playhead_with_scroll() should run, based on
  // where the playhead is starting relative to the view's current
  // (not-yet-moved) center -- see PlayheadTransition
  auto& view = notes_scene.view;
  const auto initial_center_milliseconds =
      view.mapToScene(get_reference(view.viewport()).rect())
          .boundingRect()
          .center()
          .x();
  if (baseline_milliseconds <= initial_center_milliseconds) {
    notes_scene.playhead_transition = PlayheadTransition::left_of_center;
  } else {
    notes_scene.playhead_transition = PlayheadTransition::right_of_center;
    notes_scene.transition_start_center_milliseconds =
        initial_center_milliseconds;
  }

  move_playhead_with_scroll(notes_scene, baseline_milliseconds);
  notes_scene.playhead_timer.start(PIANO_ROLL_TIMER_INTERVAL_MILLISECONDS);
}

void stop_piano_roll_playhead(NotesScene& notes_scene) {
  end_playhead_animation(notes_scene);
  notes_scene.playhead_transition = PlayheadTransition::none;
  apply_selection_highlight(notes_scene);
}

void update_playhead_position(NotesScene& notes_scene) {
  if (!notes_scene.playhead_active) {
    return;
  }
  const auto current_milliseconds =
      notes_scene.playback_start_milliseconds +
      static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
  if (current_milliseconds >= notes_scene.playhead_end_milliseconds) {
    end_playhead_animation(notes_scene);
    move_playhead_with_scroll(notes_scene,
                              notes_scene.playhead_end_milliseconds);
    select_chord_row_at_time(notes_scene,
                             notes_scene.playhead_end_milliseconds);
    return;
  }
  move_playhead_with_scroll(notes_scene, current_milliseconds);
  select_chord_row_at_time(notes_scene, current_milliseconds);
}

auto NotesScene::eventFilter(QObject* watched_pointer, QEvent* event_pointer)
    -> bool {
  if (watched_pointer != view.viewport()) {
    return QGraphicsScene::eventFilter(watched_pointer, event_pointer);
  }
  auto& event = get_reference(event_pointer);
  switch (event.type()) {
    case QEvent::Wheel: {
      const auto& wheel_event =
          get_reference(dynamic_cast<QWheelEvent*>(&event));
      if (!wheel_event.modifiers().testFlag(Qt::ControlModifier)) {
        break;
      }
      const auto angle_delta_y = wheel_event.angleDelta().y();
      if (angle_delta_y > 0) {
        zoom_in_piano_roll(*this);
      } else if (angle_delta_y < 0) {
        zoom_out_piano_roll(*this);
      }
      return true;
    }
    case QEvent::MouseButtonDblClick: {
      const auto& mouse_event =
          get_reference(dynamic_cast<QMouseEvent*>(&event));
      const auto maybe_note_event_number =
          get_note_event_number_at_position(*this, mouse_event.pos());
      if (maybe_note_event_number.has_value()) {
        const auto& note_event = note_events.at(*maybe_note_event_number);
        emit note_double_clicked(note_event.chord_number,
                                 note_event.note_number, note_event.is_pitched);
      }
      break;
    }
    case QEvent::MouseButtonPress: {
      const auto& mouse_event =
          get_reference(dynamic_cast<QMouseEvent*>(&event));
      if (mouse_event.button() != Qt::LeftButton) {
        break;
      }
      // a manual click/drag takes over the cursor from playback's timer-
      // driven animation, the same way it takes over from a stale
      // selection-driven position in move_playhead_without_scroll()
      if (playhead_active) {
        stop_piano_roll_playhead(*this);
      }
      playhead_dragging = true;
      const auto maybe_note_event_number =
          get_note_event_number_at_position(*this, mouse_event.pos());
      move_playhead_without_scroll(*this, mouse_event.pos());
      drag_start_milliseconds = *playhead_milliseconds;
      if (!chord_start_times.empty()) {
        drag_start_chord_number =
            get_chord_number_at_position(*this, mouse_event.pos());
        select_chord_rows(*this, drag_start_chord_number,
                          drag_start_chord_number);
      }
      // while in note mode, clicking directly on a note bar also selects
      // that note's own row in the switch table -- mirroring the
      // above chord-mode range select, but keyed to the exact bar
      // clicked (via the same item hit-test note_double_clicked uses)
      // rather than nearest-chord-by-time, since a click that misses
      // every bar has no single note row to select. Only applies when the
      // table is showing notes of the clicked bar's own kind: in chord
      // mode every note is drawn, and in notes mode the chord's notes of
      // the other kind are drawn too, neither of which has a row to select
      if (maybe_note_event_number.has_value()) {
        auto& switch_table = window_body.switch_column.switch_table;
        const auto& note_event = note_events.at(*maybe_note_event_number);
        if (switch_table.delegate.current_row_type ==
            (note_event.is_pitched ? RowType::pitched_note_type
                                   : RowType::unpitched_note_type)) {
          select_note_row_for_bar(switch_table, note_event);
        }
      }
      return true;
    }
    case QEvent::MouseMove: {
      if (!playhead_dragging) {
        break;
      }
      const auto& mouse_event =
          get_reference(dynamic_cast<QMouseEvent*>(&event));
      move_playhead_without_scroll(*this, mouse_event.pos());
      // covers just the span dragged over so far, in either direction
      const auto current_milliseconds = *playhead_milliseconds;
      show_selection_rectangle(
          *this, std::min(drag_start_milliseconds, current_milliseconds),
          std::max(drag_start_milliseconds, current_milliseconds));
      if (!chord_start_times.empty()) {
        select_chord_rows(
            *this, drag_start_chord_number,
            get_chord_number_at_position(*this, mouse_event.pos()));
      }
      return true;
    }
    case QEvent::MouseButtonRelease:
      if (!playhead_dragging) {
        break;
      }
      playhead_dragging = false;
      drag_start_chord_number = -1;
      hide_selection_rectangle(*this);
      return true;
    default:
      break;
  }
  return QGraphicsScene::eventFilter(watched_pointer, event_pointer);
}

NotesScene::NotesScene(const WindowBody& window_body_input,
                       QWidget& parent_widget)
    : SceneWithView(parent_widget),
      window_body(window_body_input),
      playhead_timer(*(new QTimer(&parent_widget))),
      pitch_axis(*(new PitchAxis(*this, parent_widget))) {
  // zoom centered on mouse
  view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
  view.setFrameShape(QFrame::NoFrame);
  // a narrow song starts right at the pitch axis, instead of centered
  view.setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  view.setTransform(get_notes_view_transform(*this));
  // the view is sized to the scene's full height (see fit_views_to_scenes),
  // so it never scrolls vertically
  view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

  QObject::connect(&playhead_timer, &QTimer::timeout, this,
                   [this]() -> auto { update_playhead_position(*this); });

  // the view has no interactivity of its own (no item selection, no
  // custom QGraphicsView subclass), so double-clicks and ctrl+wheel zoom
  // are picked up via an event filter on the viewport rather than
  // overriding QGraphicsView
  get_reference(view.viewport()).installEventFilter(this);
}

void NotesScene::drawBackground(QPainter* const painter_pointer,
                                const QRectF& rectangle) {
  static const auto SELECTION_OUTLINE_WIDTH = 1.0;
  static const auto SELECTION_RECTANGLE_OPACITY = 60;

  QGraphicsScene::drawBackground(painter_pointer, rectangle);
  if (!selection_bounds_milliseconds.has_value()) {
    return;
  }
  auto& painter = get_reference(painter_pointer);
  const auto selection_rectangle_color = palette().color(QPalette::Highlight);
  auto selection_rectangle_pen =
      QPen(selection_rectangle_color, SELECTION_OUTLINE_WIDTH);
  // dont change width after zoom
  selection_rectangle_pen.setCosmetic(true);
  // same as the outline
  auto selection_rectangle_fill_color = selection_rectangle_color;
  selection_rectangle_fill_color.setAlpha(SELECTION_RECTANGLE_OPACITY);
  const auto [start_milliseconds, end_milliseconds] =
      *selection_bounds_milliseconds;
  const auto& scene_rectangle = sceneRect();
  painter.setPen(selection_rectangle_pen);
  painter.setBrush(selection_rectangle_fill_color);
  painter.drawRect(QRectF(QPointF(start_milliseconds, scene_rectangle.top()),
                          QPointF(end_milliseconds, scene_rectangle.bottom())));
}

void NotesScene::drawForeground(QPainter* const painter_pointer,
                                const QRectF& /*rectangle*/) {
  auto& painter = get_reference(painter_pointer);
  if (playhead_milliseconds.has_value()) {
    auto playhead_pen = QPen(Qt::red);
    // dont change width after zoom
    playhead_pen.setCosmetic(true);
    painter.setPen(playhead_pen);
    const auto& scene_rectangle = sceneRect();
    painter.drawLine(QLineF(*playhead_milliseconds, scene_rectangle.top(),
                            *playhead_milliseconds, scene_rectangle.bottom()));
  }

  // undo changes to transform, font, and pen below
  const QPainterStateGuard painter_state_guard(&painter);
  const auto scene_transform = painter.worldTransform();
  // essentially puts into device pixel mode
  painter.resetTransform();
  // make sure that the painter's font matches the scene's font
  painter.setFont(font());
  painter.setPen(palette().color(QPalette::WindowText));
  paint_time_axis_ticks(*this, painter, scene_transform);
}

auto pixels_to_semitones(const double pixels) -> double {
  return pixels / PIXELS_PER_SEMITONE;
}

auto get_notes_view_transform(const NotesScene& notes_scene) -> QTransform {
  return QTransform::fromScale(get_pixels_per_millisecond(notes_scene),
                               -PIXELS_PER_SEMITONE);
}

void fit_pitch_axis(NotesScene& notes_scene) {
  auto& pitch_axis = notes_scene.pitch_axis;
  pitch_axis.setFixedWidth(
      static_cast<int>(std::ceil(notes_scene.pitch_axis_width_pixels)));
  pitch_axis.update();
}

auto get_pixels_per_millisecond(const NotesScene& notes_scene) -> double {
  return notes_scene.pixels_per_second / MILLISECONDS_PER_SECOND;
}

auto get_note_bar_width_milliseconds(const NotesScene& notes_scene,
                                     const double duration_milliseconds)
    -> double {
  static const auto MIN_NOTE_BAR_WIDTH_PIXELS = 1.0;
  return std::max(
      MIN_NOTE_BAR_WIDTH_PIXELS / get_pixels_per_millisecond(notes_scene),
      duration_milliseconds);
}

void set_pixels_per_second(NotesScene& notes_scene,
                           const double new_pixels_per_second) {
  notes_scene.pixels_per_second = std::clamp(
      new_pixels_per_second, MIN_PIXELS_PER_SECOND, MAX_PIXELS_PER_SECOND);
  notes_scene.view.setTransform(get_notes_view_transform(notes_scene));
  // keep the minimum bar width in pixels
  const auto& note_events = notes_scene.note_events;
  const auto& note_bars = notes_scene.note_bars;
  Q_ASSERT(note_bars.size() == note_events.size());
  for (auto event_index = 0; event_index < note_bars.size(); ++event_index) {
    auto& note_bar = get_reference(note_bars.at(event_index));
    auto bar_rectangle = note_bar.rect();
    bar_rectangle.setWidth(get_note_bar_width_milliseconds(
        notes_scene, note_events.at(event_index).duration_milliseconds));
    note_bar.setRect(bar_rectangle);
  }
}

void draw_time_axis(NotesScene& notes_scene, const double origin_midi_number,
                    const double max_time_milliseconds) {
  notes_scene.time_axis_max_time_milliseconds = max_time_milliseconds;
  notes_scene.origin_midi_number = origin_midi_number;
  auto axis_pen = QPen(notes_scene.palette().color(QPalette::WindowText));
  // dont change width after zoom
  axis_pen.setCosmetic(true);
  const auto milliseconds_at_origin = notes_scene.milliseconds_at_origin;
  notes_scene.addLine(milliseconds_at_origin, origin_midi_number,
                      milliseconds_at_origin + max_time_milliseconds,
                      origin_midi_number, axis_pen);
}

void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_position) {
  notes_scene.playhead_milliseconds =
      std::max(notes_scene.milliseconds_at_origin,
               notes_scene.view.mapToScene(viewport_position).x());
  notes_scene.update();
}

void hide_playhead(NotesScene& notes_scene) {
  notes_scene.playhead_milliseconds.reset();
  notes_scene.update();
}

void show_selection_rectangle(NotesScene& notes_scene,
                              const double start_milliseconds,
                              const double end_milliseconds) {
  Q_ASSERT(start_milliseconds <= end_milliseconds);
  notes_scene.selection_bounds_milliseconds = {start_milliseconds,
                                               end_milliseconds};
  notes_scene.update();
}

void hide_selection_rectangle(NotesScene& notes_scene) {
  notes_scene.selection_bounds_milliseconds.reset();
  notes_scene.update();
}

void move_playhead_with_scroll(NotesScene& notes_scene,
                               const double time_milliseconds,
                               const bool follow_view) {
  // how long the view takes to catch up to the playhead
  // if playback is shorter than this, the view won't fully catch up
  static const auto PLAYHEAD_CATCHUP_MILLISECONDS = 400.0;

  notes_scene.playhead_milliseconds = time_milliseconds;
  notes_scene.update();
  if (!follow_view) {
    return;
  }

  auto& view = notes_scene.view;
  const auto visible_center =
      view.mapToScene(get_reference(view.viewport()).rect())
          .boundingRect()
          .center();
  const auto center_midi_number = visible_center.y();

  auto& playhead_transition = notes_scene.playhead_transition;

  if (playhead_transition == PlayheadTransition::left_of_center) {
    // hold scroll, wait for playhead to move
    if (time_milliseconds < visible_center.x()) {
      return;
    }
    playhead_transition = PlayheadTransition::none;
  } else if (playhead_transition == PlayheadTransition::right_of_center) {
    // scroll faster than the playhead is moving
    const auto elapsed_milliseconds =
        static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
    if (elapsed_milliseconds < PLAYHEAD_CATCHUP_MILLISECONDS) {
      // scroll based on transition progress
      const auto transition_start_center_milliseconds =
          notes_scene.transition_start_center_milliseconds;
      const auto center_milliseconds =
          transition_start_center_milliseconds +
          (elapsed_milliseconds / PLAYHEAD_CATCHUP_MILLISECONDS *
           (notes_scene.playback_start_milliseconds +
            PLAYHEAD_CATCHUP_MILLISECONDS -
            transition_start_center_milliseconds));
      view.centerOn(center_milliseconds, center_midi_number);
      return;
    }
    playhead_transition = PlayheadTransition::none;
  }

  view.centerOn(time_milliseconds, center_midi_number);
}
