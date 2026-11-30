#include "ArrangementTests.hpp"

#include <QtCore/QTemporaryDir>
#include <QtGui/QUndoStack>

#include "column_numbers/PitchedVoiceColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "song/Song.hpp"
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

QTEST_MAIN(ArrangementTests)
