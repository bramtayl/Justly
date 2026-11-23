#include "PasteTests.hpp"

#include <QtCore/QMimeData>
#include <QtGui/QClipboard>
#include <QtGui/QUndoStack>

#include "menus/SongMenuBar.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

void PasteTests::test_insert_after_data() { add_tables(); }

void PasteTests::test_insert_after() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);

  const auto old_row_count = model.rowCount();

  select_cell(switch_table, 0, 0);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_after_action.trigger();

  QCOMPARE(model.rowCount(), old_row_count + 1);
  undo_stack.undo();
  QCOMPARE(model.rowCount(), old_row_count);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_insert_into_data() { add_tables(); }

void PasteTests::test_insert_into() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);

  const auto old_row_count = model.rowCount();
  select_cell(switch_table, 0, 0);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_into_start_action
      .trigger();

  QCOMPARE(model.rowCount(), old_row_count + 1);
  undo_stack.undo();
  QCOMPARE(model.rowCount(), old_row_count);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_paste_after_data() { add_cells(); }

void PasteTests::test_paste_after() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  select_cell(switch_table, row_number, column_number);
  edit_menu.copy_action.trigger();

  const auto number_of_rows = model.rowCount();
  edit_menu.paste_menu.paste_after_action.trigger();
  QCOMPARE(model.rowCount(), number_of_rows + 1);
  undo_stack.undo();
  QCOMPARE(model.rowCount(), number_of_rows);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_paste_error_data() {
  add_table_columns();
  QTest::addColumn<QString>("copied");
  QTest::addColumn<QString>("mime_type");
  QTest::addColumn<QString>("error_message");
  QTest::newRow("timeline empty clipboard")
      << RowType::timeline_type << -1 << "" << "" << "Nothing to paste!";
  QTest::newRow("pitched note empty clipboard")
      << RowType::pitched_note_type << 3 << "" << "" << "Nothing to paste!";
  QTest::newRow("unpitched note empty clipboard")
      << RowType::unpitched_note_type << 3 << "" << "" << "Nothing to paste!";
  QTest::newRow("timeline not a mime")
      << RowType::timeline_type << -1 << "" << "not a mime"
      << "Cannot paste not a mime as timeline cells";
  QTest::newRow("timeline pitched notes mime")
      << RowType::timeline_type << -1 << "" << get_cells_mime<PitchedNote>()
      << "Cannot paste pitched notes cells as timeline cells";
  QTest::newRow("timeline pitched voice mime")
      << RowType::timeline_type << -1 << "" << get_cells_mime<PitchedVoice>()
      << "Cannot paste pitched voices cells as timeline cells";
  QTest::newRow("timeline not xml")
      << RowType::timeline_type << -1 << "[" << get_cells_mime<TimelineRow>()
      << "Invalid XML";
  QTest::newRow("timeline not Justly")
      << RowType::timeline_type << -1 << "<song/>"
      << get_cells_mime<TimelineRow>() << "Invalid clipboard";
  QTest::newRow("timeline column out of range")
      << RowType::timeline_type << -1
      << "<clipboard><left_column>7</left_column><right_column>7</"
         "right_column><rows><chord/></rows></clipboard>"
      << get_cells_mime<TimelineRow>() << "Invalid clipboard";
  QTest::newRow("timeline fractional column")
      << RowType::timeline_type << -1
      << "<clipboard><left_column>0.5</left_column><right_column>1</"
         "right_column><rows><chord/></rows></clipboard>"
      << get_cells_mime<TimelineRow>() << "Invalid clipboard";
  QTest::newRow("timeline columns backward")
      << RowType::timeline_type << -1
      << "<clipboard><left_column>3</left_column><right_column>2</"
         "right_column><rows><chord/></rows></clipboard>"
      << get_cells_mime<TimelineRow>() << "Invalid clipboard";
  QTest::newRow("pitched note not a mime")
      << RowType::pitched_note_type << 3 << "" << "not a mime"
      << "Cannot paste not a mime as pitched notes cells";
  QTest::newRow("pitched note timeline mime")
      << RowType::pitched_note_type << 3 << "" << get_cells_mime<TimelineRow>()
      << "Cannot paste timeline cells as pitched notes cells";
  QTest::newRow("pitched note pitched voice mime")
      << RowType::pitched_note_type << 3 << "" << get_cells_mime<PitchedVoice>()
      << "Cannot paste pitched voices cells as pitched notes cells";
  QTest::newRow("pitched note not xml")
      << RowType::pitched_note_type << 3 << "<" << get_cells_mime<PitchedNote>()
      << "Invalid XML";
  QTest::newRow("pitched note not Justly")
      << RowType::pitched_note_type << 3 << "<song/>"
      << get_cells_mime<PitchedNote>() << "Invalid clipboard";
  QTest::newRow("unpitched note not a mime")
      << RowType::unpitched_note_type << 3 << "" << "not a mime"
      << "Cannot paste not a mime as unpitched notes cells";
  QTest::newRow("unpitched note timeline mime")
      << RowType::unpitched_note_type << 3 << ""
      << get_cells_mime<TimelineRow>()
      << "Cannot paste timeline cells as unpitched notes cells";
  QTest::newRow("unpitched note unpitched voice mime")
      << RowType::unpitched_note_type << 3 << ""
      << get_cells_mime<UnpitchedVoice>()
      << "Cannot paste unpitched voices cells as unpitched notes cells";
  QTest::newRow("unpitched note not xml")
      << RowType::unpitched_note_type << 3 << "<"
      << get_cells_mime<UnpitchedNote>() << "Invalid XML";
  QTest::newRow("unpitched note not Justly")
      << RowType::unpitched_note_type << 3 << "<song/>"
      << get_cells_mime<UnpitchedNote>() << "Invalid clipboard";
  QTest::newRow("unpitched note column out of range")
      << RowType::unpitched_note_type << 3
      << "<clipboard><left_column>4</left_column><right_column>4</"
         "right_column><rows><unpitched_note/></rows></clipboard>"
      << get_cells_mime<UnpitchedNote>() << "Invalid clipboard";
}

void PasteTests::test_paste_error() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const QString, copied);
  QFETCH(const QString, mime_type);
  QFETCH(const QString, error_message);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);

  auto& new_data =
      get_reference(new QMimeData);  // NOLINT(cppcoreguidelines-owning-memory)

  // an empty mime type leaves the mime data with no formats at all
  if (!mime_type.isEmpty()) {
    new_data.setData(mime_type, copied.toStdString().c_str());
  }

  auto& clipboard = get_reference(QGuiApplication::clipboard());
  clipboard.setMimeData(&new_data);

  select_cell(switch_table, 0, 0);
  close_message_later(main_window, waiting_for_message, error_message);
  main_window.song_menu_bar.edit_menu.paste_menu.paste_over_action.trigger();

  maybe_switch_back_to_timeline(main_window, row_type);
}

// inserting pasted rows rejects the same clipboards that pasting over does,
// without inserting anything
void PasteTests::test_paste_after_error_data() { test_paste_error_data(); }

void PasteTests::test_paste_after_error() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const QString, copied);
  QFETCH(const QString, mime_type);
  QFETCH(const QString, error_message);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  const auto old_row_count = get_model(switch_table).rowCount(QModelIndex());

  auto& new_data =
      get_reference(new QMimeData);  // NOLINT(cppcoreguidelines-owning-memory)
  if (!mime_type.isEmpty()) {
    new_data.setData(mime_type, copied.toStdString().c_str());
  }
  get_clipboard().setMimeData(&new_data);

  select_cell(switch_table, 0, 0);
  close_message_later(main_window, waiting_for_message, error_message);
  main_window.song_menu_bar.edit_menu.paste_menu.paste_after_action.trigger();
  QCOMPARE(get_model(switch_table).rowCount(QModelIndex()), old_row_count);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_paste_into_data() { add_cells(); }

void PasteTests::test_paste_into() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);

  select_cell(switch_table, row_number, column_number);
  edit_menu.copy_action.trigger();

  const auto number_of_rows = model.rowCount();
  edit_menu.paste_menu.paste_into_start_action.trigger();
  QCOMPARE(model.rowCount(), number_of_rows + 1);
  undo_stack.undo();
  QCOMPARE(model.rowCount(), number_of_rows);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_remove_row_data() { add_tables(); }

void PasteTests::test_remove_row() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);

  const auto old_row_count = model.rowCount();

  select_cell(switch_table, 0, 0);
  // removing voice 0 reassigns the fixture's notes that use it, warning
  // about how many were reassigned
  if (row_type == RowType::pitched_voice_type) {
    close_message_later(
        main_window, waiting_for_message,
        "Reassigning 7 pitched note voices to the first remaining voice "
        "\"Guitar\"");
  } else if (row_type == RowType::unpitched_voice_type) {
    close_message_later(
        main_window, waiting_for_message,
        "Reassigning 2 unpitched note voices to the first remaining voice "
        "\"Room Kit\"");
  }
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();

  QCOMPARE(model.rowCount(), old_row_count - 1);
  undo_stack.undo();
  QCOMPARE(model.rowCount(), old_row_count);

  // undoing a row removal should select the restored row across every
  // column, not leave the selection empty
  const auto& restored_range = get_selected_range(switch_table);
  QCOMPARE(restored_range.top(), 0);
  QCOMPARE(restored_range.bottom(), 0);
  QCOMPARE(restored_range.left(), 0);
  QCOMPARE(restored_range.right(), model.columnCount() - 1);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PasteTests::test_remove_rows_inside_selection_data() { add_tables(); }

// removing rows strictly inside a selected range makes Qt split it in two
// and emit selectionChanged, which would trip every get_selected_range caller
// (e.g. update_piano_roll_selection); RowsModel::remove_rows clears the
// selection first so it's only ever empty or a single range
void PasteTests::test_remove_rows_inside_selection() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  auto& selection_model = get_selection_model(switch_table);

  const auto old_row_count = model.rowCount();

  // inserts a new row 1
  select_cell(switch_table, 0, 0);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_after_action.trigger();
  QCOMPARE(model.rowCount(), old_row_count + 1);

  // surround the new row, so undoing the insert removes it from the middle
  selection_model.select(QItemSelection(model.index(0, 0), model.index(2, 0)),
                         SELECT_AND_CLEAR);

  auto most_ranges = 0;
  const QObject receiver;
  QObject::connect(&selection_model, &QItemSelectionModel::selectionChanged,
                   &receiver, [&selection_model, &most_ranges]() -> auto {
                     most_ranges = std::max(
                         most_ranges,
                         static_cast<int>(selection_model.selection().size()));
                   });

  undo_stack.undo();
  QCOMPARE(model.rowCount(), old_row_count);

  QCOMPARE(most_ranges, 0);
  QVERIFY(selection_model.selection().empty());

  maybe_switch_back_to_timeline(main_window, row_type);
}

QTEST_MAIN(PasteTests)
