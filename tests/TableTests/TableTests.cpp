#include "TableTests.hpp"

#include <QtGui/QUndoStack>
#include <QtTest/QSignalSpy>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>

#include "cell_editors/RationalEditor.hpp"
#include "cell_editors/StringPicker.hpp"
#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/PitchedVoiceColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "column_numbers/UnpitchedNoteColumn.hpp"
#include "column_numbers/UnpitchedVoiceColumn.hpp"
#include "menus/SongMenuBar.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/SpinBoxes.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

void TableTests::test_column_count_data() {
  add_table_columns();
  QTest::addColumn<int>("number_of_columns");

  QTest::newRow("timeline") << RowType::timeline_type << -1
                         << static_cast<int>(TimelineColumn::number_of_columns);
  QTest::newRow("pitched note")
      << RowType::pitched_note_type << 0
      << static_cast<int>(PitchedNoteColumn::number_of_columns);
  QTest::newRow("unpitched note")
      << RowType::unpitched_note_type << 0
      << static_cast<int>(
             UnpitchedNoteColumn::number_of_unpitched_note_columns);
  QTest::newRow("pitched voice")
      << RowType::pitched_voice_type << -1
      << static_cast<int>(PitchedVoiceColumn::number_of_columns);
  QTest::newRow("unpitched voice")
      << RowType::unpitched_voice_type << -1
      << static_cast<int>(
             UnpitchedVoiceColumn::number_of_columns);
}

void TableTests::test_column_count() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, number_of_columns);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(get_model(switch_table).columnCount(), number_of_columns);
  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_column_header_data() {
  add_table_columns();
  QTest::addColumn<int>("column_number");
  QTest::addColumn<QString>("column_name");

  QTest::newRow("timeline interval")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::interval_column) << "Interval";
  QTest::newRow("timeline beats")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::beats_column) << "Beats";
  QTest::newRow("timeline velocity ratio")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::velocity_ratio_column)
      << "Velocity ratio";
  QTest::newRow("timeline tempo ratio")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::tempo_ratio_column) << "Tempo ratio";
  QTest::newRow("timeline words")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::words_column) << "Words";
  QTest::newRow("timeline pitched notes")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::pitched_notes_column)
      << "Pitched notes";
  QTest::newRow("timeline unpitched notes")
      << RowType::timeline_type << -1
      << static_cast<int>(TimelineColumn::unpitched_notes_column)
      << "Unpitched notes";
  QTest::newRow("pitched note voice")
      << RowType::pitched_note_type << 3
      << static_cast<int>(PitchedNoteColumn::voice_name_column) << "Voice";
  QTest::newRow("pitched note interval")
      << RowType::pitched_note_type << 3
      << static_cast<int>(PitchedNoteColumn::interval_column) << "Interval";
  QTest::newRow("pitched note beats")
      << RowType::pitched_note_type << 3
      << static_cast<int>(PitchedNoteColumn::beats_column) << "Beats";
  QTest::newRow("pitched note velocity ratio")
      << RowType::pitched_note_type << 3
      << static_cast<int>(PitchedNoteColumn::velocity_ratio_column)
      << "Velocity ratio";
  QTest::newRow("pitched note words")
      << RowType::pitched_note_type << 3
      << static_cast<int>(PitchedNoteColumn::words_column) << "Words";
  QTest::newRow("unpitched note voice")
      << RowType::unpitched_note_type << 3
      << static_cast<int>(UnpitchedNoteColumn::unpitched_note_voice_name_column)
      << "Voice";
  QTest::newRow("unpitched note beats")
      << RowType::unpitched_note_type << 3
      << static_cast<int>(UnpitchedNoteColumn::unpitched_note_beats_column)
      << "Beats";
  QTest::newRow("unpitched note velocity ratio")
      << RowType::unpitched_note_type << 3
      << static_cast<int>(
             UnpitchedNoteColumn::unpitched_note_velocity_ratio_column)
      << "Velocity ratio";
  QTest::newRow("unpitched note words")
      << RowType::unpitched_note_type << 3
      << static_cast<int>(UnpitchedNoteColumn::unpitched_note_words_column)
      << "Words";
  QTest::newRow("pitched voice name")
      << RowType::pitched_voice_type << -1
      << static_cast<int>(PitchedVoiceColumn::name_column)
      << "Name";
  QTest::newRow("pitched voice instrument")
      << RowType::pitched_voice_type << -1
      << static_cast<int>(PitchedVoiceColumn::instrument_column)
      << "Instrument";
  QTest::newRow("pitched voice velocity ratio")
      << RowType::pitched_voice_type << -1
      << static_cast<int>(
             PitchedVoiceColumn::velocity_ratio_column)
      << "Velocity ratio";
  QTest::newRow("unpitched voice name")
      << RowType::unpitched_voice_type << -1
      << static_cast<int>(UnpitchedVoiceColumn::name_column)
      << "Name";
  QTest::newRow("unpitched voice percussion set")
      << RowType::unpitched_voice_type << -1
      << static_cast<int>(
             UnpitchedVoiceColumn::percussion_set_column)
      << "Percussion set";
  QTest::newRow("unpitched voice midi number")
      << RowType::unpitched_voice_type << -1
      << static_cast<int>(
             UnpitchedVoiceColumn::midi_number_column)
      << "MIDI number";
  QTest::newRow("unpitched voice velocity ratio")
      << RowType::unpitched_voice_type << -1
      << static_cast<int>(
             UnpitchedVoiceColumn::velocity_ratio_column)
      << "Velocity ratio";
}

void TableTests::test_column_header() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, column_number);
  QFETCH(const QString, column_name);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(get_model(switch_table).headerData(column_number, Qt::Horizontal),
           column_name);
  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_copy_data() {
  add_cell_pairs();
  add_voice_column_pairs();
}

void TableTests::test_copy() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, first_row_number);
  QFETCH(const int, second_row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  auto& selector = get_selection_model(switch_table);

  const auto& first_index = model.index(first_row_number, column_number);
  const auto& second_index = model.index(second_row_number, column_number);

  const auto first_value = first_index.data();
  const auto second_value = second_index.data();

  QCOMPARE_NE(first_value, second_value);

  selector.select(first_index, SELECT_AND_CLEAR);
  edit_menu.copy_action.trigger();

  selector.select(second_index, SELECT_AND_CLEAR);
  edit_menu.paste_menu.paste_over_action.trigger();

  QCOMPARE(second_index.data(), first_value);
  undo_stack.undo();
  QCOMPARE(second_index.data(), second_value);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_cut_data() { add_cell_pairs(); }

void TableTests::test_cut() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, first_row_number);
  QFETCH(const int, second_row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  auto& selector = get_selection_model(switch_table);

  const auto& first_index = model.index(first_row_number, column_number);
  const auto& second_index = model.index(second_row_number, column_number);

  const auto first_value = first_index.data();
  const auto second_value = second_index.data();

  QCOMPARE_NE(first_value, second_value);

  selector.select(second_index, SELECT_AND_CLEAR);
  edit_menu.cut_action.trigger();

  QCOMPARE(second_index.data(), first_value);

  selector.select(first_index, SELECT_AND_CLEAR);
  edit_menu.paste_menu.paste_over_action.trigger();

  QCOMPARE(first_index.data(), second_value);
  undo_stack.undo();
  QCOMPARE(first_index.data(), first_value);
  undo_stack.undo();
  QCOMPARE(second_index.data(), second_value);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_delete_data() {
  add_cells();
  // voice names can't be deleted; see test_voice_name_delete_disabled
  QTest::newRow("pitched voice instrument")
      << RowType::pitched_voice_type << -1 << 0
      << static_cast<int>(PitchedVoiceColumn::instrument_column);
  QTest::newRow("unpitched voice percussion set")
      << RowType::unpitched_voice_type << -1 << 0
      << static_cast<int>(
             UnpitchedVoiceColumn::percussion_set_column);
  QTest::newRow("unpitched voice midi number")
      << RowType::unpitched_voice_type << -1 << 0
      << static_cast<int>(
             UnpitchedVoiceColumn::midi_number_column);
}

void TableTests::test_delete() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);

  switch_to(main_window, row_type, chord_number);

  const auto delete_index =
      get_model(switch_table).index(row_number, column_number);
  const auto& old_value = delete_index.data();

  get_selection_model(switch_table).select(delete_index, SELECT_AND_CLEAR);
  main_window.song_menu_bar.edit_menu.delete_cells_action.trigger();

  QCOMPARE_NE(old_value, delete_index.data());
  undo_stack.undo();
  QCOMPARE(old_value, delete_index.data());

  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_next_previous_data() {
  add_table_columns();

  QTest::newRow("pitched note") << RowType::pitched_note_type << 3;
  QTest::newRow("unpitched note") << RowType::unpitched_note_type << 3;
}

// previous and next skip modulations, which have no notes
void TableTests::test_next_previous() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& view_menu = main_window.song_menu_bar.view_menu;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(get_parent_chord_number(switch_table), chord_number);
  view_menu.previous_chord_action.trigger();
  // rows 1 and 2 are modulations
  QCOMPARE(get_parent_chord_number(switch_table), 0);
  QVERIFY(!view_menu.previous_chord_action.isEnabled());
  view_menu.next_chord_action.trigger();
  QCOMPARE(get_parent_chord_number(switch_table), chord_number);
  view_menu.next_chord_action.trigger();
  // row 4 is a modulation
  QCOMPARE(get_parent_chord_number(switch_table), FIVE);
  maybe_switch_back_to_timeline(main_window, row_type);
}

// replace_table() (replace_table.hpp) reconnects an update lambda to the
// switch table's selection model on every call, but only swaps in a fresh
// selection model (via set_model) when the row type actually changes --
// when it doesn't (e.g. next/previous_chord_action, exercised above),
// the same QItemSelectionModel is reused across calls, so a bare
// connect() without a preceding disconnect() piles up one duplicate
// connection per call. This reproduces that exact connect/reconnect
// pattern against the real selection model object used by the switch
// table, using a private receiver so it can't disturb replace_table's own
// connection to that same model.
void TableTests::
    test_reconnecting_selection_model_does_not_duplicate_connections() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  auto& selection_model = get_selection_model(switch_table);

  // control: connecting without disconnecting first (the pre-fix pattern)
  // really does accumulate one call per reconnect
  {
    select_cell(switch_table, 0, 1);
    const QObject receiver;
    auto call_count = 0;
    for (auto attempt = 0; attempt < 5; ++attempt) {
      QObject::connect(&selection_model, &QItemSelectionModel::selectionChanged,
                       &receiver, [&call_count]() -> auto { ++call_count; });
    }
    select_cell(switch_table, 0, 0);
    QCOMPARE(call_count, 5);
  }

  // the fix: disconnecting before reconnecting keeps exactly one
  // connection alive no matter how many times replace_table() re-runs
  // against the same selection model
  {
    select_cell(switch_table, 0, 1);
    const QObject receiver;
    auto call_count = 0;
    for (auto attempt = 0; attempt < 5; ++attempt) {
      QObject::disconnect(&selection_model,
                          &QItemSelectionModel::selectionChanged, &receiver,
                          nullptr);
      QObject::connect(&selection_model, &QItemSelectionModel::selectionChanged,
                       &receiver, [&call_count]() -> auto { ++call_count; });
    }
    select_cell(switch_table, 0, 0);
    QCOMPARE(call_count, 1);
  }
}

// switching tables doesn't change the song, so there's nothing to undo
void TableTests::test_switching_tables_not_undoable() {
  auto& undo_stack = main_window.window_body.undo_stack;
  switch_to(main_window, RowType::unpitched_note_type, 3);
  main_window.song_menu_bar.view_menu.next_chord_action.trigger();
  main_window.song_menu_bar.view_menu.back_to_timeline_action.trigger();
  QVERIFY(!undo_stack.canUndo());
  QVERIFY(undo_stack.isClean());
}

void TableTests::test_row_count_data() {
  add_table_columns();
  QTest::addColumn<int>("number_of_rows");

  QTest::newRow("timeline") << RowType::timeline_type << -1 << 16;
  // chords are every row but 1, 2, and the even rows after
  QTest::newRow("chord 0 pitched notes")
      << RowType::pitched_note_type << 0 << 0;
  QTest::newRow("chord 3 pitched notes")
      << RowType::pitched_note_type << 3 << 8;
  QTest::newRow("chord 5 pitched notes")
      << RowType::pitched_note_type << 5 << 0;
  QTest::newRow("chord 7 pitched notes")
      << RowType::pitched_note_type << 7 << 0;
  QTest::newRow("chord 9 pitched notes")
      << RowType::pitched_note_type << 9 << 0;
  QTest::newRow("chord 11 pitched notes")
      << RowType::pitched_note_type << 11 << 0;
  QTest::newRow("chord 13 pitched notes")
      << RowType::pitched_note_type << 13 << 0;
  QTest::newRow("chord 15 pitched notes")
      << RowType::pitched_note_type << 15 << 0;
  QTest::newRow("chord 0 unpitched notes")
      << RowType::unpitched_note_type << 0 << 0;
  QTest::newRow("chord 3 unpitched notes")
      << RowType::unpitched_note_type << 3 << 4;
  QTest::newRow("chord 5 unpitched notes")
      << RowType::unpitched_note_type << 5 << 0;
  QTest::newRow("chord 7 unpitched notes")
      << RowType::unpitched_note_type << 7 << 0;
  QTest::newRow("chord 9 unpitched notes")
      << RowType::unpitched_note_type << 9 << 0;
  QTest::newRow("chord 11 unpitched notes")
      << RowType::unpitched_note_type << 11 << 0;
  QTest::newRow("chord 13 unpitched notes")
      << RowType::unpitched_note_type << 13 << 0;
  QTest::newRow("chord 15 unpitched notes")
      << RowType::unpitched_note_type << 15 << 0;
  QTest::newRow("pitched voices") << RowType::pitched_voice_type << -1 << 2;
  QTest::newRow("unpitched voices") << RowType::unpitched_voice_type << -1 << 3;
}

void TableTests::test_row_count() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, number_of_rows);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(get_model(switch_table).rowCount(), number_of_rows);
  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_row_header_data() {
  QTest::addColumn<Qt::ItemDataRole>("role");
  QTest::addColumn<QVariant>("data");

  QTest::newRow("text") << Qt::DisplayRole << QVariant(1);
  QTest::newRow("unused role") << Qt::DecorationRole << QVariant();
}

void TableTests::test_row_header() {
  QFETCH(const Qt::ItemDataRole, role);
  QFETCH(const QVariant, data);

  QCOMPARE(get_model(main_window.window_body.table_with_heading.switch_table)
               .headerData(0, Qt::Vertical, role),
           data);
}

void TableTests::test_starting_control_data() {
  QTest::addColumn<QDoubleSpinBox*>("spin_box_pointer");
  QTest::addColumn<double*>("value_pointer");
  QTest::addColumn<double>("first_value");
  QTest::addColumn<double>("second_value");

  auto& window_body = main_window.window_body;
  auto& song = window_body.song;
  auto& spin_boxes = window_body.controls_column.spin_boxes;

  QTest::newRow("key") << &spin_boxes.starting_key_editor << &song.starting_key
                       << STARTING_KEY_1 << STARTING_KEY_2;
  QTest::newRow("velocity")
      << &spin_boxes.starting_velocity_editor << &song.starting_velocity
      << STARTING_VELOCITY_1 << STARTING_VELOCITY_2;
  QTest::newRow("tempo") << &spin_boxes.starting_tempo_editor
                         << &song.starting_tempo << STARTING_TEMPO_1
                         << STARTING_TEMPO_2;
}

void TableTests::test_starting_control() {
  QFETCH(QDoubleSpinBox*, spin_box_pointer);
  QFETCH(double*, value_pointer);
  QFETCH(const double, first_value);
  QFETCH(const double, second_value);

  auto& spin_box = get_reference(spin_box_pointer);
  auto& value = get_reference(value_pointer);

  const auto old_value = value;
  QCOMPARE_NE(old_value, first_value);
  QCOMPARE_NE(old_value, second_value);

  // test combining
  spin_box.setValue(first_value);
  QCOMPARE(value, first_value);
  spin_box.setValue(second_value);
  QCOMPARE(value, second_value);
  main_window.window_body.undo_stack.undo();
  QCOMPARE(value, old_value);
}

void TableTests::test_status_data() {
  add_table_columns();
  QTest::addColumn<int>("row_number");
  QTest::addColumn<QString>("status");

  QTest::newRow("chord")
      << RowType::timeline_type << -1 << 0
      << "220 Hz ≈ A3; Velocity 10; 100 bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("modulation")
      << RowType::timeline_type << -1 << 2
      << "Key 660 Hz ≈ E5 + 2 cents; Velocity 30; 300 bpm; Start at 600 ms";
  QTest::newRow("pitched note")
      << RowType::pitched_note_type << 3 << 0
      << "660 Hz ≈ E5 + 2 cents; Velocity 30; 300 bpm; Start at 600 ms; "
         "Duration 200 ms";
  QTest::newRow("unpitched note")
      << RowType::unpitched_note_type << 3 << 0
      << "Velocity 30; 300 bpm; Start at 600 ms; Duration 200 ms";
  // voice rows have no status tip; exercises RowsModel's default
  // get_status
  QTest::newRow("pitched voice")
      << RowType::pitched_voice_type << -1 << 0 << "";
  QTest::newRow("unpitched voice")
      << RowType::unpitched_voice_type << -1 << 0 << "";
}

void TableTests::test_status() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const QString, status);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(get_model(switch_table).index(row_number, 0).data(Qt::StatusTipRole),
           status);
  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_set_value_data() {
  add_editable_cell_pairs();
  add_voice_column_pairs();
}

void TableTests::test_set_value() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, first_row_number);
  QFETCH(const int, second_row_number);
  QFETCH(const int, column_number);

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  const auto second_index = model.index(second_row_number, column_number);

  // use EditRole rather than the default DisplayRole: for the voice
  // columns, DisplayRole shows the voice's name while EditRole (what the
  // cell editor actually reads/writes) is the underlying voice number, so
  // comparing/round-tripping DisplayRole values would bypass the editor
  const auto first_value =
      model.index(first_row_number, column_number).data(Qt::EditRole);
  const auto second_value = second_index.data(Qt::EditRole);
  QCOMPARE_NE(first_value, second_value);

  auto& delegate = get_reference(switch_table.itemDelegate());
  auto& cell_editor = get_reference(
      delegate.createEditor(&get_reference(switch_table.viewport()),
                            QStyleOptionViewItem(), second_index));
  delegate.setEditorData(&cell_editor, second_index);
  cell_editor.setProperty(
      get_reference(cell_editor.metaObject()).userProperty().name(),
      first_value);
  delegate.setModelData(&cell_editor, &model, second_index);

  QCOMPARE(second_index.data(Qt::EditRole), first_value);
  undo_stack.undo();
  QCOMPARE(second_index.data(Qt::EditRole), second_value);

  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_to_string_data() {
  QTest::addColumn<int>("row_number");
  QTest::addColumn<int>("column_number");
  QTest::addColumn<QString>("text");

  QTest::newRow("modulation 1 interval")
      << 1 << static_cast<int>(TimelineColumn::interval_column) << "";
  QTest::newRow("modulation 2 interval")
      << 2 << static_cast<int>(TimelineColumn::interval_column) << "3";
  QTest::newRow("modulation 4 interval")
      << 4 << static_cast<int>(TimelineColumn::interval_column) << "/5";
  QTest::newRow("modulation 6 interval")
      << 6 << static_cast<int>(TimelineColumn::interval_column) << "3/5";
  QTest::newRow("modulation 8 interval")
      << 8 << static_cast<int>(TimelineColumn::interval_column) << "o1";
  QTest::newRow("modulation 10 interval")
      << 10 << static_cast<int>(TimelineColumn::interval_column) << "3o1";
  QTest::newRow("modulation 12 interval")
      << 12 << static_cast<int>(TimelineColumn::interval_column) << "/5o1";
  QTest::newRow("modulation 14 interval")
      << 14 << static_cast<int>(TimelineColumn::interval_column) << "3/5o1";
  QTest::newRow("chord 0 beats")
      << 0 << static_cast<int>(TimelineColumn::beats_column) << "";
  QTest::newRow("chord 3 beats")
      << 3 << static_cast<int>(TimelineColumn::beats_column) << "3";
  QTest::newRow("chord 5 beats")
      << 5 << static_cast<int>(TimelineColumn::beats_column) << "/5";
  QTest::newRow("chord 7 beats")
      << 7 << static_cast<int>(TimelineColumn::beats_column) << "3/5";
  // cells a row's kind doesn't use are empty
  QTest::newRow("chord 3 interval")
      << 3 << static_cast<int>(TimelineColumn::interval_column) << "";
  QTest::newRow("modulation 2 beats")
      << 2 << static_cast<int>(TimelineColumn::beats_column) << "";
  QTest::newRow("modulation 2 pitched notes")
      << 2 << static_cast<int>(TimelineColumn::pitched_notes_column) << "";
}

void TableTests::test_to_string() {
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);
  QFETCH(const QString, text);

  QCOMPARE(get_model(main_window.window_body.table_with_heading.switch_table)
               .index(row_number, column_number)
               .data()
               .toString(),
           text);
}

void TableTests::test_unused_role_data() { add_tables(); }

void TableTests::test_unused_role() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  auto& model = get_model(switch_table);
  const auto test_index = model.index(0, 0);
  QCOMPARE(test_index.data(Qt::DecorationRole), QVariant());
  QVERIFY(!(model.setData(test_index, QVariant(), Qt::DecorationRole)));
  maybe_switch_back_to_timeline(main_window, row_type);
}

void TableTests::test_voice_cell_editors_data() {
  QTest::addColumn<RowType>("row_type");
  QTest::addColumn<int>("column_number");
  QTest::addColumn<QString>("editor_kind");

  QTest::newRow("pitched voice instrument")
      << RowType::pitched_voice_type
      << static_cast<int>(PitchedVoiceColumn::instrument_column)
      << "string picker";
  QTest::newRow("pitched voice velocity ratio")
      << RowType::pitched_voice_type
      << static_cast<int>(
             PitchedVoiceColumn::velocity_ratio_column)
      << "rational";
  QTest::newRow("pitched voice name")
      << RowType::pitched_voice_type
      << static_cast<int>(PitchedVoiceColumn::name_column)
      << "text";
  QTest::newRow("unpitched voice percussion set")
      << RowType::unpitched_voice_type
      << static_cast<int>(
             UnpitchedVoiceColumn::percussion_set_column)
      << "string picker";
  QTest::newRow("unpitched voice midi number")
      << RowType::unpitched_voice_type
      << static_cast<int>(
             UnpitchedVoiceColumn::midi_number_column)
      << "midi number";
  QTest::newRow("unpitched voice velocity ratio")
      << RowType::unpitched_voice_type
      << static_cast<int>(
             UnpitchedVoiceColumn::velocity_ratio_column)
      << "rational";
  QTest::newRow("unpitched voice name")
      << RowType::unpitched_voice_type
      << static_cast<int>(UnpitchedVoiceColumn::name_column)
      << "text";
}

// each voice column gets the editor suited to its values
void TableTests::test_voice_cell_editors() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, column_number);
  QFETCH(const QString, editor_kind);

  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  switch_to(main_window, row_type, -1);

  auto& delegate = get_reference(switch_table.itemDelegate());
  auto* const editor_pointer = delegate.createEditor(
      &get_reference(switch_table.viewport()), QStyleOptionViewItem(),
      get_model(switch_table).index(0, column_number));
  const auto actual_kind = [editor_pointer]() -> QString {
    if (dynamic_cast<StringPicker*>(editor_pointer) != nullptr) {
      return "string picker";
    }
    if (dynamic_cast<RationalEditor*>(editor_pointer) != nullptr) {
      return "rational";
    }
    const auto* const spin_box_pointer =
        dynamic_cast<QSpinBox*>(editor_pointer);
    if (spin_box_pointer != nullptr && spin_box_pointer->minimum() == 0 &&
        spin_box_pointer->maximum() ==
            127) {  // NOLINT(readability-magic-numbers)
      return "midi number";
    }
    if (dynamic_cast<QLineEdit*>(editor_pointer) != nullptr) {
      return "text";
    }
    return "other";
  }();
  // string pickers commit as soon as the user picks an item
  auto* const picker_pointer = dynamic_cast<StringPicker*>(editor_pointer);
  auto commit_count = 0;
  if (picker_pointer != nullptr) {
    QSignalSpy commit_spy(&delegate, &QAbstractItemDelegate::commitData);
    emit picker_pointer->activated(0);
    commit_count = static_cast<int>(commit_spy.count());
  }
  delete editor_pointer;  // NOLINT(cppcoreguidelines-owning-memory)
  QCOMPARE(actual_kind, editor_kind);
  if (picker_pointer != nullptr) {
    QCOMPARE(commit_count, 1);
  }

  maybe_switch_back_to_timeline(main_window, row_type);
}

// undoing and redoing an edit shows the rows it changes, even after
// switching to another chord's notes, which share the same model
void TableTests::test_undo_shows_changed_rows() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;
  auto& view_menu = main_window.song_menu_bar.view_menu;
  const auto words_column = static_cast<int>(PitchedNoteColumn::words_column);
  const auto& notes = get_chord(window_body.song.timeline.at(3)).pitched_notes;

  switch_to(main_window, RowType::pitched_note_type, 3);
  auto& model = get_model(switch_table);
  const auto old_words = notes.at(0).words;
  QVERIFY(model.setData(model.index(0, words_column), "edited", Qt::EditRole));

  view_menu.next_chord_action.trigger();
  QCOMPARE(get_parent_chord_number(switch_table), FIVE);

  undo_stack.undo();
  QCOMPARE(switch_table.delegate.current_row_type, RowType::pitched_note_type);
  QCOMPARE(get_parent_chord_number(switch_table), 3);
  QCOMPARE(notes.at(0).words, old_words);

  view_menu.back_to_timeline_action.trigger();
  undo_stack.redo();
  QCOMPARE(switch_table.delegate.current_row_type, RowType::pitched_note_type);
  QCOMPARE(get_parent_chord_number(switch_table), 3);
  QCOMPARE(notes.at(0).words, "edited");

  undo_stack.undo();
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

// double-clicking only opens notes from a chord's notes columns, not a
// modulation's
void TableTests::test_double_click_outside_notes_columns() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  double_click_cell(switch_table, 1,
                    static_cast<int>(TimelineColumn::interval_column));
  QCOMPARE(switch_table.delegate.current_row_type, RowType::timeline_type);

  // row 1 is a modulation, which has no notes
  double_click_cell(switch_table, 1,
                    static_cast<int>(TimelineColumn::pitched_notes_column));
  QCOMPARE(switch_table.delegate.current_row_type, RowType::timeline_type);

  switch_to(main_window, RowType::pitched_note_type, 3);
  double_click_cell(switch_table, 0, 0);
  QCOMPARE(switch_table.delegate.current_row_type, RowType::pitched_note_type);
  QCOMPARE(get_parent_chord_number(switch_table), 3);
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

QTEST_MAIN(TableTests)
