#include "TimelineTests.hpp"

#include <QtCore/QTemporaryDir>
#include <QtGui/QUndoStack>
#include <QtWidgets/QPushButton>

#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "song/Song.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/IntervalRow.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

// in test_song.justly, chord 0 doesn't modulate, and chord 1 modulates with
// every field set

namespace {

const auto INTERVAL_COLUMN = static_cast<int>(TimelineColumn::interval_column);
const auto WORDS_COLUMN = static_cast<int>(TimelineColumn::words_column);
const auto VELOCITY_RATIO_COLUMN =
    static_cast<int>(TimelineColumn::velocity_ratio_column);

void select_chords(QAbstractItemView& table, const int first_chord_number,
                   const int last_chord_number, const int left_column,
                   const int right_column) {
  auto& model = get_model(table);
  get_selection_model(table).select(
      QItemSelection(model.index(first_chord_number, left_column),
                     model.index(last_chord_number, right_column)),
      SELECT_AND_CLEAR);
}

// the cell's text, e.g. "3/5o1"
auto get_text(QAbstractItemView& table, const int chord_number,
              const int column) -> QString {
  return get_model(table).index(chord_number, column).data().toString();
}

}  // namespace

// a chord modulates if any modulation field isn't its default, words
// included
void TimelineTests::test_modulates() {
  QVERIFY(!modulates(main_window.window_body.song.timeline.at(0)));
  QVERIFY(modulates(main_window.window_body.song.timeline.at(1)));

  Chord chord;
  chord.modulation.words = "measure 2";
  QVERIFY(modulates(chord));
  chord.modulation.words.clear();
  QVERIFY(!modulates(chord));
  chord.modulation.tempo_ratio = Rational(2);
  QVERIFY(modulates(chord));
}

void TimelineTests::test_set_cell_modulates() {
  auto& window_body = main_window.window_body;
  const auto& timeline = window_body.song.timeline;
  auto& model = get_model(window_body.table_with_heading.switch_table);
  QVERIFY(model.setData(model.index(0, INTERVAL_COLUMN),
                        QVariant::fromValue(Interval(Rational(3, 2))),
                        Qt::EditRole));
  QVERIFY(modulates(timeline.at(0)));
  QCOMPARE(timeline.at(0).modulation.interval, Interval(Rational(3, 2)));

  window_body.undo_stack.undo();
  QVERIFY(!modulates(timeline.at(0)));
}

// deleting a modulation's cells resets them, so the chord stops modulating
void TimelineTests::test_delete_cells_stops_modulating() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  const auto old_modulation = timeline.at(1).modulation;

  select_chords(switch_table, 1, 1, INTERVAL_COLUMN, WORDS_COLUMN);
  main_window.song_menu_bar.edit_menu.delete_cells_action.trigger();
  QVERIFY(!modulates(timeline.at(1)));
  QVERIFY(!timeline.at(1).pitched_notes.empty());

  window_body.undo_stack.undo();
  QCOMPARE(timeline.at(1).modulation, old_modulation);
}

// the interval buttons change every selected chord's interval
void TimelineTests::test_interval_button() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& model = get_model(switch_table);

  select_chords(switch_table, 0, 1, INTERVAL_COLUMN, INTERVAL_COLUMN);
  window_body.controls_column.octave_row.plus_button.click();
  QCOMPARE(model.index(0, INTERVAL_COLUMN).data().toString(), QString("o1"));
  QCOMPARE(model.index(1, INTERVAL_COLUMN).data().toString(), QString("3o1"));

  window_body.undo_stack.undo();
  QCOMPARE(model.index(0, INTERVAL_COLUMN).data().toString(), QString(""));
  QCOMPARE(model.index(1, INTERVAL_COLUMN).data().toString(), QString("3"));
}

// only modulations that aren't their defaults are saved, and they load back
void TimelineTests::test_save_modulations() {
  auto& window_body = main_window.window_body;
  const auto old_timeline = window_body.song.timeline;

  const QTemporaryDir temporary_folder;
  const auto file_path = temporary_folder.filePath("modulations.justly");
  save_as_file(window_body, file_path);
  QVERIFY(!get_file_text(file_path).contains("<modulation/>"));
  QVERIFY(open_file(main_window, file_path));
  QCOMPARE(window_body.song.timeline, old_timeline);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void TimelineTests::test_grouped_header() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  const auto& header = switch_table.grouped_header;
  QCOMPARE(header.group_label, QString("Modulation"));
  QCOMPARE(header.first_grouped_column, INTERVAL_COLUMN);
  QCOMPARE(header.last_grouped_column, WORDS_COLUMN);

  switch_to(main_window, RowType::pitched_note_type, 1);
  QCOMPARE(header.first_grouped_column, -1);
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
  QCOMPARE(header.first_grouped_column, INTERVAL_COLUMN);
}

// with keep later modulation, changing a chord's modulation changes the next
// chord's the opposite way, so the chords after it keep their key
void TimelineTests::test_keep_later_modulation_edit() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& keep_later_modulation_action =
      main_window.song_menu_bar.edit_menu.keep_later_modulation_action;
  auto& model = get_model(switch_table);

  keep_later_modulation_action.setChecked(true);
  // 3 to 3/2, so the next chord's /5 doubles
  QVERIFY(model.setData(model.index(1, INTERVAL_COLUMN),
                        QVariant::fromValue(Interval(Rational(3, 2))),
                        Qt::EditRole));
  keep_later_modulation_action.setChecked(false);
  QCOMPARE(get_text(switch_table, 1, INTERVAL_COLUMN), QString("3o-1"));
  QCOMPARE(get_text(switch_table, 2, INTERVAL_COLUMN), QString("/5o1"));
  QCOMPARE(get_text(switch_table, 2, VELOCITY_RATIO_COLUMN), QString("/5"));

  // later keys don't change
  const auto& song = window_body.song;
  QCOMPARE(get_play_state_at_row(song, 2).current_key, 220 * 3.0 / 5);

  window_body.undo_stack.undo();
  QCOMPARE(get_text(switch_table, 1, INTERVAL_COLUMN), QString("3"));
  QCOMPARE(get_text(switch_table, 2, INTERVAL_COLUMN), QString("/5"));
}

// removing a chord that modulates moves its modulation to the next chord
void TimelineTests::test_keep_later_modulation_remove() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto old_key = get_play_state_at_row(window_body.song, 2).current_key;

  edit_menu.keep_later_modulation_action.setChecked(true);
  select_cell(switch_table, 1, 0);
  edit_menu.remove_rows_action.trigger();
  edit_menu.keep_later_modulation_action.setChecked(false);

  // the old chord 2, with chord 1's modulation as well as its own
  QCOMPARE(get_text(switch_table, 1, INTERVAL_COLUMN), QString("3/5"));
  QCOMPARE(get_text(switch_table, 1, VELOCITY_RATIO_COLUMN), QString("3/5"));
  QCOMPARE(get_play_state_at_row(window_body.song, 1).current_key, old_key);

  window_body.undo_stack.undo();
  QCOMPARE(get_text(switch_table, 2, INTERVAL_COLUMN), QString("/5"));
}

// inserting chords that modulate takes their modulation back out of the
// chord after them
void TimelineTests::test_keep_later_modulation_paste_insert() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;

  select_chords(switch_table, 1, 1, INTERVAL_COLUMN, WORDS_COLUMN);
  edit_menu.copy_action.trigger();
  edit_menu.keep_later_modulation_action.setChecked(true);
  select_cell(switch_table, 0, 0);
  edit_menu.paste_menu.paste_after_action.trigger();
  edit_menu.keep_later_modulation_action.setChecked(false);

  QCOMPARE(get_text(switch_table, 1, INTERVAL_COLUMN), QString("3"));
  // the old chord 1 no longer changes the key, velocity, or tempo, but keeps
  // its words
  QCOMPARE(get_text(switch_table, 2, INTERVAL_COLUMN), QString(""));
  QCOMPARE(get_text(switch_table, 2, VELOCITY_RATIO_COLUMN), QString(""));
  QCOMPARE(get_text(switch_table, 2, WORDS_COLUMN), QString("1"));

  window_body.undo_stack.undo();
  QCOMPARE(get_text(switch_table, 1, INTERVAL_COLUMN), QString("3"));
}

void TimelineTests::test_keep_later_modulation_out_of_range() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& keep_later_modulation_action =
      main_window.song_menu_bar.edit_menu.keep_later_modulation_action;
  auto& model = get_model(switch_table);

  // chord 1's 3 would have to become 3 * 997
  keep_later_modulation_action.setChecked(true);
  close_message_later(main_window, waiting_for_message,
                      "The next chord's modulation would be too large or too "
                      "fine to keep the later modulation");
  QVERIFY(model.setData(model.index(0, INTERVAL_COLUMN),
                        QVariant::fromValue(Interval(Rational(1, 997))),
                        Qt::EditRole));
  keep_later_modulation_action.setChecked(false);
  QVERIFY(!waiting_for_message);
  QCOMPARE(get_text(switch_table, 0, INTERVAL_COLUMN), QString(""));
  QVERIFY(!window_body.undo_stack.canUndo());
}

QTEST_MAIN(TimelineTests)
