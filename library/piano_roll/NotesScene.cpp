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
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

template <NoteInterface SubNote>
[[nodiscard]] auto get_notes_end_milliseconds(const PlayState& play_state,
                                              const QList<SubNote>& notes,
                                              const int first_note_number,
                                              const int number_of_notes,
                                              double end_milliseconds)
    -> double {
  const auto end_note_number = first_note_number + number_of_notes;
  Q_ASSERT(end_note_number <= static_cast<int>(notes.size()));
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

auto get_row_number_at_time(const QList<double>& row_start_times,
                            const double time_milliseconds) -> int {
  // callers skip empty timelines, and the first row starts at 0
  Q_ASSERT(!row_start_times.empty());
  Q_ASSERT(time_milliseconds >= row_start_times.front());
  // upper_bound returns end() (size) for times past the last row. Of rows
  // that start at the same time, e.g. modulations and the chord after them,
  // this picks the last
  return static_cast<int>(std::ranges::distance(
             row_start_times.begin(),
             std::ranges::upper_bound(row_start_times, time_milliseconds))) -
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
    const auto note_event_number_data =
        get_reference(item_pointer).data(NOTE_EVENT_NUMBER_KEY);
    if (note_event_number_data.isValid()) {
      return note_event_number_data.toInt();
    }
  }
  return std::nullopt;
}

auto get_row_number_at_position(const NotesScene& notes_scene,
                                const QPoint& viewport_position) -> int {
  // if you click a note, the chord containing the note, even if a new row
  // already started
  const auto maybe_note_event_number =
      get_note_event_number_at_position(notes_scene, viewport_position);
  if (maybe_note_event_number.has_value()) {
    return notes_scene.note_events.at(*maybe_note_event_number).chord_number;
  }
  const auto scene_position = notes_scene.view.mapToScene(viewport_position);
  // if position is to the left of the origin, the row containing the origin
  return get_row_number_at_time(
      notes_scene.row_start_times,
      std::max(notes_scene.milliseconds_at_origin, scene_position.x()));
}

auto is_showing_timeline(const NotesScene& notes_scene) -> bool {
  return notes_scene.window_body.table_with_heading.switch_table.delegate
             .current_row_type == RowType::timeline_type;
}

// the number of the open section's chords the timeline table shows
[[nodiscard]] auto get_number_of_open_chords(const NotesScene& notes_scene)
    -> int {
  return static_cast<int>(notes_scene.window_body.song.timeline.size());
}

// whether a shown song chord is one of the open section's, where it opened
[[nodiscard]] auto is_open_chord(const NotesScene& notes_scene,
                                 const int shown_chord_number) -> bool {
  const auto open_chord_number = notes_scene.shown_song.open_chord_number;
  return shown_chord_number >= open_chord_number &&
         shown_chord_number <
             open_chord_number + get_number_of_open_chords(notes_scene);
}

// selects the open section's chords from from_row_number to to_row_number,
// both numbered in the shown song, and both open section chords
void select_timeline_rows(NotesScene& notes_scene,
                          const int shown_from_row_number,
                          const int shown_to_row_number) {
  Q_ASSERT(is_showing_timeline(notes_scene));
  Q_ASSERT(is_open_chord(notes_scene, shown_from_row_number));
  Q_ASSERT(is_open_chord(notes_scene, shown_to_row_number));
  auto& switch_table = notes_scene.window_body.table_with_heading.switch_table;
  const auto open_chord_number = notes_scene.shown_song.open_chord_number;
  const auto from_row_number = shown_from_row_number - open_chord_number;
  const auto to_row_number = shown_to_row_number - open_chord_number;
  const auto first_row_number = std::min(from_row_number, to_row_number);
  const auto last_row_number = std::max(from_row_number, to_row_number);

  // for performance, skip if the right rows are already selected
  if (!get_selection_model(switch_table).selection().empty()) {
    const auto& range = get_selected_range(switch_table);
    if (range.top() == first_row_number && range.bottom() == last_row_number) {
      return;
    }
  }

  auto& timeline_model = switch_table.timeline_model;
  notes_scene.selecting_rows_from_piano_roll = true;
  select_rows_and_scroll_to(switch_table,
                            timeline_model.index(first_row_number, 0),
                            timeline_model.index(last_row_number, 0),
                            timeline_model.index(to_row_number, 0));
  notes_scene.selecting_rows_from_piano_roll = false;
}

// do not call within move_playhead_maybe_scroll
// because move_playhead_maybe_scroll can be called after a table selection
// doing so would override user selection
void select_timeline_row_at_time(NotesScene& notes_scene,
                                 const double time_milliseconds) {
  Q_ASSERT(is_showing_timeline(notes_scene));
  const auto row_number =
      get_row_number_at_time(notes_scene.row_start_times, time_milliseconds);
  // e.g. playing on into the rest of the arrangement
  if (is_open_chord(notes_scene, row_number)) {
    select_timeline_rows(notes_scene, row_number, row_number);
  }
}

// the first shown song chord the selection covers, and how many, or nullopt
// if the piano roll doesn't show it
[[nodiscard]] auto get_shown_chords(const NotesScene& notes_scene,
                                    const TableSelection& selection)
    -> std::optional<std::pair<int, int>> {
  // nothing selected
  if (selection.number_of_rows == 0) {
    return std::nullopt;
  }
  const auto& shown_song = notes_scene.shown_song;
  switch (selection.row_type) {
    case RowType::timeline_type:
      return std::pair(
          shown_song.open_chord_number + selection.first_row_number,
          selection.number_of_rows);
    case RowType::pitched_note_type:
    case RowType::unpitched_note_type:
      return std::pair(shown_song.open_chord_number + selection.chord_number,
                       1);
    case RowType::arrangement_type: {
      const auto& row_chord_numbers = shown_song.row_chord_numbers;
      // the piano roll only shows the open section
      if (row_chord_numbers.empty()) {
        return std::nullopt;
      }
      const auto first_chord_number =
          row_chord_numbers.at(selection.first_row_number);
      return std::pair(first_chord_number,
                       row_chord_numbers.at(selection.first_row_number +
                                            selection.number_of_rows) -
                           first_chord_number);
    }
    case RowType::pitched_voice_type:
    case RowType::unpitched_voice_type:
    case RowType::section_type:
      return std::nullopt;
  }
  Q_UNREACHABLE();
}

// scrolling disabled during move_playhead_maybe_scroll to prevent conflict
void enable_scrolling(NotesScene& notes_scene, const bool enabled) {
  get_reference(notes_scene.view.horizontalScrollBar()).setEnabled(enabled);
}

[[nodiscard]] auto get_label_height_semitones(const NotesScene& notes_scene)
    -> double {
  return pixels_to_semitones(QFontMetricsF(notes_scene.font()).height());
}

// the time axis' ticks and labels, below the axis line
[[nodiscard]] auto get_time_axis_height_semitones(const NotesScene& notes_scene)
    -> double {
  return pixels_to_semitones(TICK_LENGTH_PIXELS + TICK_TO_TEXT_GAP_PIXELS) +
         get_label_height_semitones(notes_scene);
}

void end_playhead_animation(NotesScene& notes_scene) {
  notes_scene.playhead_timer.stop();
  notes_scene.playhead_active = false;
  enable_scrolling(notes_scene, true);
}

[[nodiscard]] auto in_selected_rows(const TableSelection& selection,
                                    const int row_number) -> bool {
  const auto first_row_number = selection.first_row_number;
  return row_number >= first_row_number &&
         row_number < first_row_number + selection.number_of_rows;
}

}  // namespace

void highlight_selected_notes(NotesScene& notes_scene) {
  static const auto PIANO_ROLL_HIGHLIGHT_PEN_WIDTH = 2.0;

  const auto& selection = notes_scene.selection;
  const auto& note_events = notes_scene.note_events;

  const auto row_type = selection.row_type;
  const auto is_note_selection = is_note_type(row_type);
  const auto maybe_shown_chords = get_shown_chords(notes_scene, selection);
  const auto is_chord_selection =
      !is_note_selection && maybe_shown_chords.has_value();

  // highlight notes in notes_scene.selection
  // calculate bounding box as highlighted_bounds
  QRectF highlighted_bounds;
  auto& note_bars = notes_scene.note_bars;
  Q_ASSERT(note_bars.size() == note_events.size());
  for (auto event_index = 0; event_index < note_bars.size(); ++event_index) {
    auto& note_bar = get_reference(note_bars.at(event_index));
    const auto& event = note_events.at(event_index);
    const auto is_selected =
        is_chord_selection
            ? in_selected_rows({.first_row_number = maybe_shown_chords->first,
                                .number_of_rows = maybe_shown_chords->second},
                               event.chord_number)
            // nothing is selected, e.g. right after opening a notes table
            : is_note_selection && maybe_shown_chords.has_value() &&
                  event.chord_number == maybe_shown_chords->first &&
                  event.is_pitched ==
                      (row_type == RowType::pitched_note_type) &&
                  in_selected_rows(selection, event.note_number);
    if (is_selected) {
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
  notes_scene.highlighted_bounds = highlighted_bounds;
}

void move_playhead_to_selection(NotesScene& notes_scene) {
  // playback handles the playhead and scrolling
  if (notes_scene.playhead_active) {
    return;
  }

  const auto& selection = notes_scene.selection;

  // e.g. voices, or zero rows
  if (!get_shown_chords(notes_scene, selection).has_value() ||
      selection.number_of_rows == 0) {
    hide_playhead(notes_scene);
    return;
  }

  move_playhead_maybe_scroll(
      notes_scene,
      get_selection_time_bounds(notes_scene.window_body.song, selection).first,
      false);
  const auto& highlighted_bounds = notes_scene.highlighted_bounds;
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

  notes_scene.shown_song = get_shown_song(song);
  const auto& shown_song = notes_scene.shown_song;
  const auto parent_chord_number = get_parent_chord_number(
      notes_scene.window_body.table_with_heading.switch_table);
  const auto notes_mode_chord_number =
      parent_chord_number == -1
          ? -1
          : shown_song.open_chord_number + parent_chord_number;
  // in notes mode the switch table only shows one chord's notes at a time, so
  // the piano roll mirrors that rather than keep drawing every other chord's
  // notes alongside them
  notes_scene.note_events = get_note_events(shown_song.song);
  if (notes_mode_chord_number != -1) {
    notes_scene.note_events.removeIf(
        [notes_mode_chord_number](const NoteEvent& event) -> bool {
          return event.chord_number != notes_mode_chord_number;
        });
  }
  notes_scene.row_start_times = get_row_start_times(shown_song.song);

  // in notes mode the axis should only span the window during which this
  // chord's own notes play, not every silent millisecond since the song
  // began -- so start the axis, labeled 0, at the chord's own start time (0
  // outside notes mode, leaving the axis as the whole song's timeline)
  const auto& row_start_times = notes_scene.row_start_times;
  Q_ASSERT(notes_mode_chord_number < static_cast<int>(row_start_times.size()));
  const auto milliseconds_at_origin =
      notes_mode_chord_number != -1
          ? row_start_times.at(notes_mode_chord_number)
          : 0.0;
  notes_scene.milliseconds_at_origin = milliseconds_at_origin;

  auto max_time_milliseconds = 0.0;
  for (const auto& event : notes_scene.note_events) {
    max_time_milliseconds =
        std::max(max_time_milliseconds, event.start_time_milliseconds +
                                            event.duration_milliseconds -
                                            milliseconds_at_origin);
  }

  set_pitch_axis(notes_scene.pitch_axis, notes_scene.note_events);
  draw_time_axis(notes_scene, max_time_milliseconds);

  static const auto NOTE_BAR_HEIGHT_SEMITONES = 0.7;
  // between the time axis' labels and the first unpitched lane
  static const auto TIME_LABEL_TO_UNPITCHED_LANES_GAP_SEMITONES = 0.7;
  static const auto UNPITCHED_LANE_HEIGHT_SEMITONES = 1.0;
  static const auto OTHER_SECTION_ALPHA = 70;

  const auto number_of_pitched_voices =
      static_cast<int>(song.pitched_voices.size());
  const auto origin_midi_number = notes_scene.pitch_axis.origin_midi_number;
  const auto time_axis_height_semitones =
      get_time_axis_height_semitones(notes_scene);

  const auto& note_events = notes_scene.note_events;
  QList<double> lane_end_times;
  const auto unpitched_lanes_top_midi_number =
      origin_midi_number - time_axis_height_semitones -
      TIME_LABEL_TO_UNPITCHED_LANES_GAP_SEMITONES;

  auto& note_bars = notes_scene.note_bars;
  for (auto event_index = 0; event_index < note_events.size(); ++event_index) {
    const auto& event = note_events.at(event_index);
    const auto width = get_note_bar_width_milliseconds(
        notes_scene, event.duration_milliseconds);

    const auto is_pitched = event.is_pitched;
    // pitched bars center on their exact pitch line
    auto bar_center_midi_number = 0.0;
    if (is_pitched) {
      bar_center_midi_number = frequency_to_midi_number(event.frequency);
    } else {
      // unpitched notes go into the first available lane, regardless of voice
      // colors distinguish voices instead
      const auto free_lane_number = static_cast<int>(
          std::ranges::find_if(lane_end_times,
                               [&event](const double end_time) -> bool {
                                 return end_time <=
                                        event.start_time_milliseconds;
                               }) -
          lane_end_times.begin());
      const auto end_time =
          event.start_time_milliseconds + event.duration_milliseconds;
      if (free_lane_number == lane_end_times.size()) {
        lane_end_times.push_back(end_time);
      } else {
        lane_end_times[free_lane_number] = end_time;
      }
      // unpitched bars center within their lane
      bar_center_midi_number =
          unpitched_lanes_top_midi_number -
          (free_lane_number * UNPITCHED_LANE_HEIGHT_SEMITONES) -
          (UNPITCHED_LANE_HEIGHT_SEMITONES / 2);
    }

    const auto global_voice_index =
        is_pitched ? event.voice_number
                   : number_of_pitched_voices + event.voice_number;
    auto color = get_voice_color(global_voice_index);
    // fade the notes the table can't show: the rest of the arrangement,
    // including other times the open section plays
    if (!is_open_chord(notes_scene, event.chord_number)) {
      color.setAlpha(OTHER_SECTION_ALPHA);
    }
    auto& note_bar = get_reference(notes_scene.addRect(
        event.start_time_milliseconds,
        bar_center_midi_number - (NOTE_BAR_HEIGHT_SEMITONES / 2), width,
        NOTE_BAR_HEIGHT_SEMITONES, QPen(Qt::NoPen), QBrush(color)));
    // lets a click event trace back to the NoteEvent
    note_bar.setData(NOTE_EVENT_NUMBER_KEY, event_index);
    note_bars.push_back(&note_bar);
  }

  // the axes' labels aren't items, so make room for them by hand: the time
  // axis' below the axis line, and the pitch axis' half a label above and
  // below its outermost ticks
  const auto label_height_semitones = get_label_height_semitones(notes_scene);
  auto content_rect = notes_scene.itemsBoundingRect().united(QRectF(
      milliseconds_at_origin, origin_midi_number - time_axis_height_semitones,
      0, time_axis_height_semitones));
  const auto& pitch_axis_midi_number_labels =
      notes_scene.pitch_axis.midi_number_labels;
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

auto get_timeline_time_bounds(const Song& song, const int first_row_number,
                              const int number_of_rows)
    -> std::pair<double, double> {
  // walks the timeline directly rather than building every note's
  // NoteEvent, since only the selected chords' note end times matter
  const auto& timeline = song.timeline;
  auto play_state = get_play_state_before_row(song, first_row_number);
  const auto start_milliseconds = play_state.current_time;
  auto end_milliseconds = start_milliseconds;
  walk_timeline(
      play_state, timeline, first_row_number,
      std::min(first_row_number + number_of_rows,
               static_cast<int>(timeline.size())),
      [&](int /*row_number*/, const Chord& chord) -> void {
        end_milliseconds = get_notes_end_milliseconds(
            play_state, chord.pitched_notes, 0,
            static_cast<int>(chord.pitched_notes.size()), end_milliseconds);
        end_milliseconds = get_notes_end_milliseconds(
            play_state, chord.unpitched_notes, 0,
            static_cast<int>(chord.unpitched_notes.size()), end_milliseconds);
      });
  return {start_milliseconds, end_milliseconds};
}

auto get_selection_time_bounds(const Song& song,
                               const TableSelection& selection)
    -> std::pair<double, double> {
  const auto row_type = selection.row_type;
  if (row_type == RowType::timeline_type) {
    return get_timeline_time_bounds(song, selection.first_row_number,
                                    selection.number_of_rows);
  }
  if (row_type == RowType::arrangement_type) {
    const auto shown_song = get_shown_arrangement(song);
    const auto& row_chord_numbers = shown_song.row_chord_numbers;
    const auto first_chord_number =
        row_chord_numbers.at(selection.first_row_number);
    return get_timeline_time_bounds(
        shown_song.song, first_chord_number,
        row_chord_numbers.at(selection.first_row_number +
                             selection.number_of_rows) -
            first_chord_number);
  }
  // voice rows have no timeline position
  Q_ASSERT(is_note_type(row_type));
  const auto chord_number = selection.chord_number;
  const auto play_state = get_play_state_at_row(song, chord_number);
  const auto start_milliseconds = play_state.current_time;
  const auto& chord = song.timeline.at(chord_number);
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;
  return {start_milliseconds,
          row_type == RowType::pitched_note_type
              ? get_notes_end_milliseconds(play_state, chord.pitched_notes,
                                           first_row_number, number_of_rows,
                                           start_milliseconds)
              : get_notes_end_milliseconds(play_state, chord.unpitched_notes,
                                           first_row_number, number_of_rows,
                                           start_milliseconds)};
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
  highlight_selected_notes(notes_scene);
  // the playhead is already in the right place if the piano roll itself
  // selected these rows
  if (!notes_scene.selecting_rows_from_piano_roll) {
    move_playhead_to_selection(notes_scene);
  }
}

void start_piano_roll_playhead(NotesScene& notes_scene,
                               const double start_milliseconds,
                               const double end_milliseconds) {
  static const auto PIANO_ROLL_TIMER_INTERVAL_MILLISECONDS = 33;

  enable_scrolling(notes_scene, false);

  notes_scene.playback_start_milliseconds = start_milliseconds;
  notes_scene.playhead_end_milliseconds = end_milliseconds;
  notes_scene.playhead_elapsed_timer.restart();
  notes_scene.playhead_active = true;

  // decides which transition move_playhead_maybe_scroll() should run, based on
  // where the playhead is starting relative to the view's current
  // (not-yet-moved) center -- see PlayheadTransition
  auto& view = notes_scene.view;
  const auto initial_center_milliseconds =
      view.mapToScene(get_reference(view.viewport()).rect())
          .boundingRect()
          .center()
          .x();
  if (start_milliseconds <= initial_center_milliseconds) {
    notes_scene.playhead_transition = PlayheadTransition::left_of_center;
  } else {
    notes_scene.playhead_transition = PlayheadTransition::right_of_center;
    notes_scene.transition_start_center_milliseconds =
        initial_center_milliseconds;
  }

  move_playhead_maybe_scroll(notes_scene, start_milliseconds);
  notes_scene.playhead_timer.start(PIANO_ROLL_TIMER_INTERVAL_MILLISECONDS);
}

void start_piano_roll_playhead_for_selection(NotesScene& notes_scene,
                                             const TableSelection& selection,
                                             const bool to_end) {
  const auto maybe_shown_chords = get_shown_chords(notes_scene, selection);
  if (!maybe_shown_chords.has_value()) {
    stop_piano_roll_playhead(notes_scene);
    return;
  }
  const auto& song = notes_scene.window_body.song;
  auto [start_milliseconds, end_milliseconds] =
      get_selection_time_bounds(song, selection);
  if (to_end) {
    const auto& shown_song = notes_scene.shown_song.song;
    const auto first_chord_number = maybe_shown_chords->first;
    end_milliseconds =
        get_timeline_time_bounds(
            shown_song, first_chord_number,
            static_cast<int>(shown_song.timeline.size()) - first_chord_number)
            .second;
  }
  start_piano_roll_playhead(notes_scene, start_milliseconds, end_milliseconds);
}

void stop_piano_roll_playhead(NotesScene& notes_scene) {
  end_playhead_animation(notes_scene);
  notes_scene.playhead_transition = PlayheadTransition::none;
  move_playhead_to_selection(notes_scene);
}

void update_playhead_position(NotesScene& notes_scene) {
  if (!notes_scene.playhead_active) {
    return;
  }
  const auto current_milliseconds =
      notes_scene.playback_start_milliseconds +
      static_cast<double>(notes_scene.playhead_elapsed_timer.elapsed());
  const auto select_timeline_row =
      !notes_scene.row_start_times.empty() && is_showing_timeline(notes_scene);
  if (current_milliseconds >= notes_scene.playhead_end_milliseconds) {
    end_playhead_animation(notes_scene);
    move_playhead_maybe_scroll(notes_scene,
                               notes_scene.playhead_end_milliseconds);
    if (select_timeline_row) {
      select_timeline_row_at_time(notes_scene,
                                  notes_scene.playhead_end_milliseconds);
    }
    return;
  }
  move_playhead_maybe_scroll(notes_scene, current_milliseconds);
  if (select_timeline_row) {
    select_timeline_row_at_time(notes_scene, current_milliseconds);
  }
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
        const auto shown_chord_number = note_event.chord_number;
        const auto& row_chord_numbers = shown_song.row_chord_numbers;
        if (row_chord_numbers.empty()) {
          emit note_double_clicked(-1, shown_chord_number,
                                   note_event.note_number,
                                   note_event.is_pitched);
        } else {
          // the last row starting at or before the chord, since the rows of
          // empty sections start where the next row does
          const auto arrangement_row_number =
              static_cast<int>(std::ranges::upper_bound(row_chord_numbers,
                                                        shown_chord_number) -
                               row_chord_numbers.begin()) -
              1;
          emit note_double_clicked(
              arrangement_row_number,
              shown_chord_number - row_chord_numbers.at(arrangement_row_number),
              note_event.note_number, note_event.is_pitched);
        }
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
        end_playhead_animation(*this);
        playhead_transition = PlayheadTransition::none;
      }
      playhead_dragging = true;
      const auto maybe_note_event_number =
          get_note_event_number_at_position(*this, mouse_event.pos());
      move_playhead_without_scroll(*this, mouse_event.pos());
      drag_start_milliseconds = *playhead_milliseconds;
      if (!row_start_times.empty()) {
        const auto row_number =
            get_row_number_at_position(*this, mouse_event.pos());
        // only the open section's chords have rows to select
        if (is_open_chord(*this, row_number)) {
          drag_start_row_number = row_number;
          if (is_showing_timeline(*this)) {
            select_timeline_rows(*this, row_number, row_number);
          }
        }
      }
      // while in note mode, clicking directly on a note bar also selects
      // that note's own row in the switch table -- mirroring the
      // above timeline-mode range select, but keyed to the exact bar
      // clicked (via the same item hit-test note_double_clicked uses)
      // rather than nearest-row-by-time, since a click that misses
      // every bar has no single note row to select. Only applies when the
      // table is showing notes of the clicked bar's own kind: in timeline
      // mode every note is drawn, and in notes mode the chord's notes of
      // the other kind are drawn too, neither of which has a row to select
      if (maybe_note_event_number.has_value()) {
        auto& switch_table = window_body.table_with_heading.switch_table;
        const auto& note_event = note_events.at(*maybe_note_event_number);
        const auto is_pitched = note_event.is_pitched;
        if (switch_table.delegate.current_row_type ==
            (is_pitched ? RowType::pitched_note_type
                        : RowType::unpitched_note_type)) {
          Q_ASSERT(
              shown_song.open_chord_number +
                  (is_pitched
                       ? switch_table.pitched_notes_model.parent_chord_number
                       : switch_table.unpitched_notes_model
                             .parent_chord_number) ==
              note_event.chord_number);
          const auto note_number = note_event.note_number;
          // for performance, skip if right row is already selected
          auto already_selected = false;
          if (!get_selection_model(switch_table).selection().empty()) {
            const auto& range = get_selected_range(switch_table);
            already_selected =
                range.top() == note_number && range.bottom() == note_number;
          }
          if (!already_selected) {
            selecting_rows_from_piano_roll = true;
            select_row_and_scroll_to(
                switch_table,
                is_pitched
                    ? switch_table.pitched_notes_model.index(note_number, 0)
                    : switch_table.unpitched_notes_model.index(note_number, 0));
            selecting_rows_from_piano_roll = false;
          }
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
      if (drag_start_row_number >= 0 && is_showing_timeline(*this)) {
        // stop at the ends of the open section
        const auto open_chord_number = shown_song.open_chord_number;
        select_timeline_rows(
            *this, drag_start_row_number,
            std::clamp(
                get_row_number_at_position(*this, mouse_event.pos()),
                open_chord_number,
                open_chord_number + get_number_of_open_chords(*this) - 1));
      }
      return true;
    }
    case QEvent::MouseButtonRelease:
      if (!playhead_dragging) {
        break;
      }
      playhead_dragging = false;
      drag_start_row_number = -1;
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

  static const auto TARGET_PIXELS_PER_TICK = 80.0;
  static const auto TWO = 2.0;
  static const auto FIVE = 5.0;
  static const auto TEN = 10.0;

  const auto target_milliseconds_per_tick =
      TARGET_PIXELS_PER_TICK * MILLISECONDS_PER_SECOND / pixels_per_second;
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

  const auto origin_midi_number = pitch_axis.origin_midi_number;
  const auto tick_bottom_midi_number =
      origin_midi_number - pixels_to_semitones(TICK_LENGTH_PIXELS);
  for (auto step_number = 0;
       step_number * milliseconds_per_tick <= time_axis_max_time_milliseconds;
       ++step_number) {
    // relative to the start of the axis
    const auto time_milliseconds = step_number * milliseconds_per_tick;
    const auto tick_milliseconds = milliseconds_at_origin + time_milliseconds;
    // map lines instead of drawing in scene units so the pen isn't scaled
    painter.drawLine(scene_transform.map(
        QLineF(tick_milliseconds, origin_midi_number, tick_milliseconds,
               tick_bottom_midi_number)));
    const auto tick_bottom_pixels = scene_transform.map(
        QPointF(tick_milliseconds, tick_bottom_midi_number));
    const auto label = tr("%1 s").arg(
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

auto pixels_to_semitones(const double pixels) -> double {
  return pixels / PIXELS_PER_SEMITONE;
}

auto get_notes_view_transform(const NotesScene& notes_scene) -> QTransform {
  return QTransform::fromScale(get_pixels_per_millisecond(notes_scene),
                               -PIXELS_PER_SEMITONE);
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

void draw_time_axis(NotesScene& notes_scene,
                    const double max_time_milliseconds) {
  notes_scene.time_axis_max_time_milliseconds = max_time_milliseconds;
  const auto origin_midi_number = notes_scene.pitch_axis.origin_midi_number;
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

void move_playhead_maybe_scroll(NotesScene& notes_scene,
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
