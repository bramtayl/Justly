#include "piano_roll/PianoRollWidget.hpp"

#include <QtCore/QEasingCurve>
#include <QtCore/QTimer>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QGraphicsLineItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QScrollBar>

#include "piano_roll/PianoRollColumnScene.hpp"
#include "piano_roll/PianoRollNotesScene.hpp"
#include "widgets/SwitchColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/WindowBody.hpp"

namespace {
const auto PIANO_ROLL_SCENE_MARGIN = 10.0;
const auto PIANO_ROLL_MIN_HEIGHT = 300;
const auto PIANO_ROLL_PIXELS_PER_SEMITONE = 6;
const auto PIANO_ROLL_LANE_HEIGHT = 20;

auto get_voice_color(const int global_voice_index) -> QColor {
  // fixed categorical order (never cycled) -- a voice beyond the 8th falls
  // back to a shared "other" color rather than reusing an earlier hue
  static const QList<QColor> voice_colors{
      QColor("#2a78d6"), QColor("#eb6834"), QColor("#1baf7a"),
      QColor("#eda100"), QColor("#e87ba4"), QColor("#008300"),
      QColor("#4a3aa7"), QColor("#e34948"),
  };
  Q_ASSERT(global_voice_index >= 0);
  if (global_voice_index < voice_colors.size()) {
    return voice_colors.at(global_voice_index);
  }
  static const auto other_voice_color = QColor("#898781");
  return other_voice_color;
}

void draw_legend_row(QGraphicsScene& legend_scene, const QString& name,
                     const int global_voice_index, const double row_y) {
  static const auto PIANO_ROLL_LEGEND_SWATCH_SIZE = 10.0;

  legend_scene.addRect(0, row_y, PIANO_ROLL_LEGEND_SWATCH_SIZE,
                       PIANO_ROLL_LEGEND_SWATCH_SIZE, QPen(Qt::NoPen),
                       QBrush(get_voice_color(global_voice_index)));
  auto& label = get_reference(legend_scene.addSimpleText(name));
  label.setBrush(legend_scene.palette().color(QPalette::WindowText));
  label.setPos(
      PIANO_ROLL_LEGEND_SWATCH_SIZE + PIANO_ROLL_AXIS_LABEL_GAP,
      row_y - ((label.boundingRect().height() - PIANO_ROLL_LEGEND_SWATCH_SIZE) /
               2));
}

// the latest end time of notes [first_note_number, first_note_number +
// number_of_notes) of a chord starting at play_state's current time; a note
// only ends later than end_ms by its own beats at the chord's tempo
template <NoteInterface SubNote>
[[nodiscard]] auto get_notes_end_ms(const PlayState& play_state,
                                    const QList<SubNote>& notes,
                                    const int first_note_number,
                                    const int number_of_notes, double end_ms)
    -> double {
  const auto end_note_number = std::min(first_note_number + number_of_notes,
                                        static_cast<int>(notes.size()));
  for (auto note_number = first_note_number; note_number < end_note_number;
       ++note_number) {
    end_ms = std::max(end_ms,
                      play_state.current_time +
                          get_duration_in_milliseconds(
                              play_state.current_tempo,
                              rational_to_double(notes.at(note_number).beats)));
  }
  return end_ms;
}

auto get_chord_number_at_time(const QList<double>& chord_start_times,
                              const double time_ms) -> int {
  const auto first_later_iterator =
      std::ranges::upper_bound(chord_start_times, time_ms);
  return static_cast<int>(first_later_iterator - chord_start_times.begin()) - 1;
}

// the index (into piano_roll_scene.events) of the frontmost note bar under
// viewport_pos -- skipping anything else drawn over the bars, like the
// playhead line (z=1), so a click right where the playhead already sits
// still lands on the bar underneath it
auto get_event_index_at_viewport_pos(
    const PianoRollNotesScene& piano_roll_scene, const QPoint& viewport_pos)
    -> std::optional<int> {
  const auto& view = piano_roll_scene.view;
  for (auto* const item_pointer : piano_roll_scene.items(
           view.mapToScene(viewport_pos), Qt::IntersectsItemShape,
           Qt::DescendingOrder, view.transform())) {
    const auto event_index_data = get_reference(item_pointer).data(0);
    if (event_index_data.isValid()) {
      return event_index_data.toInt();
    }
  }
  return std::nullopt;
}

auto get_chord_number_at_viewport_pos(
    const PianoRollNotesScene& piano_roll_scene, const QPoint& viewport_pos)
    -> int {
  const auto maybe_event_index =
      get_event_index_at_viewport_pos(piano_roll_scene, viewport_pos);
  if (maybe_event_index.has_value()) {
    return piano_roll_scene.events.at(*maybe_event_index).chord_number;
  }
  const auto scene_pos = piano_roll_scene.view.mapToScene(viewport_pos);
  return get_chord_number_at_time(
      piano_roll_scene.chord_start_times,
      std::max(0.0, scene_pos.x()) / PIANO_ROLL_PIXELS_PER_MS);
}

// selects every chord row between anchor_chord_number and
// current_chord_number (in either order), scrolled to current_chord_number
void select_chord_range_at_playhead(PianoRollWidget& widget,
                                    const int anchor_chord_number,
                                    const int current_chord_number) {
  auto& switch_table = widget.window_body.switch_column.switch_table;
  if (switch_table.delegate.current_row_type != RowType::chord_type) {
    return;
  }
  const auto number_of_chords =
      static_cast<int>(widget.piano_roll_scene.chord_start_times.size());
  if (number_of_chords == 0) {
    return;
  }
  // both come from a playhead position inside the song (a drag, or
  // playback, which only runs over chords, starting at the first one), so
  // they always name an existing chord
  Q_ASSERT(anchor_chord_number >= 0 && anchor_chord_number < number_of_chords);
  Q_ASSERT(current_chord_number >= 0 &&
           current_chord_number < number_of_chords);
  const auto first_chord_number =
      std::min(anchor_chord_number, current_chord_number);
  const auto last_chord_number =
      std::max(anchor_chord_number, current_chord_number);

  auto& selection_model = get_selection_model(switch_table);
  const auto selected_rows = selection_model.selectedRows();
  if (selected_rows.size() == last_chord_number - first_chord_number + 1 &&
      std::ranges::all_of(selected_rows,
                          [first_chord_number, last_chord_number](
                              const QModelIndex& index) -> bool {
                            return first_chord_number <= index.row() &&
                                   index.row() <= last_chord_number;
                          })) {
    return;
  }

  auto& chords_model = switch_table.chords_model;
  widget.selecting_chord_from_playhead = true;
  select_rows_and_scroll(switch_table,
                         chords_model.index(first_chord_number, 0),
                         chords_model.index(last_chord_number, 0),
                         chords_model.index(current_chord_number, 0));
  widget.selecting_chord_from_playhead = false;
}

// called whenever the playhead moves on its own -- from a manual drag
// (PianoRollWidget::eventFilter) or a running playback timer tick
// (update_playhead_position() below) -- so the switch table's own
// selection follows the cursor back. Deliberately NOT called from
// position_playhead() itself, since that's also invoked reactively by
// apply_selection_highlight() after any table selection change (including
// a multi-row range); calling this from there would collapse that
// selection down to a single row the instant it was made. Only applies
// while the table is showing chords: a note or voice row has no single
// "current chord" to reselect into, and reselecting a chord there would
// kick the user out of whichever chord's notes/voices they're editing.
void select_chord_at_playhead(PianoRollWidget& widget, const double time_ms) {
  const auto chord_number = get_chord_number_at_time(
      widget.piano_roll_scene.chord_start_times, time_ms);
  select_chord_range_at_playhead(widget, chord_number, chord_number);
}

// selects the note row (in whichever of pitched_notes_model /
// unpitched_notes_model matches the clicked bar's own kind) corresponding to
// a note bar clicked directly in the piano roll -- the notes-mode
// counterpart to select_chord_at_playhead/select_chord_range_at_playhead,
// which only act while the table is in chord mode. A no-op unless the
// switch table is already showing notes of that exact kind (e.g. clicking a
// pitched note's bar while the table shows unpitched notes has no row to
// select); in notes mode the piano roll only draws that chord's notes, so
// the bar is always from the table's own chord.
void select_note_at_bar(SwitchTable& switch_table, const NoteEvent& event) {
  const auto current_row_type = switch_table.delegate.current_row_type;
  const auto is_pitched = event.is_pitched;
  if (current_row_type != (is_pitched ? RowType::pitched_note_type
                                      : RowType::unpitched_note_type)) {
    return;
  }
  // in notes mode the piano roll only draws the table's own chord
  Q_ASSERT((is_pitched
                ? switch_table.pitched_notes_model.parent_chord_number
                : switch_table.unpitched_notes_model.parent_chord_number) ==
           event.chord_number);

  const auto note_index =
      is_pitched
          ? switch_table.pitched_notes_model.index(event.note_number, 0)
          : switch_table.unpitched_notes_model.index(event.note_number, 0);
  const auto selected_rows = get_selection_model(switch_table).selectedRows();
  if (selected_rows.size() == 1 && selected_rows.at(0) == note_index) {
    return;
  }
  select_row_and_scroll(switch_table, note_index);
}

// position_playhead() recenters the view every tick while playing, fighting
// any manual scroll (drag on the scrollbar, or wheel) the user does at the
// same time -- two writes to the same scroll position within one 33ms tick
// leave rendering artifacts behind that read as extra, stuck red cursor
// lines. Disabling manual scrolling during playback removes the conflicting
// writer entirely.
void set_manual_scrolling_enabled(PianoRollWidget& widget, const bool enabled) {
  auto& notes_view = widget.piano_roll_scene.view;
  get_reference(notes_view.horizontalScrollBar()).setEnabled(enabled);
  get_reference(notes_view.verticalScrollBar()).setEnabled(enabled);
  get_reference(widget.axis_scene.view.verticalScrollBar()).setEnabled(enabled);
}

// reapplies the highlight/cursor implied by widget.selection against the
// notes scene's current note_items -- called both from
// set_piano_roll_selection() and from the end of rebuild_piano_roll_scene(),
// since rebuilding replaces every QGraphicsRectItem (and thus wipes any
// highlight pen set on the old ones)
void apply_selection_highlight(PianoRollWidget& widget) {
  static const auto PIANO_ROLL_HIGHLIGHT_PEN_WIDTH = 2.0;

  const auto& song = widget.window_body.song;
  auto& piano_roll_scene = widget.piano_roll_scene;
  const auto& selection = widget.selection;
  const auto& events = piano_roll_scene.events;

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

  // styles each note bar's pen (note_items is parallel to events), leaving
  // highlighted_bounds as the union of the highlighted bars' scene bounds (a
  // null rect if none are highlighted) so it can be scrolled into view below
  QRectF highlighted_bounds;
  auto& note_items = piano_roll_scene.note_items;
  Q_ASSERT(note_items.size() == events.size());
  for (auto event_index = 0; event_index < note_items.size(); ++event_index) {
    auto& note_item = get_reference(note_items.at(event_index));
    if (is_selected(events.at(event_index))) {
      // cosmetic so the highlight stroke stays a constant device-pixel
      // width instead of stretching with the notes view's horizontal zoom
      // transform (see set_notes_view_time_zoom) -- otherwise at high zoom
      // the selected note's right edge is oversized enough to look like a
      // stray, unlabeled extra tick past the note's true end time
      auto highlight_pen =
          QPen(piano_roll_scene.palette().color(QPalette::WindowText),
               PIANO_ROLL_HIGHLIGHT_PEN_WIDTH);
      highlight_pen.setCosmetic(true);
      note_item.setPen(highlight_pen);
      highlighted_bounds =
          highlighted_bounds.united(note_item.sceneBoundingRect());
    } else {
      note_item.setPen(QPen(Qt::NoPen));
    }
  }

  const auto has_selection =
      (is_chord_selection || is_note_selection) && number_of_rows > 0;

  if (!has_selection) {
    if (!piano_roll_scene.playhead_active) {
      piano_roll_scene.playhead.hide();
    }
    hide_selection_rectangle(piano_roll_scene);
    return;
  }

  const auto [range_start_ms, range_end_ms] =
      get_selection_time_bounds(song, selection);

  // a shaded box over the selected range's own timeline extent -- driven
  // straight off the committed selection (rather than raw drag position),
  // so it stays visible after the mouse is released, tracks table-driven
  // selection changes too, and disappears only once the selection itself
  // is cleared or moves to a voice table
  show_selection_rectangle(piano_roll_scene,
                           to_scene_x(piano_roll_scene, range_start_ms),
                           to_scene_x(piano_roll_scene, range_end_ms));

  // playback already owns the cursor line while it's running, and so does
  // an in-progress manual drag (which set it more precisely than a chord's
  // start time); a selection change caused by select_chord_at_playhead()
  // itself shouldn't reposition the cursor either, since it's just
  // reporting where the cursor already is -- don't yank it away from any
  // of the three just because the table selection changed underneath it
  if (!piano_roll_scene.playhead_active &&
      !piano_roll_scene.playhead_dragging &&
      !widget.selecting_chord_from_playhead) {
    piano_roll_scene.playhead.show();
    position_playhead(piano_roll_scene, range_start_ms, false);
  }
  if (!highlighted_bounds.isNull()) {
    piano_roll_scene.view.ensureVisible(
        highlighted_bounds, static_cast<int>(PIANO_ROLL_SCENE_MARGIN),
        static_cast<int>(PIANO_ROLL_SCENE_MARGIN));
  }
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
                               return end_time <= event.start_time_ms;
                             }) -
        lane_end_times.begin());
    if (lane == lane_end_times.size()) {
      lane_end_times.push_back(0);
    }
    lane_end_times[lane] = event.start_time_ms + event.duration_ms;
    lanes.push_back(lane);
  }
  return lanes;
}

// draws a tick + note-name label at every octave (C) at or above the lowest
// pitched note present, up through the highest octave that still fits within
// a fixed margin above the highest note -- ticks beyond either margin would
// just sit off the visible graph, so they're skipped rather than drawn there.
// Returns the horizontal axis' y, a fixed few semitones below the lowest
// note (not snapped to any tick), so the lowest note's bar never reads as
// glued to the axis line
auto draw_pitch_axis(PianoRollColumnScene& axis_scene,
                     const QList<NoteEvent>& events) -> double {
  // how far below the lowest note the horizontal axis sits -- enough that
  // the lowest note's bar never reads as glued to (or nearly touching) the
  // axis line, without wasting a full octave of empty space underneath it
  static const auto PIANO_ROLL_AXIS_PITCH_MARGIN_SEMITONES = 3.0;

  auto min_midi = std::numeric_limits<double>::max();
  auto max_midi = std::numeric_limits<double>::lowest();
  for (const auto& event : events) {
    if (event.is_pitched) {
      const auto midi_number = frequency_to_midi_number(event.frequency);
      min_midi = std::min(min_midi, midi_number);
      max_midi = std::max(max_midi, midi_number);
    }
  }
  if (min_midi > max_midi) {
    return PIANO_ROLL_DEFAULT_AXIS_Y;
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

  // drawn into axis_scene (not the notes scene) -- it's the same
  // y = -midi * PIANO_ROLL_PIXELS_PER_SEMITONE coordinate formula as the note
  // bars, so the two views' vertical scrollbars (kept in lockstep by
  // PianoRollWidget's constructor) line the ticks up with their notes despite
  // living in separate scenes
  const auto text_color = axis_scene.palette().color(QPalette::WindowText);
  for (auto midi_value = first_octave; midi_value <= last_octave;
       midi_value = midi_value + HALFSTEPS_PER_OCTAVE) {
    const auto tick_y = -midi_value * PIANO_ROLL_PIXELS_PER_SEMITONE;
    axis_scene.addLine(PIANO_ROLL_AXIS_X - PIANO_ROLL_AXIS_TICK_LENGTH, tick_y,
                       PIANO_ROLL_AXIS_X, tick_y, text_color);

    auto& label =
        get_reference(axis_scene.addSimpleText(get_note_name(midi_value)));
    label.setBrush(text_color);
    const auto& label_rect = label.boundingRect();
    label.setPos(PIANO_ROLL_AXIS_X - PIANO_ROLL_AXIS_TICK_LENGTH -
                     PIANO_ROLL_AXIS_LABEL_GAP - label_rect.width(),
                 tick_y - (label_rect.height() / 2));
  }

  return -axis_pitch * PIANO_ROLL_PIXELS_PER_SEMITONE;
}

void draw_note_bars(PianoRollNotesScene& notes_scene,
                    const int number_of_pitched_voices, const double axis_y) {
  static const auto PIANO_ROLL_NOTE_BAR_THICKNESS = 4.0;
  static const auto PIANO_ROLL_MIN_BAR_WIDTH = 1.0;
  static const auto PIANO_ROLL_UNPITCHED_LANE_GAP = 30.0;

  const auto& events = notes_scene.events;
  const auto unpitched_lanes = get_unpitched_lanes(events);
  const auto unpitched_lane_top = axis_y + PIANO_ROLL_UNPITCHED_LANE_GAP;

  auto& note_items = notes_scene.note_items;
  for (auto event_index = 0; event_index < events.size(); ++event_index) {
    const auto& event = events.at(event_index);
    const auto bar_x = to_scene_x(notes_scene, event.start_time_ms);
    const auto width = std::max(PIANO_ROLL_MIN_BAR_WIDTH,
                                event.duration_ms * PIANO_ROLL_PIXELS_PER_MS);

    const auto is_pitched = event.is_pitched;
    // pitched bars center on their exact pitch line (one semitone = 6px);
    // unpitched lanes are much taller 20px bands, so their bars center
    // within the band instead. Using the band offset for pitched notes too
    // would push low notes' bars several pixels below their true pitch line
    // -- enough to dip below the horizontal axis for the lowest notes in a
    // song.
    const auto bar_y =
        is_pitched
            ? (-frequency_to_midi_number(event.frequency) *
               PIANO_ROLL_PIXELS_PER_SEMITONE) -
                  (PIANO_ROLL_NOTE_BAR_THICKNESS / 2)
            : unpitched_lane_top +
                  (unpitched_lanes.at(event_index) * PIANO_ROLL_LANE_HEIGHT) +
                  ((PIANO_ROLL_LANE_HEIGHT - PIANO_ROLL_NOTE_BAR_THICKNESS) /
                   2);

    const auto global_voice_index =
        is_pitched ? event.voice_number
                   : number_of_pitched_voices + event.voice_number;
    auto& note_item = get_reference(notes_scene.addRect(
        bar_x, bar_y, width, PIANO_ROLL_NOTE_BAR_THICKNESS, QPen(Qt::NoPen),
        QBrush(get_voice_color(global_voice_index))));
    // lets the double-click event filter trace a clicked rect back to the
    // NoteEvent (and thus chord/note) it represents
    note_item.setData(0, event_index);
    note_items.push_back(&note_item);
  }
}

// repopulates the notes scene with a fresh set of note bars + the
// pitch/time axes for the current song
void rebuild_notes_scene(PianoRollWidget& widget) {
  const auto& song = widget.window_body.song;
  auto& notes_scene = widget.piano_roll_scene;
  auto& playhead = notes_scene.playhead;
  auto& selection_rectangle = notes_scene.selection_rectangle;

  // the playhead and selection box outlive every rebuild, so take them out
  // before clear() would delete them
  notes_scene.removeItem(&playhead);
  const auto saved_line = playhead.line();
  const auto was_visible = playhead.isVisible();

  notes_scene.removeItem(&selection_rectangle);
  const auto saved_selection_rectangle = selection_rectangle.rect();
  const auto selection_rectangle_was_visible = selection_rectangle.isVisible();

  notes_scene.clear();
  notes_scene.note_items.clear();
  // clear() above already deleted these items -- just drop the now-
  // dangling pointers so redraw_time_axis_ticks() doesn't try to remove
  // them again below
  notes_scene.time_axis_items.clear();

  widget.axis_scene.clear();

  const auto notes_mode_chord_number =
      get_parent_chord_number(widget.window_body.switch_column.switch_table);
  notes_scene.events = get_shown_events(song, notes_mode_chord_number);
  notes_scene.chord_start_times = get_chord_start_times(song);

  // in notes mode the axis should only span the window during which this
  // chord's own notes play, not every silent millisecond since the song
  // began -- so rebase time 0 to the chord's own start time (0 outside
  // notes mode, leaving the axis as the whole song's timeline)
  const auto& chord_start_times = notes_scene.chord_start_times;
  Q_ASSERT(notes_mode_chord_number <
           static_cast<int>(chord_start_times.size()));
  const auto time_axis_baseline_ms =
      notes_mode_chord_number != -1
          ? chord_start_times.at(notes_mode_chord_number)
          : 0.0;
  notes_scene.time_axis_baseline_ms = time_axis_baseline_ms;

  auto max_time_ms = 0.0;
  for (const auto& event : notes_scene.events) {
    max_time_ms =
        std::max(max_time_ms, event.start_time_ms + event.duration_ms -
                                  time_axis_baseline_ms);
  }

  const auto axis_y = draw_pitch_axis(widget.axis_scene, notes_scene.events);
  draw_time_axis(notes_scene, axis_y, max_time_ms);
  draw_note_bars(notes_scene, static_cast<int>(song.pitched_voices.size()),
                 axis_y);

  // sized from itemsBoundingRect() before the playhead is added back in --
  // otherwise its line (spanning the full previous scene height, restored
  // from saved_line below) would get baked into this pass' bounding box,
  // permanently inflating the scrollable area with stale blank space that
  // never shrinks back down even after the real content shrinks
  notes_scene.setSceneRect(notes_scene.itemsBoundingRect().adjusted(
      -PIANO_ROLL_SCENE_MARGIN, -PIANO_ROLL_SCENE_MARGIN,
      PIANO_ROLL_SCENE_MARGIN, PIANO_ROLL_SCENE_MARGIN));

  notes_scene.addItem(&playhead);
  playhead.setLine(saved_line);
  playhead.setVisible(was_visible);

  notes_scene.addItem(&selection_rectangle);
  selection_rectangle.setRect(saved_selection_rectangle);
  selection_rectangle.setVisible(selection_rectangle_was_visible);
}

// lists every voice (pitched first, then unpitched) as a colored swatch +
// name, in the same order used to assign global_voice_index for coloring,
// then sizes legend_scene to exactly fit its content (plus a margin), so
// the fixed-width column stays as narrow as the longest voice name rather
// than an arbitrary guessed width
void draw_legend(PianoRollColumnScene& legend_scene, const Song& song) {
  static const auto PIANO_ROLL_LEGEND_GAP = 10.0;

  auto& view = legend_scene.view;

  legend_scene.clear();
  const auto voice_names =
      get_names(song.pitched_voices) + get_names(song.unpitched_voices);
  for (auto global_voice_index = 0; global_voice_index < voice_names.size();
       ++global_voice_index) {
    draw_legend_row(legend_scene, voice_names.at(global_voice_index),
                    global_voice_index,
                    global_voice_index * PIANO_ROLL_LANE_HEIGHT);
  }

  const auto legend_bounds = legend_scene.itemsBoundingRect().adjusted(
      -PIANO_ROLL_LEGEND_GAP, -PIANO_ROLL_LEGEND_GAP, PIANO_ROLL_LEGEND_GAP,
      PIANO_ROLL_LEGEND_GAP);
  legend_scene.setSceneRect(legend_bounds);
  view.setFixedWidth(static_cast<int>(std::ceil(legend_bounds.width())) +
                     (2 * view.frameWidth()));
}

// sizes the axis and notes views, and the widget itself, to the freshly
// drawn scenes
void fit_views_to_scenes(PianoRollWidget& widget) {
  auto& piano_roll_scene = widget.piano_roll_scene;
  auto& axis_scene = widget.axis_scene;

  const auto& scene_rect = piano_roll_scene.sceneRect();
  // the pitch ticks/labels' own scene has no notes to size itself against,
  // so its bounding rect's left edge is exactly the widest label's left
  // edge (mirroring the -MARGIN breathing room the notes scene gives
  // itself); vertically, though, the two views' scrollbars are kept in
  // lockstep (wired up in the constructor), so their scene rects have to
  // share one vertical range -- the union of both scenes' own content --
  // or the two would drift out of alignment whenever a tick/label pokes
  // slightly above or below the notes scene's own margin
  const auto axis_left =
      axis_scene.itemsBoundingRect().left() - PIANO_ROLL_SCENE_MARGIN;
  const auto axis_column_width = PIANO_ROLL_AXIS_X - axis_left;
  const auto vertical_rect = scene_rect.united(axis_scene.itemsBoundingRect());

  axis_scene.view.setFixedWidth(static_cast<int>(std::ceil(axis_column_width)) +
                                (2 * axis_scene.view.frameWidth()));
  axis_scene.view.setSceneRect(axis_left, vertical_rect.top(),
                               axis_column_width, vertical_rect.height());

  // without this, scrolling the notes view all the way left would reveal
  // blank scene space to the left of the axis line (the -MARGIN gutter
  // baked into scene_rect) rather than clipping flush against it, since
  // that gutter is meant for axis_scene's column, not this one
  piano_roll_scene.view.setSceneRect(PIANO_ROLL_AXIS_X, vertical_rect.top(),
                                     scene_rect.right() - PIANO_ROLL_AXIS_X,
                                     vertical_rect.height());

  // a short song (few voices, narrow pitch range) doesn't need nearly as
  // much vertical space as PIANO_ROLL_MIN_HEIGHT reserves -- letting the
  // dock grow well past the content just leaves blank gray space below the
  // last note. Capping it at the content's own height (plus the chrome
  // around it) means dragging the dock splitter taller stops being useful
  // once the whole piano roll is already on screen, rather than dragging
  // in dead space. Still floored at PIANO_ROLL_MIN_HEIGHT so an
  // empty/near-empty piano roll doesn't collapse to a sliver.
  auto& notes_scene_view = piano_roll_scene.view;
  const auto& row_margins = widget.row_layout.contentsMargins();
  const auto chrome_height =
      (2 * notes_scene_view.frameWidth()) +
      get_reference(notes_scene_view.horizontalScrollBar())
          .sizeHint()
          .height() +
      row_margins.top() + row_margins.bottom();
  widget.setMaximumHeight(static_cast<int>(
      std::max(static_cast<double>(PIANO_ROLL_MIN_HEIGHT),
               std::ceil(vertical_rect.height() + chrome_height))));
}

// stops the playback timer driving the playhead, and gives scrolling back
// to the user; shared by stopping playback early and reaching its end
void end_playhead_animation(PianoRollWidget& widget) {
  auto& piano_roll_scene = widget.piano_roll_scene;
  piano_roll_scene.playhead_timer.stop();
  piano_roll_scene.playhead_active = false;
  set_manual_scrolling_enabled(widget, true);
}

}  // namespace

auto get_chords_time_bounds(const Song& song, const int first_chord_number,
                            const int number_of_chords)
    -> std::pair<double, double> {
  // walks the chords directly rather than building every note's
  // NoteEvent, since only the selected chords' note end times matter
  const auto& chords = song.chords;
  auto play_state = get_play_state_before_chord(song, first_chord_number);
  const auto baseline_ms = play_state.current_time;
  auto end_ms = baseline_ms;
  walk_chords(play_state, chords, first_chord_number,
              std::min(first_chord_number + number_of_chords,
                       static_cast<int>(chords.size())),
              [&](int /*chord_number*/, const Chord& chord) -> void {
                end_ms = get_notes_end_ms(
                    play_state, chord.pitched_notes, 0,
                    static_cast<int>(chord.pitched_notes.size()), end_ms);
                end_ms = get_notes_end_ms(
                    play_state, chord.unpitched_notes, 0,
                    static_cast<int>(chord.unpitched_notes.size()), end_ms);
              });
  return {baseline_ms, end_ms};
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
  const auto baseline_ms = play_state.current_time;
  const auto& chord = song.chords.at(chord_number);
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;
  return {
      baseline_ms,
      row_type == RowType::pitched_note_type
          ? get_notes_end_ms(play_state, chord.pitched_notes, first_row_number,
                             number_of_rows, baseline_ms)
          : get_notes_end_ms(play_state, chord.unpitched_notes,
                             first_row_number, number_of_rows, baseline_ms)};
}

void zoom_in_piano_roll(PianoRollWidget& widget) {
  auto& notes_scene = widget.piano_roll_scene;
  set_notes_view_time_zoom(
      notes_scene, notes_scene.time_zoom_factor * PIANO_ROLL_TIME_ZOOM_STEP);
}

void zoom_out_piano_roll(PianoRollWidget& widget) {
  auto& notes_scene = widget.piano_roll_scene;
  set_notes_view_time_zoom(
      notes_scene, notes_scene.time_zoom_factor / PIANO_ROLL_TIME_ZOOM_STEP);
}

void set_piano_roll_selection(PianoRollWidget& widget,
                              const TableSelection& selection) {
  widget.selection = selection;
  apply_selection_highlight(widget);
}

void rebuild_piano_roll_scene(PianoRollWidget& widget) {
  rebuild_notes_scene(widget);
  draw_legend(widget.legend_scene, widget.window_body.song);
  fit_views_to_scenes(widget);
  apply_selection_highlight(widget);
}

void start_piano_roll_playhead(PianoRollWidget& widget,
                               const double baseline_ms, const double end_ms) {
  static const auto PIANO_ROLL_TIMER_INTERVAL_MS = 33;

  set_manual_scrolling_enabled(widget, false);

  auto& piano_roll_scene = widget.piano_roll_scene;
  piano_roll_scene.playhead_baseline_ms = baseline_ms;
  piano_roll_scene.playhead_end_ms = end_ms;
  piano_roll_scene.playhead_elapsed_timer.restart();
  piano_roll_scene.playhead_active = true;
  piano_roll_scene.playhead.show();

  // decides which transition position_playhead() should run, based on
  // where the playhead is starting relative to the view's current
  // (not-yet-moved) center -- see PlayheadTransition
  auto& view = piano_roll_scene.view;
  const auto initial_center_x =
      view.mapToScene(get_reference(view.viewport()).rect())
          .boundingRect()
          .center()
          .x();
  const auto playhead_x = to_scene_x(piano_roll_scene, baseline_ms);
  if (playhead_x <= initial_center_x) {
    piano_roll_scene.playhead_transition =
        PlayheadTransition::waiting_to_reach_center;
  } else {
    piano_roll_scene.playhead_transition = PlayheadTransition::catching_up;
    piano_roll_scene.playhead_catchup_start_center_x = initial_center_x;
  }

  position_playhead(piano_roll_scene, baseline_ms);
  piano_roll_scene.playhead_timer.start(PIANO_ROLL_TIMER_INTERVAL_MS);
}

void stop_piano_roll_playhead(PianoRollWidget& widget) {
  end_playhead_animation(widget);
  widget.piano_roll_scene.playhead_transition = PlayheadTransition::none;
  apply_selection_highlight(widget);
}

void update_playhead_position(PianoRollWidget& widget) {
  auto& piano_roll_scene = widget.piano_roll_scene;
  if (!piano_roll_scene.playhead_active) {
    return;
  }
  const auto current_ms =
      piano_roll_scene.playhead_baseline_ms +
      static_cast<double>(piano_roll_scene.playhead_elapsed_timer.elapsed());
  if (current_ms >= piano_roll_scene.playhead_end_ms) {
    end_playhead_animation(widget);
    position_playhead(piano_roll_scene, piano_roll_scene.playhead_end_ms);
    select_chord_at_playhead(widget, piano_roll_scene.playhead_end_ms);
    return;
  }
  position_playhead(piano_roll_scene, current_ms);
  select_chord_at_playhead(widget, current_ms);
}

PianoRollWidget::PianoRollWidget(const WindowBody& window_body_input)
    : window_body(window_body_input),
      piano_roll_scene(*(new PianoRollNotesScene(*this))),
      axis_scene(*(new PianoRollColumnScene(*this))),
      legend_scene(*(new PianoRollColumnScene(*this))),
      row_layout(*(new QHBoxLayout(this))) {
  // a bottom dock would otherwise default to a cramped sliver; this keeps
  // it usable out of the box while still letting the user drag it taller
  // (or shorter, down to this floor) via the splitter
  setMinimumHeight(PIANO_ROLL_MIN_HEIGHT);

  auto& axis_view = axis_scene.view;
  // scrolled only through piano_roll_scene's view (see below)
  axis_view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  // must match PianoRollNotesScene's alignment (Qt::AlignLeft | AlignTop):
  // when this scene's content is shorter than the viewport (e.g. a new
  // song with one note), QGraphicsView falls back to alignment-based
  // static positioning instead of scrolling, so a mismatched alignment
  // here would decouple this view's ticks from the notes view's content
  // even though both scenes place items at the same scene y-coordinate
  axis_view.setAlignment(Qt::AlignLeft | Qt::AlignTop);
  // each QGraphicsView draws its own sunken frame by default, which shows
  // up as a gray seam between this view and the main view even with the
  // layout's spacing at 0 -- dropping both frames removes that seam while
  // leaving the two views' contents flush against each other
  axis_view.setFrameShape(QFrame::NoFrame);

  row_layout.setSpacing(0);
  row_layout.addWidget(&axis_scene.view);
  row_layout.addWidget(&piano_roll_scene.view);
  row_layout.addWidget(&legend_scene.view);

  QObject::connect(
      piano_roll_scene.view.verticalScrollBar(), &QScrollBar::valueChanged,
      this, [this](const int value) -> auto {
        get_reference(axis_scene.view.verticalScrollBar()).setValue(value);
      });
  // kept symmetric so that scrolling with the mouse wheel while hovered
  // over the axis column (still possible despite the hidden scrollbar)
  // moves the main view along with it, rather than desyncing the two
  QObject::connect(axis_scene.view.verticalScrollBar(),
                   &QScrollBar::valueChanged, this,
                   [this](const int value) -> auto {
                     get_reference(piano_roll_scene.view.verticalScrollBar())
                         .setValue(value);
                   });

  QObject::connect(&piano_roll_scene.playhead_timer, &QTimer::timeout, this,
                   [this]() -> auto { update_playhead_position(*this); });

  // the view has no interactivity of its own (no item selection, no
  // custom QGraphicsView subclass), so double-clicks and ctrl+wheel zoom
  // are picked up via an event filter on the viewport rather than
  // overriding QGraphicsView
  get_reference(piano_roll_scene.view.viewport()).installEventFilter(this);

  rebuild_piano_roll_scene(*this);
}

auto PianoRollWidget::eventFilter(QObject* watched_pointer,
                                  QEvent* event_pointer) -> bool {
  if (watched_pointer != piano_roll_scene.view.viewport()) {
    return QWidget::eventFilter(watched_pointer, event_pointer);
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
      const auto maybe_event_index =
          get_event_index_at_viewport_pos(piano_roll_scene, mouse_event.pos());
      if (maybe_event_index.has_value()) {
        const auto& note_event = piano_roll_scene.events.at(*maybe_event_index);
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
      // selection-driven position in drag_playhead_to()
      if (piano_roll_scene.playhead_active) {
        stop_piano_roll_playhead(*this);
      }
      piano_roll_scene.playhead_dragging = true;
      drag_start_chord_number =
          get_chord_number_at_viewport_pos(piano_roll_scene, mouse_event.pos());
      const auto maybe_event_index =
          get_event_index_at_viewport_pos(piano_roll_scene, mouse_event.pos());
      drag_playhead_to(piano_roll_scene, mouse_event.pos());
      select_chord_range_at_playhead(*this, drag_start_chord_number,
                                     drag_start_chord_number);
      // while in note mode, clicking directly on a note bar also selects
      // that note's own row in the switch table -- mirroring the
      // above chord-mode range select, but keyed to the exact bar
      // clicked (via the same item hit-test note_double_clicked uses)
      // rather than nearest-chord-by-time, since a click that misses
      // every bar has no single note row to select
      if (maybe_event_index.has_value()) {
        select_note_at_bar(window_body.switch_column.switch_table,
                           piano_roll_scene.events.at(*maybe_event_index));
      }
      return true;
    }
    case QEvent::MouseMove: {
      if (!piano_roll_scene.playhead_dragging) {
        break;
      }
      const auto& mouse_event =
          get_reference(dynamic_cast<QMouseEvent*>(&event));
      const auto current_chord_number =
          get_chord_number_at_viewport_pos(piano_roll_scene, mouse_event.pos());
      drag_playhead_to(piano_roll_scene, mouse_event.pos());
      select_chord_range_at_playhead(*this, drag_start_chord_number,
                                     current_chord_number);
      return true;
    }
    case QEvent::MouseButtonRelease:
      if (!piano_roll_scene.playhead_dragging) {
        break;
      }
      piano_roll_scene.playhead_dragging = false;
      drag_start_chord_number = -1;
      return true;
    default:
      break;
  }
  return QWidget::eventFilter(watched_pointer, event_pointer);
}
