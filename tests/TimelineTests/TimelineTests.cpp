#include "TimelineTests.hpp"

#include <QtGui/QUndoStack>
#include <QtWidgets/QPushButton>

#include "column_numbers/TimelineColumn.hpp"
#include "menus/SongMenuBar.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/IntervalRow.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

// in test_song.justly, row 0 is an empty chord, row 1 is an empty
// modulation, row 2 is a modulation with every field set, and row 3 is the
// chord with notes

namespace {

void select_whole_rows(QAbstractItemView& table, const int first_row_number,
                       const int last_row_number) {
  auto& model = get_model(table);
  get_selection_model(table).select(
      QItemSelection(model.index(first_row_number, 0),
                     model.index(last_row_number,
                                 TimelineRow::get_number_of_columns() - 1)),
      SELECT_AND_CLEAR);
}

}  // namespace

void TimelineTests::test_insert_modulation() {
  auto& window_body = main_window.window_body;
  const auto& timeline = window_body.song.timeline;
  auto& insert_menu = main_window.song_menu_bar.edit_menu.insert_menu;
  auto& undo_stack = window_body.undo_stack;
  const auto old_size = timeline.size();

  select_cell(window_body.table_with_heading.switch_table, 0, 0);
  insert_menu.insert_modulation_after_action.trigger();
  QCOMPARE(timeline.size(), old_size + 1);
  QVERIFY(is_chord(timeline.at(0)));
  QVERIFY(!is_chord(timeline.at(1)));
  undo_stack.undo();
  QCOMPARE(timeline.size(), old_size);

  insert_menu.insert_modulation_into_start_action.trigger();
  QCOMPARE(timeline.size(), old_size + 1);
  QVERIFY(!is_chord(timeline.at(0)));
  undo_stack.undo();
  QCOMPARE(timeline.size(), old_size);
  QVERIFY(is_chord(timeline.at(0)));
}

// notes and voices have no modulations
void TimelineTests::test_insert_modulation_only_in_timeline() {
  auto& insert_menu = main_window.song_menu_bar.edit_menu.insert_menu;
  select_cell(main_window.window_body.table_with_heading.switch_table, 0, 0);
  QVERIFY(insert_menu.insert_modulation_after_action.isEnabled());
  QVERIFY(insert_menu.insert_modulation_into_start_action.isEnabled());

  switch_to(main_window, RowType::pitched_note_type, 3);
  select_cell(main_window.window_body.table_with_heading.switch_table, 0, 0);
  QVERIFY(!insert_menu.insert_modulation_after_action.isEnabled());
  QVERIFY(!insert_menu.insert_modulation_into_start_action.isEnabled());
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);

  switch_to(main_window, RowType::pitched_voice_type, -1);
  QVERIFY(!insert_menu.insert_modulation_into_start_action.isEnabled());
  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);
}

void TimelineTests::test_paste_over_other_kind_data() {
  QTest::addColumn<int>("copied_row_number");
  QTest::addColumn<int>("pasted_row_number");

  QTest::newRow("modulation over chord") << 2 << 3;
  QTest::newRow("chord over modulation") << 3 << 2;
}

// pasting a row over a row of the other kind replaces it, and undoing
// restores the original row
void TimelineTests::test_paste_over_other_kind() {
  QFETCH(const int, copied_row_number);
  QFETCH(const int, pasted_row_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto copied_is_chord = is_chord(timeline.at(copied_row_number));
  QCOMPARE_NE(is_chord(timeline.at(pasted_row_number)), copied_is_chord);

  auto& model = get_model(switch_table);
  QList<QVariant> copied_data;
  QList<QVariant> original_data;
  for (auto column_number = 0;
       column_number < TimelineRow::get_number_of_columns(); ++column_number) {
    copied_data.push_back(model.index(copied_row_number, column_number).data());
    original_data.push_back(
        model.index(pasted_row_number, column_number).data());
  }

  select_whole_rows(switch_table, copied_row_number, copied_row_number);
  edit_menu.copy_action.trigger();
  select_whole_rows(switch_table, pasted_row_number, pasted_row_number);
  edit_menu.paste_menu.paste_over_action.trigger();

  QCOMPARE(is_chord(timeline.at(pasted_row_number)), copied_is_chord);
  for (auto column_number = 0;
       column_number < TimelineRow::get_number_of_columns(); ++column_number) {
    QCOMPARE(model.index(pasted_row_number, column_number).data(),
             copied_data.at(column_number));
  }

  window_body.undo_stack.undo();
  QCOMPARE(is_chord(timeline.at(pasted_row_number)), !copied_is_chord);
  for (auto column_number = 0;
       column_number < TimelineRow::get_number_of_columns(); ++column_number) {
    QCOMPARE(model.index(pasted_row_number, column_number).data(),
             original_data.at(column_number));
  }
}

// deleting a modulation's cells empties it, but leaves it a modulation
void TimelineTests::test_delete_modulation_cells() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& model = get_model(switch_table);
  const auto interval_index =
      model.index(2, static_cast<int>(TimelineColumn::interval_column));
  const auto old_interval = interval_index.data();

  select_whole_rows(switch_table, 0, 3);
  main_window.song_menu_bar.edit_menu.delete_cells_action.trigger();

  QVERIFY(is_chord(timeline.at(0)));
  QVERIFY(!is_chord(timeline.at(1)));
  QVERIFY(!is_chord(timeline.at(2)));
  QVERIFY(is_chord(timeline.at(3)));
  QCOMPARE(interval_index.data().toString(), "");
  QVERIFY(get_chord(timeline.at(3)).pitched_notes.empty());

  window_body.undo_stack.undo();
  QCOMPARE(interval_index.data(), old_interval);
  QVERIFY(!get_chord(timeline.at(3)).pitched_notes.empty());
}

// chords have no interval, so the interval buttons only change modulations
void TimelineTests::test_interval_button_skips_chords() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& timeline = window_body.song.timeline;
  auto& model = get_model(switch_table);
  const auto interval_column =
      static_cast<int>(TimelineColumn::interval_column);

  get_selection_model(switch_table)
      .select(QItemSelection(model.index(2, interval_column),
                             model.index(3, interval_column)),
              SELECT_AND_CLEAR);
  window_body.controls_column.octave_row.plus_button.click();

  QCOMPARE(model.index(2, interval_column).data().toString(), "3o1");
  QVERIFY(is_chord(timeline.at(3)));
  QCOMPARE(model.index(3, interval_column).data().toString(), "");

  window_body.undo_stack.undo();
  QCOMPARE(model.index(2, interval_column).data().toString(), "3");
}

// setting a cell a row's kind doesn't use, e.g. a chord's interval, does
// nothing
void TimelineTests::test_set_unused_cell_rejected() {
  auto& window_body = main_window.window_body;
  auto& model = get_model(window_body.table_with_heading.switch_table);
  const auto old_undo_count = window_body.undo_stack.count();

  QVERIFY(!model.setData(
      model.index(0, static_cast<int>(TimelineColumn::interval_column)),
      QVariant::fromValue(Interval(Rational(3, 2))), Qt::EditRole));
  QVERIFY(!model.setData(
      model.index(1, static_cast<int>(TimelineColumn::beats_column)),
      QVariant::fromValue(Rational(2)), Qt::EditRole));
  QCOMPARE(window_body.undo_stack.count(), old_undo_count);
  QVERIFY(is_chord(window_body.song.timeline.at(0)));
}

void TimelineTests::test_modulations_take_no_time() {
  const auto row_start_times =
      get_row_start_times(main_window.window_body.song);
  // chord 0 lasts a beat at 100 bpm, then the modulations start with chord 3
  QCOMPARE(row_start_times.at(0), 0.0);
  QCOMPARE(row_start_times.at(1), 600.0);
  QCOMPARE(row_start_times.at(2), 600.0);
  QCOMPARE(row_start_times.at(3), 600.0);
}

QTEST_MAIN(TimelineTests)
