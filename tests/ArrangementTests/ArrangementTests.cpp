#include "ArrangementTests.hpp"

#include <QtCore/QTemporaryDir>
#include <QtGui/QUndoStack>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/PitchedVoiceColumn.hpp"
#include "column_numbers/SectionColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "piano_roll/NotesScene.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "song/Song.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/IntervalRow.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

const auto STARTING_KEY = 200.0;

// a song with pitched voices P and Q, the given <section>s, if any, and
// arrangement
auto make_song_text(const QString& sections, const QString& arrangement = "")
    -> QString {
  return QString(R"(<?xml version="1.0"?>
<song>
  <gain>1</gain>
  <starting_key>200</starting_key>
  <starting_tempo>100</starting_tempo>
  <starting_velocity>10</starting_velocity>
  %1
  %2
  <pitched_voices>
    <pitched_voice><name>P</name></pitched_voice>
    <pitched_voice><name>Q</name></pitched_voice>
  </pitched_voices>
  <unpitched_voices>
    <unpitched_voice><name>U</name></unpitched_voice>
  </unpitched_voices>
</song>)")
      .arg(sections.isEmpty() ? "" : "<sections>" + sections + "</sections>",
           arrangement);
}

// a chord with a note for voice_name, modulating by numerator/denominator
auto make_chord(const int numerator = 1, const int denominator = 1,
                const QString& voice_name = "P") -> QString {
  return QString(R"(<chord>
  <modulation>
    <interval>
      <ratio><numerator>%1</numerator><denominator>%2</denominator></ratio>
    </interval>
  </modulation>
  <pitched_notes>
    <pitched_note><voice_name>%3</voice_name></pitched_note>
  </pitched_notes>
</chord>)")
      .arg(numerator)
      .arg(denominator)
      .arg(voice_name);
}

auto make_section(const QString& name, const QString& chords = "") -> QString {
  return QString("<section><name>%1</name>%2</section>")
      .arg(name, chords.isEmpty() ? "" : "<timeline>" + chords + "</timeline>");
}

auto make_arrangement(const QStringList& section_names) -> QString {
  QString rows;
  for (const auto& section_name : section_names) {
    rows += QString(
                "<arrangement_row><section_name>%1</section_name>"
                "</arrangement_row>")
                .arg(section_name);
  }
  return "<arrangement>" + rows + "</arrangement>";
}

// up a fifth, down a fourth, up a fifth, down a fourth, down a major third:
// back to the start, but a syntonic comma (81/80) higher
auto make_comma_chords() -> QString {
  static const auto THREE = 3;
  static const auto FOUR = 4;
  static const auto FIVE_DENOMINATOR = 5;
  return make_chord(THREE, 2) + make_chord(THREE, FOUR) + make_chord(THREE, 2) +
         make_chord(THREE, FOUR) + make_chord(FOUR, FIVE_DENOMINATOR);
}

// a song whose section A drifts up a comma, and whose section B is empty,
// played A, B, A
auto make_comma_song() -> Song {
  Song song;
  song.starting_key = STARTING_KEY;
  QList<Chord> comma_timeline;
  for (const auto& ratio : {Rational(3, 2), Rational(3, 4), Rational(3, 2),
                            Rational(3, 4), Rational(4, 5)}) {
    Chord chord;
    chord.modulation.interval = Interval(ratio);
    comma_timeline.push_back(chord);
  }
  QList<ArrangementRow> arrangement(3);
  arrangement[0].section_name = "A";
  arrangement[1].section_name = "B";
  arrangement[2].section_name = "A";
  set_sections(song,
               {Section{.name = "A", .timeline = comma_timeline},
                Section{.name = "B", .timeline = {}}},
               arrangement);
  return song;
}

const auto SECTION_NAME_COLUMN = static_cast<int>(SectionColumn::name_column);
const auto SECTION_CHORDS_COLUMN =
    static_cast<int>(SectionColumn::chords_column);
const auto ARRANGEMENT_CHORDS_COLUMN =
    static_cast<int>(ArrangementColumn::chords_column);
const auto ARRANGEMENT_SECTION_COLUMN =
    static_cast<int>(ArrangementColumn::section_name_column);
const auto ARRANGEMENT_INTERVAL_COLUMN =
    static_cast<int>(ArrangementColumn::interval_column);

// section A drifts a comma, B has one chord, and C has two, played A, B, A
auto make_three_section_text() -> QString {
  return make_song_text(make_section("A", make_comma_chords()) +
                            make_section("B", make_chord()) +
                            make_section("C", make_chord() + make_chord()),
                        make_arrangement({"A", "B", "A"}));
}

auto get_arrangement_section_names(const Song& song) -> QStringList {
  QStringList names;
  for (const auto& arrangement_row : song.arrangement) {
    names.push_back(arrangement_row.section_name);
  }
  return names;
}

// one beat at 100 bpm
const auto BEAT_MILLISECONDS = 600.0;
const auto OPAQUE_ALPHA = 255;

// every chord in the test songs has one note, so the shown song's chord
// number is the note bar's number
auto get_bar_alpha(const NotesScene& notes_scene, const int chord_number)
    -> int {
  return get_reference(notes_scene.note_bars.at(chord_number))
      .brush()
      .color()
      .alpha();
}

auto is_bar_highlighted(const NotesScene& notes_scene, const int chord_number)
    -> bool {
  return get_reference(notes_scene.note_bars.at(chord_number)).pen().style() !=
         Qt::NoPen;
}

auto get_end_key(const Song& song) -> double {
  const auto arranged_song = get_arranged_song(song);
  return get_play_state_before_row(
             arranged_song, static_cast<int>(arranged_song.timeline.size()))
      .current_key;
}

}  // namespace

// the first section opens, and the others keep their chords
void ArrangementTests::test_open_sections() {
  const auto& song = main_window.window_body.song;
  open_text(main_window, make_song_text(make_section("A", make_comma_chords()) +
                                            make_section("B", make_chord()),
                                        make_arrangement({"A", "B", "A"})));

  QCOMPARE(song.sections.size(), 2);
  QCOMPARE(song.sections.at(0).name, QString("A"));
  QCOMPARE(song.sections.at(1).name, QString("B"));
  QCOMPARE(song.section_number, 0);
  QCOMPARE(song.timeline.size(), 5);
  QCOMPARE(get_section_timeline(song, 0).size(), 5);
  QCOMPARE(get_section_timeline(song, 1).size(), 1);
  QCOMPARE(song.arrangement.size(), 3);
  QCOMPARE(get_arranged_timeline(song).size(), 5 + 1 + 5);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// a song saved before sections opens as one section, played once
void ArrangementTests::test_old_timeline() {
  const auto& song = main_window.window_body.song;
  open_text(main_window, make_voice_song_xml({"A"}, {"D"}, {{{0}, {}}}));

  QCOMPARE(song.sections.size(), 1);
  QCOMPARE(song.sections.at(0).name, QString("A"));
  QCOMPARE(song.timeline.size(), 1);
  QCOMPARE(song.arrangement.size(), 1);
  QCOMPARE(song.arrangement.at(0).section_name, QString("A"));
  QCOMPARE(song.arrangement.at(0).modulation, Modulation());
  QCOMPARE(get_arranged_timeline(song), song.timeline);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// a song with neither sections nor a timeline gets one empty section
void ArrangementTests::test_new_song() {
  const auto& song = main_window.window_body.song;
  open_text(main_window, make_song_text(""));

  QCOMPARE(song.sections.size(), 1);
  QVERIFY(song.timeline.empty());
  QCOMPARE(song.arrangement.size(), 1);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// repeating a section that drifts drifts again, since modulations last
void ArrangementTests::test_drift_repeats() {
  static const auto COMMA = 81.0 / 80.0;
  QCOMPARE(get_end_key(make_comma_song()), STARTING_KEY * COMMA * COMMA);
}

// an arrangement row's modulation goes on the first chord after it, even if
// its own section is empty, and lasts after it
void ArrangementTests::test_arrangement_modulation() {
  static const auto COMMA = 81.0 / 80.0;
  static const auto OCTAVE = 2.0;
  auto song = make_comma_song();
  song.arrangement[1].modulation.interval = Interval(Rational(2));

  const auto arranged_timeline = get_arranged_timeline(song);
  QCOMPARE(arranged_timeline.size(), 5 + 5);
  QCOMPARE(arranged_timeline.at(5).modulation.interval,
           Interval(Rational(3, 2)) * Interval(Rational(2)));
  QCOMPARE(get_end_key(song), STARTING_KEY * COMMA * COMMA * OCTAVE);
}

void ArrangementTests::test_save_sections() {
  auto& window_body = main_window.window_body;
  const auto& song = window_body.song;
  open_text(main_window, make_song_text(make_section("A", make_comma_chords()) +
                                            make_section("B", make_chord()) +
                                            make_section("C"),
                                        make_arrangement({"B", "A"})));
  const auto old_sections = get_full_sections(song);
  const auto old_arrangement = song.arrangement;

  const QTemporaryDir temporary_folder;
  const auto file_path = temporary_folder.filePath("sections.justly");
  save_as_file(window_body, file_path);
  QVERIFY(open_file(main_window, file_path));

  QCOMPARE(get_full_sections(song), old_sections);
  QCOMPARE(song.arrangement, old_arrangement);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_open_error_data() {
  QTest::addColumn<QString>("text");
  QTest::addColumn<QString>("error_message");

  QTest::newRow("duplicate section")
      << make_song_text(make_section("A") + make_section("A"))
      << "Duplicate section name \"A\"!";
  QTest::newRow("empty section name")
      << make_song_text("<section/>") << "Section name is empty!";
  QTest::newRow("missing section")
      << make_song_text(make_section("A"), make_arrangement({"C"}))
      << "Arrangement row 1 plays section \"C\", which doesn't exist";
  QTest::newRow("timeline and sections")
      << make_song_text(make_section("A"),
                        "<timeline>" + make_chord() + "</timeline>")
      << "Invalid song file";
  QTest::newRow("missing voice in another section")
      << make_song_text(make_section("A") +
                        make_section("B", make_chord(1, 1, "Z")))
      << "Voice for section \"B\", chord 1, pitched note 1 has no "
         "corresponding voice";
}

void ArrangementTests::test_open_error() {
  QFETCH(const QString, text);
  QFETCH(const QString, error_message);

  const auto old_sections = get_full_sections(main_window.window_body.song);
  close_message_later(main_window, waiting_for_message, error_message);
  open_text(main_window, text);
  QCOMPARE(get_full_sections(main_window.window_body.song), old_sections);
}

// renaming a voice renames its notes in every section, not just the open one
void ArrangementTests::test_rename_voice_in_other_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_song_text(make_section("A", make_chord()) +
                                        make_section("B", make_chord())));
  const auto get_other_voice_name = [&song]() -> QString {
    return get_section_timeline(song, 1).at(0).pitched_notes.at(0).voice_name;
  };

  switch_to(main_window, RowType::pitched_voice_type, -1);
  auto& model = get_model(switch_table);
  QVERIFY(model.setData(
      model.index(0, static_cast<int>(PitchedVoiceColumn::name_column)),
      QString("Z"), Qt::EditRole));
  QCOMPARE(get_other_voice_name(), QString("Z"));
  window_body.undo_stack.undo();
  QCOMPARE(get_other_voice_name(), QString("P"));
  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// removing a voice reassigns its notes in every section
void ArrangementTests::test_remove_voice_in_other_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window,
            make_song_text(make_section("A", make_chord()) +
                           make_section("B", make_chord(1, 1, "Q"))));
  const auto get_other_voice_name = [&song]() -> QString {
    return get_section_timeline(song, 1).at(0).pitched_notes.at(0).voice_name;
  };

  switch_to(main_window, RowType::pitched_voice_type, -1);
  select_cell(switch_table, 1, 0);
  close_message_later(main_window, waiting_for_message,
                      "Reassigning 1 pitched note voice to the first "
                      "remaining voice \"P\"");
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();
  QCOMPARE(get_other_voice_name(), QString("P"));
  window_body.undo_stack.undo();
  QCOMPARE(get_other_voice_name(), QString("Q"));
  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_sections_table() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  auto& heading = main_window.window_body.table_with_heading.heading;
  open_text(main_window, make_three_section_text());
  QCOMPARE(heading.text(), QString("Section A"));

  switch_to(main_window, RowType::section_type, -1);
  QCOMPARE(heading.text(), QString("Sections"));
  auto& model = get_model(switch_table);
  QCOMPARE(model.rowCount(), 3);
  // the open section's chords count too
  QCOMPARE(model.index(0, SECTION_CHORDS_COLUMN).data().toInt(), 5);
  QCOMPARE(model.index(2, SECTION_CHORDS_COLUMN).data().toInt(), 2);
  // sections can't be copied
  select_cell(switch_table, 0, SECTION_CHORDS_COLUMN);
  QVERIFY(!main_window.song_menu_bar.edit_menu.copy_action.isEnabled());
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// renaming a section renames the arrangement rows that play it
void ArrangementTests::test_rename_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::section_type, -1);
  auto& model = get_model(switch_table);
  QVERIFY(model.setData(model.index(0, SECTION_NAME_COLUMN), QString("Verse"),
                        Qt::EditRole));
  QCOMPARE(song.sections.at(0).name, QString("Verse"));
  QCOMPARE(get_arrangement_section_names(song),
           QStringList({"Verse", "B", "Verse"}));
  window_body.undo_stack.undo();
  QCOMPARE(song.sections.at(0).name, QString("A"));
  QCOMPARE(get_arrangement_section_names(song), QStringList({"A", "B", "A"}));
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_rename_section_error_data() {
  QTest::addColumn<QString>("new_name");
  QTest::addColumn<QString>("error_message");

  QTest::newRow("empty") << "" << "Section name is empty!";
  QTest::newRow("duplicate") << "B" << "Section \"B\" already exists!";
}

void ArrangementTests::test_rename_section_error() {
  QFETCH(const QString, new_name);
  QFETCH(const QString, error_message);

  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  open_text(main_window, make_three_section_text());
  switch_to(main_window, RowType::section_type, -1);
  auto& model = get_model(switch_table);
  close_message_later(main_window, waiting_for_message, error_message);
  QVERIFY(!model.setData(model.index(0, SECTION_NAME_COLUMN), new_name,
                         Qt::EditRole));
  QCOMPARE(model.index(0, SECTION_NAME_COLUMN).data().toString(), QString("A"));
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// a new section gets the next free letter, and inserting before the open
// section keeps it open
void ArrangementTests::test_insert_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::section_type, -1);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_into_start_action
      .trigger();
  QCOMPARE(song.sections.size(), 4);
  QCOMPARE(song.sections.at(0).name, QString("D"));
  QCOMPARE(song.section_number, 1);
  QCOMPARE(song.timeline.size(), 5);
  QCOMPARE(get_section_timeline(song, 0).size(), 0);
  window_body.undo_stack.undo();
  QCOMPARE(song.sections.size(), 3);
  QCOMPARE(song.section_number, 0);
  QCOMPARE(get_model(switch_table).rowCount(), 3);
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_remove_played_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::section_type, -1);
  select_cell(switch_table, 1, SECTION_NAME_COLUMN);
  close_message_later(main_window, waiting_for_message,
                      "The arrangement plays section \"B\"; remove it from "
                      "the arrangement first");
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();
  QCOMPARE(window_body.song.sections.size(), 3);
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// removing the open section opens the first one left, and undoing reopens it
void ArrangementTests::test_remove_open_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_song_text(make_section("A", make_comma_chords()) +
                                            make_section("B", make_chord()),
                                        make_arrangement({"B"})));

  switch_to(main_window, RowType::section_type, -1);
  select_cell(switch_table, 0, SECTION_NAME_COLUMN);
  main_window.song_menu_bar.edit_menu.remove_rows_action.trigger();
  QCOMPARE(song.sections.size(), 1);
  QCOMPARE(song.sections.at(0).name, QString("B"));
  QCOMPARE(song.section_number, 0);
  QCOMPARE(song.timeline.size(), 1);

  window_body.undo_stack.undo();
  QCOMPARE(song.sections.size(), 2);
  QCOMPARE(song.section_number, 0);
  QCOMPARE(song.timeline.size(), 5);
  QCOMPARE(get_section_timeline(song, 1).size(), 1);

  window_body.undo_stack.redo();
  QCOMPARE(song.timeline.size(), 1);
  window_body.undo_stack.undo();
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// the timeline of a section opened through an arrangement row starts where
// that row plays it: the second time A plays, a comma higher
void ArrangementTests::test_open_section_from_arrangement() {
  static const auto COMMA = 81.0 / 80.0;
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& heading = window_body.table_with_heading.heading;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  QCOMPARE(heading.text(), QString("Arrangement"));
  QCOMPARE(get_model(switch_table)
               .index(1, ARRANGEMENT_CHORDS_COLUMN)
               .data()
               .toInt(),
           1);
  double_click_cell(switch_table, 2, ARRANGEMENT_CHORDS_COLUMN);
  QCOMPARE(switch_table.delegate.current_row_type, RowType::timeline_type);
  QCOMPARE(song.section_number, 0);
  QCOMPARE(initialize_playstate(song).current_key, STARTING_KEY * COMMA);

  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 1, SECTION_CHORDS_COLUMN);
  QCOMPARE(heading.text(), QString("Section B"));
  QCOMPARE(song.section_number, 1);
  QCOMPARE(song.timeline.size(), 1);
  QCOMPARE(initialize_playstate(song).current_key, STARTING_KEY * COMMA);

  // a section the arrangement doesn't play starts at the start
  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 2, SECTION_CHORDS_COLUMN);
  QCOMPARE(song.timeline.size(), 2);
  QCOMPARE(initialize_playstate(song).current_key, STARTING_KEY);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// undoing an edit made in another section reopens that section
void ArrangementTests::test_undo_reopens_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 1, SECTION_CHORDS_COLUMN);
  auto& model = get_model(switch_table);
  QVERIFY(model.setData(
      model.index(0, static_cast<int>(TimelineColumn::beats_column)),
      QVariant::fromValue(Rational(2)), Qt::EditRole));
  QCOMPARE(song.timeline.at(0).beats, Rational(2));

  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 0, SECTION_CHORDS_COLUMN);
  QCOMPARE(song.section_number, 0);

  window_body.undo_stack.undo();
  QCOMPARE(song.section_number, 1);
  QCOMPARE(switch_table.delegate.current_row_type, RowType::timeline_type);
  QCOMPARE(song.timeline.at(0).beats, Rational(1));
  QCOMPARE(get_section_timeline(song, 0).size(), 5);

  window_body.undo_stack.redo();
  QCOMPARE(song.timeline.at(0).beats, Rational(2));

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// a new arrangement row plays the open section
void ArrangementTests::test_arrangement_insert() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 2, SECTION_CHORDS_COLUMN);
  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 2, 0);
  main_window.song_menu_bar.edit_menu.insert_menu.insert_after_action.trigger();
  QCOMPARE(get_arrangement_section_names(song),
           QStringList({"A", "B", "A", "C"}));
  QCOMPARE(get_arranged_timeline(song).size(), 5 + 1 + 5 + 2);

  auto& model = get_model(switch_table);
  QVERIFY(model.setData(model.index(3, ARRANGEMENT_SECTION_COLUMN),
                        QString("B"), Qt::EditRole));
  QCOMPARE(song.arrangement.at(3).section_name, QString("B"));
  QCOMPARE(model.index(3, ARRANGEMENT_CHORDS_COLUMN).data().toInt(), 1);
  maybe_switch_back_to_timeline(main_window, RowType::arrangement_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_arrangement_interval_button() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 1, ARRANGEMENT_INTERVAL_COLUMN);
  window_body.controls_column.octave_row.plus_button.click();
  QCOMPARE(song.arrangement.at(1).modulation.interval, Interval(Rational(2)));
  QVERIFY(get_model(switch_table)
              .index(1, ARRANGEMENT_INTERVAL_COLUMN)
              .data(Qt::StatusTipRole)
              .toString()
              .startsWith("Key "));
  window_body.undo_stack.undo();
  QCOMPARE(song.arrangement.at(1).modulation.interval, Interval());
  maybe_switch_back_to_timeline(main_window, RowType::arrangement_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// arrangement rows copied before their section was removed can't be pasted
void ArrangementTests::test_paste_missing_section() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 1, ARRANGEMENT_SECTION_COLUMN);
  edit_menu.copy_action.trigger();
  edit_menu.paste_menu.paste_after_action.trigger();
  QCOMPARE(get_arrangement_section_names(song),
           QStringList({"A", "B", "B", "A"}));
  window_body.undo_stack.undo();

  select_cell(switch_table, 1, 0);
  edit_menu.remove_rows_action.trigger();
  switch_to(main_window, RowType::section_type, -1);
  select_cell(switch_table, 1, SECTION_NAME_COLUMN);
  edit_menu.remove_rows_action.trigger();
  QCOMPARE(song.sections.size(), 2);

  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 0, 0);
  close_message_later(main_window, waiting_for_message,
                      "Section \"B\" doesn't exist");
  edit_menu.paste_menu.paste_after_action.trigger();
  QCOMPARE(get_arrangement_section_names(song), QStringList({"A", "A"}));
  maybe_switch_back_to_timeline(main_window, RowType::arrangement_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_play_arrangement() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 1, 0);
  static const auto COMMA = 81.0 / 80.0;
  const auto& play_state = window_body.player.play_state;
  // B plays after A has drifted a comma
  play_menu.play_action.trigger();
  QCOMPARE(play_state.current_key, STARTING_KEY * COMMA);
  // and A drifts again after it
  play_menu.play_to_end_action.trigger();
  QCOMPARE(play_state.current_key, STARTING_KEY * COMMA * COMMA);
  play_menu.stop_playing_action.trigger();
  maybe_switch_back_to_timeline(main_window, RowType::arrangement_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// viewing one voice keeps viewing it in other sections
void ArrangementTests::test_voice_view_across_sections() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& song = window_body.song;
  open_text(main_window,
            make_song_text(make_section("A", make_chord()) +
                           make_section("B", make_chord(1, 1, "Q") +
                                                 make_chord(1, 1, "P"))));
  show_voice(main_window, VoiceFilter{.is_pitched = true, .voice_name = "P"});

  switch_to(main_window, RowType::section_type, -1);
  double_click_cell(switch_table, 1, SECTION_CHORDS_COLUMN);
  QCOMPARE(window_body.table_with_heading.heading.text(),
           QString("Section B for P"));
  QVERIFY(song.voice_filter.has_value());
  // B's first chord stays, though it has no notes for P
  QCOMPARE(song.timeline.size(), 2);
  QCOMPARE(song.timeline.at(0).pitched_notes.size(), 0);
  QCOMPARE(get_full_timeline(song).at(0).pitched_notes.size(), 1);
  // A keeps every voice's notes
  QCOMPARE(get_full_sections(song).at(0).timeline.size(), 1);
  show_voice(main_window, std::nullopt);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// the piano roll draws every chord the arrangement plays, fading the ones
// outside the open section, where it opened
void ArrangementTests::test_piano_roll_draws_arrangement() {
  const auto& notes_scene = main_window.piano_roll_widget.notes_scene;
  open_text(main_window, make_three_section_text());

  // A, B, A
  QCOMPARE(notes_scene.note_events.size(), 5 + 1 + 5);
  QCOMPARE(notes_scene.shown_song.open_chord_number, 0);
  QCOMPARE(notes_scene.row_start_times.at(6), 6 * BEAT_MILLISECONDS);
  QCOMPARE(get_bar_alpha(notes_scene, 0), OPAQUE_ALPHA);
  QCOMPARE_LT(get_bar_alpha(notes_scene, 5), OPAQUE_ALPHA);
  QCOMPARE_LT(get_bar_alpha(notes_scene, 6), OPAQUE_ALPHA);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// opening the second A shows its chords at their time in the song
void ArrangementTests::test_piano_roll_open_instance() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& notes_scene = main_window.piano_roll_widget.notes_scene;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  double_click_cell(switch_table, 2, ARRANGEMENT_CHORDS_COLUMN);
  QCOMPARE(notes_scene.shown_song.open_chord_number, 6);
  QCOMPARE_LT(get_bar_alpha(notes_scene, 0), OPAQUE_ALPHA);
  QCOMPARE(get_bar_alpha(notes_scene, 6), OPAQUE_ALPHA);

  // the open section's first chord, where the second A plays it
  select_cell(switch_table, 0, 0);
  QVERIFY(is_bar_highlighted(notes_scene, 6));
  QVERIFY(!is_bar_highlighted(notes_scene, 0));
  QCOMPARE(notes_scene.playhead_milliseconds.value_or(-1),
           6 * BEAT_MILLISECONDS);
  // status tips give the time in the song
  QVERIFY(get_model(switch_table)
              .index(0, 0)
              .data(Qt::StatusTipRole)
              .toString()
              .contains("Start at 3600 ms"));

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// selecting arrangement rows selects their chords in the piano roll
void ArrangementTests::test_piano_roll_arrangement_selection() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  const auto& notes_scene = main_window.piano_roll_widget.notes_scene;
  open_text(main_window, make_three_section_text());

  switch_to(main_window, RowType::arrangement_type, -1);
  select_cell(switch_table, 1, 0);
  QVERIFY(is_bar_highlighted(notes_scene, 5));
  QVERIFY(!is_bar_highlighted(notes_scene, 4));
  QVERIFY(!is_bar_highlighted(notes_scene, 6));
  QCOMPARE(notes_scene.playhead_milliseconds.value_or(-1),
           5 * BEAT_MILLISECONDS);
  maybe_switch_back_to_timeline(main_window, RowType::arrangement_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// double clicking a note in another section opens that section where the
// arrangement plays it, and the note's chord
void ArrangementTests::test_piano_roll_double_click_other_instance() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& notes_scene = main_window.piano_roll_widget.notes_scene;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());

  // the second A's second chord
  const auto& note_bar = get_reference(notes_scene.note_bars.at(7));
  auto& view = notes_scene.view;
  const auto view_position =
      view.mapFromScene(note_bar.sceneBoundingRect().center());
  QMouseEvent double_click(
      QEvent::MouseButtonDblClick, QPointF(view_position),
      QPointF(get_reference(view.viewport()).mapToGlobal(view_position)),
      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
  notes_scene.eventFilter(view.viewport(), &double_click);

  QCOMPARE(song.section_number, 0);
  QCOMPARE(song.arrangement_row_number, 2);
  QCOMPARE(switch_table.delegate.current_row_type, RowType::pitched_note_type);
  QCOMPARE(get_parent_chord_number(switch_table), 1);
  QCOMPARE(notes_scene.shown_song.open_chord_number, 6);
  maybe_switch_back_to_timeline(main_window, RowType::pitched_note_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// playing to the end of a section's timeline goes on through the rest of
// the arrangement
void ArrangementTests::test_play_to_end_through_arrangement() {
  static const auto COMMA = 81.0 / 80.0;
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  const auto& notes_scene = main_window.piano_roll_widget.notes_scene;
  auto& play_menu = main_window.song_menu_bar.play_menu;
  open_text(main_window, make_three_section_text());

  select_cell(switch_table, 4, 0);
  play_menu.play_to_end_action.trigger();
  QCOMPARE(window_body.player.play_state.current_key,
           STARTING_KEY * COMMA * COMMA);
  QCOMPARE(notes_scene.playhead_end_milliseconds, 11 * BEAT_MILLISECONDS);
  play_menu.stop_playing_action.trigger();

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// like at the end of the song, editing a section's last chord with "Keep
// later" on has nothing after it in the section to keep, so it changes the
// sections after it, without warning
void ArrangementTests::test_keep_later_at_section_end() {
  static const auto COMMA = 81.0 / 80.0;
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& edit_menu = main_window.song_menu_bar.edit_menu;
  const auto& song = window_body.song;
  open_text(main_window, make_three_section_text());
  edit_menu.keep_later_modulation_action.setChecked(true);
  edit_menu.keep_later_timing_action.setChecked(true);

  auto& model = get_model(switch_table);
  QVERIFY(model.setData(
      model.index(4, static_cast<int>(TimelineColumn::interval_column)),
      QVariant::fromValue(Interval(Rational(2, 5))), Qt::EditRole));
  QVERIFY(model.setData(
      model.index(4, static_cast<int>(TimelineColumn::beats_column)),
      QVariant::fromValue(Rational(2)), Qt::EditRole));
  // B starts a beat later, and an octave lower than it did
  QCOMPARE(get_arrangement_play_state(song, 1).current_key,
           STARTING_KEY * COMMA / 2);
  QCOMPARE(get_arrangement_play_state(song, 1).current_time,
           6 * BEAT_MILLISECONDS);

  edit_menu.keep_later_modulation_action.setChecked(false);
  edit_menu.keep_later_timing_action.setChecked(false);
  open_file(main_window, test_dir.filePath("test_song.justly"));
}

void ArrangementTests::test_section_status_data() {
  static const auto BIG_PRIME_1 = 997;
  static const auto BIG_PRIME_2 = 991;
  static const auto MANY_CHORDS = 10;
  QTest::addColumn<QList<Chord>>("timeline");
  QTest::addColumn<QString>("status");

  QTest::newRow("empty") << QList<Chord>()
                         << "Interval 1 (0 cents); Velocity ratio 1; Tempo "
                            "ratio 1; 0 beats at the starting tempo";

  QList<Chord> comma_timeline;
  for (const auto& ratio : {Rational(3, 2), Rational(3, 4), Rational(3, 2),
                            Rational(3, 4), Rational(4, 5)}) {
    Chord chord;
    chord.modulation.interval = Interval(ratio);
    comma_timeline.push_back(chord);
  }
  QTest::newRow("comma") << comma_timeline
                         << "Interval 81/5o-4 (+22 cents); Velocity ratio 1; "
                            "Tempo ratio 1; 5 beats at the starting tempo";

  // twice as fast, then back: the first beat only takes half a starting beat
  Chord fast_chord;
  fast_chord.modulation.tempo_ratio = Rational(2);
  fast_chord.modulation.velocity_ratio = Rational(3, 2);
  Chord slow_chord;
  slow_chord.modulation.tempo_ratio = Rational(1, 2);
  QTest::newRow("tempo") << QList<Chord>({fast_chord, slow_chord})
                         << "Interval 1 (0 cents); Velocity ratio 3/2; Tempo "
                            "ratio 1; 3/2 beats at the starting tempo";

  Chord big_chord;
  big_chord.modulation.interval = Interval(Rational(BIG_PRIME_1, BIG_PRIME_2));
  QTest::newRow("too big to write")
      << QList<Chord>(MANY_CHORDS, big_chord)
      << "Interval ≈ +105 cents; Velocity ratio 1; Tempo ratio 1; 10 beats at "
         "the starting tempo";
}

void ArrangementTests::test_section_status() {
  QFETCH(const QList<Chord>, timeline);
  QFETCH(const QString, status);
  QCOMPARE(get_section_status(timeline), status);
}

// the sections table's status tips count the open section's chords too
void ArrangementTests::test_sections_table_status() {
  auto& switch_table = main_window.window_body.table_with_heading.switch_table;
  open_text(main_window, make_three_section_text());
  switch_to(main_window, RowType::section_type, -1);
  QCOMPARE(get_model(switch_table)
               .index(0, SECTION_NAME_COLUMN)
               .data(Qt::StatusTipRole)
               .toString(),
           QString("Interval 81/5o-4 (+22 cents); Velocity ratio 1; Tempo "
                   "ratio 1; 5 beats at the starting tempo"));
  maybe_switch_back_to_timeline(main_window, RowType::section_type);

  open_file(main_window, test_dir.filePath("test_song.justly"));
}

QTEST_MAIN(ArrangementTests)
