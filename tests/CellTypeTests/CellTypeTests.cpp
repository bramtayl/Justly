#include "CellTypeTests.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QtGui/QUndoStack>
#include <QtWidgets/QPushButton>

#include "cell_editors/IntervalEditor.hpp"
#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "io/xml_helpers.hpp"
#include "menus/SongMenuBar.hpp"
#include "sound/Player.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/CustomIntervalRow.hpp"
#include "widgets/IntervalRow.hpp"
#include "widgets/SpinBoxes.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

static const auto OCTAVE_SHIFT_TIMES = 9;

void CellTypeTests::test_editable_data() {
  add_table_columns();
  QTest::addColumn<int>("row_number");
  QTest::addColumn<int>("column_number");
  QTest::addColumn<bool>("is_editable");

  // row 0 is a chord, and row 1 is a modulation
  QTest::newRow("chord beats")
      << RowType::timeline_type << -1 << 0
      << static_cast<int>(TimelineColumn::beats_column) << true;
  QTest::newRow("chord interval")
      << RowType::timeline_type << -1 << 0
      << static_cast<int>(TimelineColumn::interval_column) << false;
  QTest::newRow("chord words")
      << RowType::timeline_type << -1 << 0
      << static_cast<int>(TimelineColumn::words_column) << false;
  QTest::newRow("chord pitched notes")
      << RowType::timeline_type << -1 << 0
      << static_cast<int>(TimelineColumn::pitched_notes_column) << false;
  QTest::newRow("chord unpitched notes")
      << RowType::timeline_type << -1 << 0
      << static_cast<int>(TimelineColumn::unpitched_notes_column) << false;
  QTest::newRow("modulation interval")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::interval_column) << true;
  QTest::newRow("modulation velocity ratio")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::velocity_ratio_column) << true;
  QTest::newRow("modulation tempo ratio")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::tempo_ratio_column) << true;
  QTest::newRow("modulation words")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::words_column) << true;
  QTest::newRow("modulation beats")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::beats_column) << false;
  QTest::newRow("modulation pitched notes")
      << RowType::timeline_type << -1 << 1
      << static_cast<int>(TimelineColumn::pitched_notes_column) << false;
  QTest::newRow("pitched note")
      << RowType::pitched_note_type << 3 << 0 << 0 << true;
  QTest::newRow("unpitched note")
      << RowType::unpitched_note_type << 3 << 0 << 0 << true;
  QTest::newRow("pitched voice")
      << RowType::pitched_voice_type << -1 << 0 << 0 << true;
  QTest::newRow("unpitched voice")
      << RowType::unpitched_voice_type << -1 << 0 << 0 << true;
}

void CellTypeTests::test_editable() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);
  QFETCH(const bool, is_editable);

  const auto uneditable_flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, row_type, chord_number);
  QCOMPARE(
      get_model(switch_table).index(row_number, column_number).flags(),
      is_editable ? uneditable_flags | Qt::ItemIsEditable : uneditable_flags);
  maybe_switch_back_to_timeline(main_window, row_type);
}

void CellTypeTests::test_frequency_bound_data() {
  QTest::addColumn<QPushButton*>("button_pointer");
  QTest::addColumn<QString>("error_message");

  auto& octave_row = main_window.window_body.controls_column.octave_row;

  QTest::newRow("too high")
      << &octave_row.plus_button
      << "Frequency 3.38e+05 for chord 4, pitched note 1 greater than or equal "
         "to maximum frequency 1.29e+04";
  QTest::newRow("too_low") << &octave_row.minus_button
                           << "Frequency 1.29 for chord 4, pitched note 1 "
                              "less than minimum frequency 7.94";
}

void CellTypeTests::test_frequency_bound() {
  QFETCH(QPushButton*, button_pointer);
  QFETCH(const QString, error_message);
  auto& button = get_reference(button_pointer);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;

  switch_to(main_window, RowType::pitched_note_type, 3);
  select_cell(switch_table, 0, 0);
  close_message_later(main_window, waiting_for_message, error_message);
  press_times(button, OCTAVE_SHIFT_TIMES);
  main_window.song_menu_bar.play_menu.play_action.trigger();
  undo_times(window_body.undo_stack, OCTAVE_SHIFT_TIMES);  // undo shift octave
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

void CellTypeTests::test_frequency_in_status_data() {
  QTest::addColumn<int>("frequency");
  QTest::addColumn<QString>("text");

  QTest::newRow("just below A")
      << A_MINUS_FREQUENCY
      << "217 Hz ≈ A3 − 24 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
  QTest::newRow("just above A")
      << A_PLUS_FREQUENCY
      << "223 Hz ≈ A3 + 23 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
  QTest::newRow("A")
      << A_FREQUENCY
      << "220 Hz ≈ A3; Velocity 10; 100 bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("B♭")
      << B_FLAT_FREQUENCY
      << "233 Hz ≈ B♭3 − 1 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
  QTest::newRow("B")
      << B_FREQUENCY
      << "247 Hz ≈ B3; Velocity 10; 100 bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("C") << C_FREQUENCY
                     << "262 Hz ≈ C4 + 2 cents; Velocity 10; 100 "
                        "bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("C♯")
      << C_SHARP_FREQUENCY
      << "277 Hz ≈ C♯4 − 1 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
  QTest::newRow("D") << D_FREQUENCY
                     << "294 Hz ≈ D4 + 2 cents; Velocity 10; 100 "
                        "bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("E♭")
      << E_FLAT_FREQUENCY
      << "311 Hz ≈ E♭4 − 1 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
  QTest::newRow("E") << E_FREQUENCY
                     << "330 Hz ≈ E4 + 2 cents; Velocity 10; 100 "
                        "bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("F") << F_FREQUENCY
                     << "349 Hz ≈ F4 − 1 cents; Velocity 10; 100 "
                        "bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("F♯")
      << F_SHARP_FREQUENCY
      << "370 Hz ≈ F♯4; Velocity 10; 100 bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("G")
      << G_FREQUENCY
      << "392 Hz ≈ G4; Velocity 10; 100 bpm; Start at 0 ms; Duration 600 ms";
  QTest::newRow("A♭")
      << A_FLAT_FREQUENCY
      << "415 Hz ≈ A♭4 − 1 cents; Velocity 10; 100 bpm; Start at 0 ms; "
         "Duration 600 ms";
}

void CellTypeTests::test_frequency_in_status() {
  QFETCH(const int, frequency);
  QFETCH(const QString, text);

  auto& window_body = main_window.window_body;

  window_body.controls_column.spin_boxes.starting_key_editor.setValue(
      frequency);
  QCOMPARE(get_model(window_body.table_with_heading.switch_table)
               .index(0, 0)
               .data(Qt::StatusTipRole),
           text);
  window_body.undo_stack.undo();
}

void CellTypeTests::test_gain() {
  auto& window_body = main_window.window_body;
  auto& gain_editor = window_body.controls_column.spin_boxes.gain_editor;

  const auto old_gain = get_gain(window_body.player);
  QCOMPARE_NE(old_gain, NEW_GAIN_1);
  QCOMPARE_NE(old_gain, NEW_GAIN_2);

  gain_editor.setValue(NEW_GAIN_1);
  QCOMPARE(get_gain(window_body.player), NEW_GAIN_1);
  gain_editor.setValue(NEW_GAIN_2);
  QCOMPARE(get_gain(window_body.player), NEW_GAIN_2);

  window_body.undo_stack.undo();
  QCOMPARE(get_gain(window_body.player), old_gain);
}

void CellTypeTests::test_interval_button_data() {
  auto& controls_column = main_window.window_body.controls_column;
  auto& third_row = controls_column.third_row;
  auto& fifth_row = controls_column.fifth_row;
  auto& seventh_row = controls_column.seventh_row;
  auto& octave_row = controls_column.octave_row;
  auto& third_minus_button = third_row.minus_button;
  auto& third_plus_button = third_row.plus_button;
  auto& fifth_minus_button = fifth_row.minus_button;
  auto& fifth_plus_button = fifth_row.plus_button;
  auto& seventh_minus_button = seventh_row.minus_button;
  auto& seventh_plus_button = seventh_row.plus_button;
  auto& octave_minus_button = octave_row.minus_button;
  auto& octave_plus_button = octave_row.plus_button;
  auto& custom_minus_button = controls_column.custom_row.minus_button;
  auto& custom_plus_button = controls_column.custom_row.plus_button;

  QTest::addColumn<QPushButton*>("button_pointer");
  add_table_columns();

  QTest::newRow("modulation third -")
      << &third_minus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation third +")
      << &third_plus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation fifth -")
      << &fifth_minus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation fifth +")
      << &fifth_plus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation seventh -")
      << &seventh_minus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation seventh +")
      << &seventh_plus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation octave -")
      << &octave_minus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation octave +")
      << &octave_plus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation custom -")
      << &custom_minus_button << RowType::timeline_type << -1;
  QTest::newRow("modulation custom +")
      << &custom_plus_button << RowType::timeline_type << -1;
  QTest::newRow("pitched note third -")
      << &third_minus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note third +")
      << &third_plus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note fifth -")
      << &fifth_minus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note fifth +")
      << &fifth_plus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note seventh -")
      << &seventh_minus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note seventh +")
      << &seventh_plus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note octave -")
      << &octave_minus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note octave +")
      << &octave_plus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note custom -")
      << &custom_minus_button << RowType::pitched_note_type << 3;
  QTest::newRow("pitched note custom +")
      << &custom_plus_button << RowType::pitched_note_type << 3;
}

void CellTypeTests::test_interval_presets() {
  static const auto CUSTOM_NUMERATOR = 7;
  static const auto CUSTOM_DENOMINATOR = 6;
  static const auto MINOR_SIXTH_HALFSTEPS = 8;

  auto& custom_row = main_window.window_body.controls_column.custom_row;
  auto& interval_editor = custom_row.interval_editor;
  auto& presets_box = custom_row.presets_box;
  const auto& just_scale = get_just_scale();
  // unison, the major third, and the perfect fifth are left out
  QCOMPARE(presets_box.count(), just_scale.size() - 3);
  const auto original_value = interval_editor.value();
  for (auto index = 0; index < presets_box.count(); index++) {
    presets_box.setCurrentIndex(index);
    QCOMPARE(
        interval_editor.value(),
        Interval(just_scale[presets_box.itemData(index).toInt()].ratio, 0));
  }

  interval_editor.setValue(
      Interval(Rational(CUSTOM_NUMERATOR, CUSTOM_DENOMINATOR), 0));
  QCOMPARE(presets_box.currentIndex(), -1);
  interval_editor.setValue(
      Interval(just_scale[MINOR_SIXTH_HALFSTEPS].ratio, 0));
  QCOMPARE(presets_box.currentIndex(),
           presets_box.findData(MINOR_SIXTH_HALFSTEPS));
  // the perfect fifth has its own row, so it counts as custom here
  interval_editor.setValue(
      Interval(just_scale[PERFECT_FIFTH_HALFSTEPS].ratio, 0));
  QCOMPARE(presets_box.currentIndex(), -1);

  interval_editor.setValue(original_value);
}

void CellTypeTests::test_interval_button() {
  QFETCH(QPushButton*, button_pointer);
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, row_type, chord_number);
  // in the timeline, row 1 is a modulation, which has an interval
  const auto is_timeline = row_type == RowType::timeline_type;
  const auto test_index =
      get_model(switch_table)
          .index(is_timeline ? 1 : 0,
                 is_timeline
                     ? static_cast<int>(TimelineColumn::interval_column)
                     : static_cast<int>(PitchedNoteColumn::interval_column));
  const auto original_data = test_index.data();
  get_selection_model(switch_table).select(test_index, SELECT_AND_CLEAR);

  get_reference(button_pointer).click();
  QCOMPARE_NE(original_data, test_index.data());
  undo_stack.undo();
  QCOMPARE(original_data, test_index.data());
  maybe_switch_back_to_timeline(main_window, row_type);
}

void CellTypeTests::test_unreduced_ratio_from_xml_data() {
  QTest::addColumn<QString>("text");
  QTest::addColumn<int>("column_number");
  QTest::addColumn<QString>("expected_text");

  // a song with one empty modulation, which add_ratio fills in
  const auto make_chord_song_xml = [](const auto& add_ratio) -> QString {
    const auto document = make_voice_song_document({"A"}, {"B"}, {{{}, {}}});
    auto& row_node = get_first_row(document, "timeline", "chord");
    xmlNodeSetName(&row_node, BAD_CAST "modulation");
    add_ratio(row_node);
    return document_to_qstring(document);
  };

  QTest::newRow("unreduced ratio folds to default")
      << make_chord_song_xml([](xmlNode& chord_node) -> void {
           auto& ratio_node = get_new_child(chord_node, "velocity_ratio");
           set_xml_int(ratio_node, "numerator", 2);
           set_xml_int(ratio_node, "denominator", 2);
         })
      << static_cast<int>(TimelineColumn::velocity_ratio_column) << "";
  QTest::newRow("unreduced ratio folds by gcd")
      << make_chord_song_xml([](xmlNode& chord_node) -> void {
           auto& ratio_node = get_new_child(chord_node, "velocity_ratio");
           set_xml_int(ratio_node, "numerator", 4);
           set_xml_int(ratio_node, "denominator", 6);
         })
      << static_cast<int>(TimelineColumn::velocity_ratio_column) << "2/3";
  QTest::newRow("unreduced interval ratio folds into octave")
      << make_chord_song_xml([](xmlNode& chord_node) -> void {
           auto& interval_node = get_new_child(chord_node, "interval");
           set_xml_int(get_new_child(interval_node, "ratio"), "numerator", 4);
         })
      << static_cast<int>(TimelineColumn::interval_column) << "o2";
}

// regression test: a chord's ratio/interval loaded from XML whose
// numerator/denominator aren't already coprime (the schema only bounds
// each to [1, 999], not that the pair is reduced) must be normalized to
// the same canonical form every Rational/Interval constructor produces.
// Otherwise the cell displays a value the UI can never actually produce
// (e.g. "2/2" instead of blank), and re-committing the unchanged value
// through the editor -- which always writes back a reduced value -- looks
// like a real edit and pushes a spurious undo entry.
void CellTypeTests::test_unreduced_ratio_from_xml() {
  QFETCH(const QString, text);
  QFETCH(const int, column_number);
  QFETCH(const QString, expected_text);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  open_text(main_window, text);

  auto& model = get_model(switch_table);
  const auto test_index = model.index(0, column_number);

  QCOMPARE(test_index.data().toString(), expected_text);

  const auto old_undo_count = undo_stack.count();
  auto& delegate = get_reference(switch_table.itemDelegate());
  auto& cell_editor = get_reference(
      delegate.createEditor(&get_reference(switch_table.viewport()),
                            QStyleOptionViewItem(), test_index));
  delegate.setEditorData(&cell_editor, test_index);
  delegate.setModelData(&cell_editor, &model, test_index);

  QCOMPARE(undo_stack.count(), old_undo_count);

  // restore the shared fixture
  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// regression test: some musicxml fields (e.g. fifths, octave-change,
// divisions) are unbounded xs:integer/xs:decimal with no schema-enforced
// range, so std::stoi can throw std::out_of_range on a magnitude that
// doesn't fit in int; string_to_maybe_int must report that as nullopt
// instead of letting the exception propagate uncaught and crash the app
void CellTypeTests::test_string_to_maybe_int_data() {
  QTest::addColumn<QString>("content");
  QTest::addColumn<bool>("expect_value");

  QTest::newRow("ordinary value") << "42" << true;
  QTest::newRow("overflow positive") << "99999999999999999999" << false;
  QTest::newRow("overflow negative") << "-99999999999999999999" << false;
}

void CellTypeTests::test_string_to_maybe_int() {
  QFETCH(const QString, content);
  QFETCH(const bool, expect_value);

  QCOMPARE(string_to_maybe_int(content.toStdString()).has_value(),
           expect_value);
}

void CellTypeTests::test_octave_bound() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, RowType::pitched_note_type, 3);
  select_cell(switch_table, 0, 0);
  close_message_later(main_window, waiting_for_message,
                      "Octave 21 (absolutely) greater than maximum 20");
  press_times(window_body.controls_column.octave_row.plus_button,
              MAX_OCTAVE + 1);
  undo_times(undo_stack, MAX_OCTAVE);  // undo shift octave

  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

void CellTypeTests::test_octave_bound_chord() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  // row 1 is a modulation, which has an interval
  select_cell(switch_table, 1, 0);
  close_message_later(main_window, waiting_for_message,
                      "Octave 21 (absolutely) greater than maximum 20");
  press_times(window_body.controls_column.octave_row.plus_button,
              MAX_OCTAVE + 1);
  undo_times(undo_stack, MAX_OCTAVE);  // undo shift octave
}

void CellTypeTests::test_ratio_bound_data() {
  QTest::addColumn<QPushButton*>("fifth_button_pointer");
  QTest::addColumn<QPushButton*>("octave_button_pointer");
  QTest::addColumn<QString>("error_message");

  auto& controls_column = main_window.window_body.controls_column;
  auto& fifth_row = controls_column.fifth_row;
  auto& octave_row = controls_column.octave_row;

  QTest::newRow("too high") << &fifth_row.plus_button << &octave_row.plus_button
                            << "Numerator 2187 greater than maximum 999";

  QTest::newRow("too low") << &fifth_row.minus_button
                           << &octave_row.minus_button
                           << "Denominator 2187 greater than maximum 999";
}

void CellTypeTests::test_ratio_bound() {
  QFETCH(QPushButton*, fifth_button_pointer);
  QFETCH(QPushButton*, octave_button_pointer);
  QFETCH(const QString, error_message);

  auto& fifth_button = get_reference(fifth_button_pointer);
  auto& octave_button = get_reference(octave_button_pointer);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& undo_stack = window_body.undo_stack;

  switch_to(main_window, RowType::pitched_note_type, 3);
  select_cell(switch_table, 0, 0);

  for (auto counter = 0; counter < RATIO_SHIFT_TIMES; counter++) {
    fifth_button.click();
    octave_button.click();
  }
  close_message_later(main_window, waiting_for_message, error_message);
  fifth_button.click();
  undo_times(undo_stack, RATIO_SHIFT_TIMES * 2);  // undo shift numerator

  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);
}

QTEST_MAIN(CellTypeTests)
