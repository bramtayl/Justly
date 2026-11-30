#include "VoiceViewTests.hpp"

#include <QtCore/QTemporaryDir>
#include <QtGui/QClipboard>
#include <QtGui/QUndoStack>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/PitchedVoiceColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "song/VoiceTimeline.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/IntervalRow.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

// pitched voices A and B, and unpitched voice D. Before the modulating chord,
// A starts notes at 0 and 2 beats, and B at 0 and 1. From it on, B starts a
// note at 0, then A and D at 1
const auto* const VOICE_SONG = R"(<?xml version="1.0"?>
<song>
  <gain>1</gain>
  <starting_key>220</starting_key>
  <starting_tempo>100</starting_tempo>
  <starting_velocity>64</starting_velocity>
  <timeline>
    <chord>
      <pitched_notes>
        <pitched_note><voice_name>A</voice_name><words>a0</words></pitched_note>
        <pitched_note><voice_name>B</voice_name></pitched_note>
      </pitched_notes>
    </chord>
    <chord>
      <pitched_notes>
        <pitched_note><voice_name>B</voice_name></pitched_note>
      </pitched_notes>
    </chord>
    <chord>
      <pitched_notes>
        <pitched_note><voice_name>A</voice_name><words>a2</words></pitched_note>
      </pitched_notes>
    </chord>
    <chord>
      <modulation>
        <interval><ratio><numerator>3</numerator><denominator>2</denominator></ratio></interval>
      </modulation>
      <pitched_notes>
        <pitched_note><voice_name>B</voice_name></pitched_note>
      </pitched_notes>
    </chord>
    <chord>
      <pitched_notes>
        <pitched_note><voice_name>A</voice_name><words>a5</words></pitched_note>
      </pitched_notes>
      <unpitched_notes>
        <unpitched_note><voice_name>D</voice_name></unpitched_note>
      </unpitched_notes>
    </chord>
  </timeline>
  <pitched_voices>
    <pitched_voice><name>A</name><instrument>Grand Piano</instrument></pitched_voice>
    <pitched_voice><name>B</name><instrument>Grand Piano</instrument></pitched_voice>
  </pitched_voices>
  <unpitched_voices>
    <unpitched_voice><name>D</name><percussion_set>Standard</percussion_set><midi_number>57</midi_number></unpitched_voice>
  </unpitched_voices>
</song>
)";

const VoiceFilter VOICE_A{.is_pitched = true, .voice_name = "A"};
const VoiceFilter VOICE_B{.is_pitched = true, .voice_name = "B"};
const VoiceFilter VOICE_D{.is_pitched = false, .voice_name = "D"};

const auto BEATS_COLUMN = static_cast<int>(TimelineColumn::beats_column);

// "*" if the chord modulates, then its beats, then its notes' voices and
// words, e.g. "* 1 A:a0 B"
auto describe(const Chord& chord) -> QString {
  const auto& beats = chord.beats;
  QStringList parts;
  if (chord.modulation.has_value()) {
    parts.push_back("*");
  }
  parts.push_back(
      beats.denominator == 1
          ? QString::number(beats.numerator)
          : QString("%1/%2").arg(beats.numerator).arg(beats.denominator));
  const auto add_notes = [&parts](const auto& notes) -> void {
    for (const auto& note : notes) {
      parts.push_back(note.words.isEmpty()
                          ? note.voice_name
                          : QString("%1:%2").arg(note.voice_name, note.words));
    }
  };
  add_notes(chord.pitched_notes);
  add_notes(chord.unpitched_notes);
  return parts.join(" ");
}

auto describe(const QList<Chord>& timeline) -> QStringList {
  QStringList descriptions;
  for (const auto& row : timeline) {
    descriptions.push_back(describe(row));
  }
  return descriptions;
}

const QStringList FULL_TIMELINE = {"1 A:a0 B", "1 B", "1 A:a2", "* 1 B",
                                   "1 A:a5 D"};

auto get_switch_table(MainWindow& main_window) -> SwitchTable& {
  return main_window.window_body.table_with_heading.switch_table;
}

void set_beats(MainWindow& main_window, const int row_number,
               const Rational& beats) {
  auto& model = get_model(get_switch_table(main_window));
  QVERIFY(model.setData(model.index(row_number, BEATS_COLUMN),
                        QVariant::fromValue(beats), Qt::EditRole));
}

}  // namespace

void VoiceViewTests::init() {
  get_clipboard().clear();
  open_text(main_window, VOICE_SONG);
  QCOMPARE(describe(main_window.window_body.song.timeline), FULL_TIMELINE);
}

void VoiceViewTests::test_voice_rows() {
  auto& window_body = main_window.window_body;
  const auto& song = window_body.song;
  show_voice(main_window, VOICE_A);

  // B's chord merges into A's first, and after the modulation, the first
  // chord stays, though A has no notes in it
  QCOMPARE(describe(song.timeline),
           QStringList({"2 A:a0", "1 A:a2", "* 1", "1 A:a5"}));
  QCOMPARE(describe(get_full_timeline(song)), FULL_TIMELINE);
  QCOMPARE(window_body.table_with_heading.heading.text(),
           QString("Timeline for A"));

  // the status shows when the chord starts in the song
  auto& model = get_model(get_switch_table(main_window));
  QVERIFY(model.index(1, 0)
              .data(Qt::StatusTipRole)
              .toString()
              .contains("Start at 1200 ms"));

  show_voice(main_window, std::nullopt);
  QCOMPARE(describe(song.timeline), FULL_TIMELINE);
  QCOMPARE(window_body.table_with_heading.heading.text(), QString("Timeline"));
}

void VoiceViewTests::test_unpitched_voice_rows() {
  auto& window_body = main_window.window_body;
  auto& switch_table = get_switch_table(main_window);
  show_voice(main_window, VOICE_D);
  QCOMPARE(describe(window_body.song.timeline),
           QStringList({"3", "* 1", "1 D"}));

  // only unpitched notes are shown
  double_click_cell(switch_table, 2,
                    static_cast<int>(TimelineColumn::pitched_notes_column));
  QCOMPARE(switch_table.delegate.current_row_type, RowType::timeline_type);
  switch_to(main_window, RowType::unpitched_note_type, 2);
  QCOMPARE(get_model(switch_table).rowCount(), 1);
  maybe_switch_back_to_timeline(main_window, RowType::unpitched_note_type);
}

void VoiceViewTests::test_unchanged_merge() {
  const auto& full_timeline = main_window.window_body.song.timeline;
  for (const auto& voice_filter : {VOICE_A, VOICE_B, VOICE_D}) {
    QString error_message;
    const auto maybe_merged = merge_voice_timeline(
        full_timeline, make_voice_timeline(full_timeline, voice_filter),
        voice_filter, error_message);
    QVERIFY(maybe_merged.has_value());
    QCOMPARE(*maybe_merged, full_timeline);
  }
}

void VoiceViewTests::test_notes_show_only_voice() {
  auto& switch_table = get_switch_table(main_window);
  show_voice(main_window, VOICE_A);
  switch_to(main_window, RowType::pitched_note_type, 0);
  auto& model = get_model(switch_table);
  QCOMPARE(model.rowCount(), 1);

  // editing the note edits A's note in the song
  QVERIFY(model.setData(
      model.index(0, static_cast<int>(PitchedNoteColumn::words_column)),
      "edited", Qt::EditRole));
  QCOMPARE(describe(get_full_timeline(main_window.window_body.song)).at(0),
           QString("1 A:edited B"));
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

// changing a chord's beats moves the voice's later chords, but not other
// voices'
void VoiceViewTests::test_ripple_moves_later_chords() {
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_A);
  set_beats(main_window, 0, Rational(1));

  // A's second note now starts with B's second note
  QCOMPARE(describe(get_full_timeline(song)),
           QStringList({"1 A:a0 B", "2 B A:a2", "* 1 B", "1 A:a5 D"}));
  QCOMPARE(describe(song.timeline),
           QStringList({"1 A:a0", "2 A:a2", "* 1", "1 A:a5"}));

  main_window.window_body.undo_stack.undo();
  QCOMPARE(describe(get_full_timeline(song)), FULL_TIMELINE);
}

// a note starting when no chord does splits the chord it starts in
void VoiceViewTests::test_new_onset_splits_chord() {
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_A);
  set_beats(main_window, 0, Rational(1, 2));
  QCOMPARE(describe(get_full_timeline(song)),
           QStringList({"1/2 A:a0 B", "1/2 A:a2", "2 B", "* 1 B", "1 A:a5 D"}));
}

// a chord left with no notes merges into the one before it
void VoiceViewTests::test_chord_without_voice_notes_merges() {
  auto& window_body = main_window.window_body;
  const auto& song = window_body.song;
  show_voice(main_window, VOICE_A);
  switch_to(main_window, RowType::pitched_note_type, 1);
  select_cell(get_switch_table(main_window), 0, 0);
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();

  QCOMPARE(describe(get_full_timeline(song)),
           QStringList({"1 A:a0 B", "2 B", "* 1 B", "1 A:a5 D"}));
  QCOMPARE(describe(song.timeline), QStringList({"3 A:a0", "* 1", "1 A:a5"}));
  QCOMPARE(get_switch_table(main_window).delegate.current_row_type,
           RowType::timeline_type);

  window_body.undo_stack.undo();
  QCOMPARE(describe(get_full_timeline(song)), FULL_TIMELINE);
  // undoing shows the notes that came back
  QCOMPARE(get_switch_table(main_window).delegate.current_row_type,
           RowType::pitched_note_type);
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

// a new chord starts one of the voice's notes, so it doesn't merge away
void VoiceViewTests::test_insert_starts_voice_note() {
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_A);
  select_cell(get_switch_table(main_window), 2, 0);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_after_action.trigger();

  // after the last modulation, the song gets longer instead
  QCOMPARE(
      describe(get_full_timeline(song)),
      QStringList({"1 A:a0 B", "1 B", "1 A:a2", "* 1 B", "1 A D", "1 A:a5"}));
}

void VoiceViewTests::test_past_modulation_rejected() {
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_A);
  close_message_later(main_window, waiting_for_message,
                      "Chords can't start at or after the next modulation "
                      "while viewing one voice");
  auto& model = get_model(get_switch_table(main_window));
  QVERIFY(model.setData(model.index(0, BEATS_COLUMN),
                        QVariant::fromValue(Rational(3)), Qt::EditRole));
  QVERIFY(!waiting_for_message);
  QCOMPARE(describe(get_full_timeline(song)), FULL_TIMELINE);
  QVERIFY(!main_window.window_body.undo_stack.canUndo());
}

void VoiceViewTests::test_modulations_read_only() {
  auto& window_body = main_window.window_body;
  auto& switch_table = get_switch_table(main_window);
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  show_voice(main_window, VOICE_A);
  select_cell(switch_table, 2, 0);

  auto& model = get_model(switch_table);
  const auto interval_index =
      model.index(2, static_cast<int>(TimelineColumn::interval_column));
  QVERIFY(!(interval_index.flags() & Qt::ItemIsEditable));
  QVERIFY(!model.setData(interval_index,
                         QVariant::fromValue(Interval(Rational(2))),
                         Qt::EditRole));
  // chords that don't modulate can't start to, either
  QVERIFY(!(model.index(0, static_cast<int>(TimelineColumn::interval_column))
                .flags() &
            Qt::ItemIsEditable));
  QVERIFY(!edit_menu.modulate_action.isEnabled());
  QVERIFY(!edit_menu.remove_modulations_action.isEnabled());

  get_selection_model(switch_table).select(interval_index, SELECT_AND_CLEAR);
  close_message_later(main_window, waiting_for_message,
                      "Modulations can't be changed while viewing one voice");
  window_body.controls_column.octave_row.plus_button.click();
  QVERIFY(!waiting_for_message);
  QCOMPARE(describe(get_full_timeline(window_body.song)), FULL_TIMELINE);
}

// with keep later timing, changing a chord's beats takes the difference from
// the next chord
void VoiceViewTests::test_keep_later_timing() {
  auto& keep_later_timing_action =
      main_window.song_menu_bar.edit_menu.keep_later_timing_action;
  const auto& song = main_window.window_body.song;

  keep_later_timing_action.setChecked(true);
  set_beats(main_window, 0, Rational(1, 2));
  QCOMPARE(describe(song.timeline).mid(0, 3),
           QStringList({"1/2 A:a0 B", "3/2 B", "1 A:a2"}));

  // the next chord doesn't have enough time to give
  close_message_later(main_window, waiting_for_message,
                      "There isn't enough time in the next chord to keep the "
                      "later timing");
  auto& model = get_model(get_switch_table(main_window));
  QVERIFY(model.setData(model.index(0, BEATS_COLUMN),
                        QVariant::fromValue(Rational(2)), Qt::EditRole));
  QVERIFY(!waiting_for_message);

  keep_later_timing_action.setChecked(false);
  set_beats(main_window, 0, Rational(1));
  QCOMPARE(describe(song.timeline).mid(0, 3),
           QStringList({"1 A:a0 B", "3/2 B", "1 A:a2"}));
}

void VoiceViewTests::test_keep_later_timing_voice() {
  auto& keep_later_timing_action =
      main_window.song_menu_bar.edit_menu.keep_later_timing_action;
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_B);
  QCOMPARE(describe(song.timeline), QStringList({"1 B", "2 B", "* 2 B"}));

  // B's first chord gets shorter, so its second starts earlier, but ends at
  // the same time
  keep_later_timing_action.setChecked(true);
  set_beats(main_window, 0, Rational(1, 2));
  keep_later_timing_action.setChecked(false);
  QCOMPARE(describe(song.timeline), QStringList({"1/2 B", "5/2 B", "* 2 B"}));
  QCOMPARE(describe(get_full_timeline(song)),
           QStringList({"1/2 A:a0 B", "3/2 B", "1 A:a2", "* 1 B", "1 A:a5 D"}));
}

// undoing goes back to the view the edit was made in
void VoiceViewTests::test_undo_returns_to_view() {
  auto& window_body = main_window.window_body;
  const auto& song = window_body.song;
  show_voice(main_window, VOICE_A);
  set_beats(main_window, 0, Rational(1));
  show_voice(main_window, std::nullopt);

  window_body.undo_stack.undo();
  QCOMPARE(song.voice_filter, std::optional(VOICE_A));
  QCOMPARE(describe(get_full_timeline(song)), FULL_TIMELINE);

  show_voice(main_window, VOICE_B);
  window_body.undo_stack.redo();
  QCOMPARE(song.voice_filter, std::optional(VOICE_A));
  QCOMPARE(describe(song.timeline),
           QStringList({"1 A:a0", "2 A:a2", "* 1", "1 A:a5"}));
}

// saving and exporting use every voice
void VoiceViewTests::test_save_while_viewing() {
  auto& window_body = main_window.window_body;
  show_voice(main_window, VOICE_A);
  const QTemporaryDir temporary_folder;
  const auto file_path = temporary_folder.filePath("voice.justly");
  save_as_file(window_body, file_path);
  QVERIFY(open_file(main_window, file_path));
  QVERIFY(!window_body.song.voice_filter.has_value());
  QCOMPARE(describe(window_body.song.timeline), FULL_TIMELINE);
  QCOMPARE(describe(get_full_song(window_body.song).timeline), FULL_TIMELINE);
}

void VoiceViewTests::test_rename_viewed_voice() {
  auto& window_body = main_window.window_body;
  const auto& song = window_body.song;
  show_voice(main_window, VOICE_A);
  switch_to(main_window, RowType::pitched_voice_type, -1);
  auto& model = get_model(get_switch_table(main_window));
  QVERIFY(model.setData(
      model.index(0, static_cast<int>(PitchedVoiceColumn::name_column)), "Alto",
      Qt::EditRole));
  QCOMPARE(song.voice_filter, std::optional(VoiceFilter{.is_pitched = true,
                                                        .voice_name = "Alto"}));
  QCOMPARE(describe(song.timeline),
           QStringList({"2 Alto:a0", "1 Alto:a2", "* 1", "1 Alto:a5"}));

  window_body.undo_stack.undo();
  QCOMPARE(song.voice_filter, std::optional(VOICE_A));
  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);
}

// removing the voice being viewed shows every voice
void VoiceViewTests::test_remove_viewed_voice() {
  const auto& song = main_window.window_body.song;
  show_voice(main_window, VOICE_A);
  switch_to(main_window, RowType::pitched_voice_type, -1);
  select_cell(get_switch_table(main_window), 0, 0);
  close_message_later(main_window, waiting_for_message,
                      "Reassigning 3 pitched note voices to the first "
                      "remaining voice \"B\"");
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();
  QVERIFY(!waiting_for_message);
  QVERIFY(!song.voice_filter.has_value());
  QCOMPARE(describe(song.timeline),
           QStringList({"1 B:a0 B", "1 B", "1 B:a2", "* 1 B", "1 B:a5 D"}));
  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);
}

void VoiceViewTests::test_voice_menu() {
  auto& voice_menu = main_window.song_menu_bar.view_menu.voice_menu;
  const auto& song = main_window.window_body.song;
  emit voice_menu.aboutToShow();

  QStringList names;
  QAction* d_action_pointer = nullptr;
  for (auto* const action_pointer : voice_menu.actions()) {
    if (action_pointer->isSeparator()) {
      names.push_back("|");
      continue;
    }
    names.push_back(action_pointer->text());
    if (action_pointer->text() == "D") {
      d_action_pointer = action_pointer;
    }
  }
  QCOMPARE(names, QStringList({"&All voices", "|", "A", "B", "|", "D"}));
  QVERIFY(voice_menu.actions().at(0)->isChecked());

  get_reference(d_action_pointer).trigger();
  QCOMPARE(song.voice_filter, std::optional(VOICE_D));
  emit voice_menu.aboutToShow();
  QVERIFY(!voice_menu.actions().at(0)->isChecked());
  QVERIFY(voice_menu.actions().last()->isChecked());
}

QTEST_MAIN(VoiceViewTests)
