#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QRectF>
#include <optional>
#include <utility>

#include "common/helpers.hpp"
#include "models/TableSelection.hpp"
#include "piano_roll/PitchAxis.hpp"
#include "piano_roll/PlayheadTransition.hpp"
#include "piano_roll/SceneWithView.hpp"
#include "song/NoteEvent.hpp"

struct Song;
struct WindowBody;

static const auto PIANO_ROLL_TIME_ZOOM_STEP = 1.25;
static const auto MILLISECONDS_PER_SECOND = 1000.0;
static const auto DEFAULT_PIXELS_PER_SECOND = 100.0;
static const auto MIN_PIXELS_PER_SECOND = 25.0;
static const auto MAX_PIXELS_PER_SECOND = 800.0;
static const auto PIXELS_PER_SEMITONE = 6.0;
static const auto PIANO_ROLL_SCENE_MARGIN = 10.0;
// the item data key for the number, in note_events, of a note bar's event
static const auto NOTE_EVENT_NUMBER_KEY = 0;
static const auto TICK_LENGTH_PIXELS = 5.0;
static const auto TICK_TO_TEXT_GAP_PIXELS = 4.0;

// the start of the first row, and the latest end of any of their notes,
// for timeline rows [first_row_number, first_row_number + number_of_rows)
[[nodiscard]] auto get_timeline_time_bounds(const Song& song,
                                            int first_row_number,
                                            int number_of_rows)
    -> std::pair<double, double>;

// get_timeline_time_bounds for a timeline selection, or, for a note selection,
// the start of its chord and the latest end of the selected notes, or, for
// an arrangement selection, the start of its first chord and the latest end
// of its notes; voice and section selections have no timeline position, so
// callers must rule them out
[[nodiscard]] auto get_selection_time_bounds(const Song& song,
                                             const TableSelection& selection)
    -> std::pair<double, double>;

// scene x is the song time in milliseconds, and scene y is the midi number
struct NotesScene : public SceneWithView {
  Q_OBJECT

 public:
  const WindowBody& window_body;

  std::optional<double> playhead_milliseconds;
  std::optional<std::pair<double, double>> selection_bounds_milliseconds;

  QTimer& playhead_timer;
  PitchAxis& pitch_axis;
  QElapsedTimer playhead_elapsed_timer;
  double playback_start_milliseconds = 0;
  double playhead_end_milliseconds = 0;
  bool playhead_active = false;

  PlayheadTransition playhead_transition = PlayheadTransition::none;
  double transition_start_center_milliseconds = 0.0;
  bool playhead_dragging = false;
  double pixels_per_second = DEFAULT_PIXELS_PER_SECOND;
  double time_axis_max_time_milliseconds = 0.0;
  double milliseconds_at_origin = 0.0;

  // what the scene draws: every chord the arrangement plays, at its time in
  // the song, so the open section's chord i is shown song chord
  // shown_song.open_chord_number + i; see get_shown_song
  ShownSong shown_song;
  // chord_number is the shown song's
  QList<NoteEvent> note_events;
  QList<QGraphicsRectItem*> note_bars;
  // of each shown song chord
  QList<double> row_start_times;

  // true while the piano roll itself selects switch table rows (on
  // click/drag/playback) -- that selection re-enters this scene
  // synchronously via replace_table's selectionChanged connection
  // (update_piano_roll_selection() -> set_piano_roll_selection()); without
  // this guard, set_piano_roll_selection() would treat the sync as an
  // ordinary table-driven selection change and reposition the cursor to the
  // newly-selected rows' start, snapping it backwards away from wherever the
  // drag/playback actually put it
  bool selecting_rows_from_piano_roll = false;

  // bounding box of the note bars highlighted by highlight_selected_notes(),
  // for move_playhead_to_selection() to scroll into view. Null when nothing
  // is highlighted
  QRectF highlighted_bounds;

  // the switch table's current selection, mirrored here by replace_table.cpp
  // (via set_piano_roll_selection()) every time it changes, so
  // rebuild_piano_roll_scene() can reapply the same highlight/cursor after
  // redrawing a fresh set of items. Starts out empty
  TableSelection selection;

  // the shown song chord under the cursor when the current playhead drag
  // started (-1 when not dragging, or when it started outside the open
  // section), so MouseMove can select the whole range of rows spanned
  // between there and wherever the drag is now, rather than just
  // re-targeting a single row to the latest position and losing everything
  // dragged over in between
  int drag_start_row_number = -1;
  // where the current playhead drag started, so the selection rectangle can
  // cover from there to wherever the drag is now
  double drag_start_milliseconds = 0.0;

  NotesScene(const WindowBody& window_body_input, QWidget& parent_widget);

  ~NotesScene() override = default;

  NO_MOVE_COPY(NotesScene)

  void drawBackground(QPainter* painter_pointer,
                      const QRectF& rectangle) override;
  void drawForeground(QPainter* painter_pointer,
                      const QRectF& rectangle) override;

  auto eventFilter(QObject* watched_pointer, QEvent* event_pointer)
      -> bool override;

 signals:
  // emitted when a note in the piano roll is double-clicked; MainWindow
  // connects to this to open the pitched/unpitched notes table for the
  // note's chord, scrolled to and highlighting that note. chord_number is
  // the chord's in the section arrangement_row_number plays, which is -1 if
  // the piano roll only shows the open section
  void note_double_clicked(int arrangement_row_number, int chord_number,
                           int note_number, bool is_pitched);
};

// for sizes that are fixed in pixels, like text and gaps
[[nodiscard]] auto pixels_to_semitones(double pixels) -> double;

// higher pitches are further up, so the y axis is flipped
[[nodiscard]] auto get_notes_view_transform(const NotesScene& notes_scene)
    -> QTransform;

// at least a minimum number of pixels wide at the current zoom
[[nodiscard]] auto get_note_bar_width_milliseconds(
    const NotesScene& notes_scene, double duration_milliseconds) -> double;

[[nodiscard]] auto get_pixels_per_millisecond(const NotesScene& notes_scene)
    -> double;

// when zoom changes
void set_pixels_per_second(NotesScene& notes_scene,
                           double new_pixels_per_second);

// move playhead, and possibly scroll to keep up
void move_playhead_maybe_scroll(NotesScene& notes_scene,
                                double time_milliseconds,
                                bool follow_view = true);

void hide_playhead(NotesScene& notes_scene);

void draw_time_axis(NotesScene& notes_scene, double max_time_milliseconds);

// moves the playhead without scrolling
// e.g. while the user drags the playhead
void move_playhead_without_scroll(NotesScene& notes_scene,
                                  const QPoint& viewport_position);

void show_selection_rectangle(NotesScene& notes_scene,
                              double start_milliseconds,
                              double end_milliseconds);

void hide_selection_rectangle(NotesScene& notes_scene);

// repopulates the notes scene with a fresh set of note bars + the
// pitch/time axes for the current song
void rebuild_notes_scene(NotesScene& notes_scene);

// reapplies the highlight implied by notes_scene.selection against
// the notes scene's current note_bars -- called both from
// set_piano_roll_selection() and after rebuilding the scene, since
// rebuilding replaces every QGraphicsRectItem (and thus wipes any highlight
// pen set on the old ones)
void highlight_selected_notes(NotesScene& notes_scene);

// jumps the cursor to notes_scene.selection's start and scrolls the
// highlighted note bars into view, or hides the cursor if the selection has
// no timeline position. Does nothing during playback, which handles the
// cursor and scrolling itself
void move_playhead_to_selection(NotesScene& notes_scene);

// mirrors the switch table's selection onto the piano roll: highlights the
// corresponding note bar(s), jumps the cursor to the selection's start, and
// scrolls to keep both in view. number_of_rows == 0 clears the highlight and
// hides the cursor (used both for "nothing selected" and for voice-row
// selections, which have no timeline position)
void set_piano_roll_selection(NotesScene& notes_scene,
                              const TableSelection& selection);

void zoom_in_piano_roll(NotesScene& notes_scene);

void zoom_out_piano_roll(NotesScene& notes_scene);

void start_piano_roll_playhead(NotesScene& notes_scene,
                               double start_milliseconds,
                               double end_milliseconds);

// starts the playhead for playing selection, or, if to_end, playing from it
// to the end of the shown song, or stops it if the piano roll doesn't show
// the selection
void start_piano_roll_playhead_for_selection(NotesScene& notes_scene,
                                             const TableSelection& selection,
                                             bool to_end);

void stop_piano_roll_playhead(NotesScene& notes_scene);

// one playback timer tick: moves the playhead to the elapsed time, and the
// switch table's timeline selection along with it
void update_playhead_position(NotesScene& notes_scene);
