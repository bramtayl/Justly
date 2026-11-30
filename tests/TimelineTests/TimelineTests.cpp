#include "TimelineTests.hpp"

#include <QtCore/QTemporaryDir>
#include <QtGui/QUndoStack>
#include <QtWidgets/QPushButton>

#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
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

void select_chords(QAbstractItemView& table, const int first_chord_number,
                   const int last_chord_number, const int left_column,
                   const int right_column) {
  auto& model = get_model(table);
  get_selection_model(table).select(
      QItemSelection(model.index(first_chord_number, left_column),
                     model.index(last_chord_number, right_column)),
      SELECT_AND_CLEAR);
}

}  // namespace

// a dash shows a chord doesn't modulate, and a blank, that it modulates by a
// default value
void TimelineTests::test_no_modulation_shown() {
  auto& model =
      get_model(main_window.window_body.table_with_heading.switch_table);
  for (auto column = INTERVAL_COLUMN; column <= WORDS_COLUMN; column++) {
    QCOMPARE(model.index(0, column).data().toString(), QString("—"));
  }
  QCOMPARE(model.index(1, INTERVAL_COLUMN).data().toString(), QString("3"));
  // the editor still starts from an unmodulated value
  QCOMPARE(model.index(0, INTERVAL_COLUMN).data(Qt::EditRole),
           QVariant::fromValue(Interval()));
}

void TimelineTests::test_modulate_and_remove() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto old_modulation = timeline.at(1).modulation;

  // modulating keeps modulations chords already have
  select_chords(switch_table, 0, 1, 0, 0);
  edit_menu.modulate_action.trigger();
  QCOMPARE(timeline.at(0).modulation, std::optional(Modulation()));
  QCOMPARE(timeline.at(1).modulation, old_modulation);
  QCOMPARE(get_model(switch_table).index(0, INTERVAL_COLUMN).data().toString(),
           QString(""));
  window_body.undo_stack.undo();
  QVERIFY(!timeline.at(0).modulation.has_value());

  select_chords(switch_table, 0, 1, 0, 0);
  edit_menu.remove_modulations_action.trigger();
  QVERIFY(!timeline.at(0).modulation.has_value());
  QVERIFY(!timeline.at(1).modulation.has_value());
  window_body.undo_stack.undo();
  QCOMPARE(timeline.at(1).modulation, old_modulation);
}

void TimelineTests::test_set_cell_adds_modulation() {
  auto& window_body = main_window.window_body;
  const auto& timeline = window_body.song.timeline;
  auto& model = get_model(window_body.table_with_heading.switch_table);
  QVERIFY(model.setData(model.index(0, INTERVAL_COLUMN),
                        QVariant::fromValue(Interval(Rational(3, 2))),
                        Qt::EditRole));
  QVERIFY(timeline.at(0).modulation.has_value());
  QCOMPARE(timeline.at(0).modulation->interval, Interval(Rational(3, 2)));
  QCOMPARE(timeline.at(0).modulation->words, QString());

  window_body.undo_stack.undo();
  QVERIFY(!timeline.at(0).modulation.has_value());
}

// pasting a chord's modulation cells over another chord's copies whether it
// modulates
void TimelineTests::test_paste_no_modulation_removes_it() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto old_modulation = timeline.at(1).modulation;

  select_chords(switch_table, 0, 0, INTERVAL_COLUMN, WORDS_COLUMN);
  edit_menu.copy_action.trigger();
  select_chords(switch_table, 1, 1, INTERVAL_COLUMN, WORDS_COLUMN);
  edit_menu.paste_menu.paste_over_action.trigger();
  QVERIFY(!timeline.at(1).modulation.has_value());

  window_body.undo_stack.undo();
  QCOMPARE(timeline.at(1).modulation, old_modulation);

  select_chords(switch_table, 1, 1, INTERVAL_COLUMN, WORDS_COLUMN);
  edit_menu.copy_action.trigger();
  select_chords(switch_table, 0, 0, INTERVAL_COLUMN, WORDS_COLUMN);
  edit_menu.paste_menu.paste_over_action.trigger();
  QCOMPARE(timeline.at(0).modulation, old_modulation);
  window_body.undo_stack.undo();
  QVERIFY(!timeline.at(0).modulation.has_value());
}

// deleting a modulation's cells resets the modulation, but doesn't remove it
void TimelineTests::test_delete_cells_keeps_modulation() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  const auto old_modulation = timeline.at(1).modulation;

  select_chords(switch_table, 0, 1, 0, Chord::get_number_of_columns() - 1);
  main_window.song_menu_bar.edit_menu.delete_cells_action.trigger();
  QVERIFY(!timeline.at(0).modulation.has_value());
  QCOMPARE(timeline.at(1).modulation, std::optional(Modulation()));
  QVERIFY(timeline.at(1).pitched_notes.empty());

  window_body.undo_stack.undo();
  QCOMPARE(timeline.at(1).modulation, old_modulation);
  QVERIFY(!timeline.at(1).pitched_notes.empty());
}

// the interval buttons only change chords that modulate
void TimelineTests::test_interval_button_skips_unmodulated() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& model = get_model(switch_table);

  select_chords(switch_table, 0, 1, INTERVAL_COLUMN, INTERVAL_COLUMN);
  window_body.controls_column.octave_row.plus_button.click();
  QVERIFY(!timeline.at(0).modulation.has_value());
  QCOMPARE(model.index(1, INTERVAL_COLUMN).data().toString(), QString("3o1"));

  window_body.undo_stack.undo();
  QCOMPARE(model.index(1, INTERVAL_COLUMN).data().toString(), QString("3"));
}

// a modulation with every field at its default is still saved
void TimelineTests::test_save_default_modulation() {
  auto& window_body = main_window.window_body;
  select_chords(window_body.table_with_heading.switch_table, 0, 0, 0, 0);
  main_window.song_menu_bar.edit_menu.modulate_action.trigger();

  const QTemporaryDir temporary_folder;
  const auto file_path = temporary_folder.filePath("modulated.justly");
  save_as_file(window_body, file_path);
  QVERIFY(open_file(main_window, file_path));
  QCOMPARE(window_body.song.timeline.at(0).modulation,
           std::optional(Modulation()));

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

void TimelineTests::test_modulation_actions_enabled() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  select_cell(switch_table, 0, 0);
  QVERIFY(edit_menu.modulate_action.isEnabled());
  QVERIFY(edit_menu.remove_modulations_action.isEnabled());

  switch_to(main_window, RowType::pitched_note_type, 1);
  select_cell(switch_table, 0, 0);
  QVERIFY(!edit_menu.modulate_action.isEnabled());
  QVERIFY(!edit_menu.remove_modulations_action.isEnabled());
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

QTEST_MAIN(TimelineTests)
