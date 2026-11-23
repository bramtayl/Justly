#include "PlaybackTests.hpp"

#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/PitchedVoiceColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "column_numbers/UnpitchedNoteColumn.hpp"
#include "column_numbers/UnpitchedVoiceColumn.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "piano_roll/NotesScene.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "sound/playback.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

void PlaybackTests::test_play_data() {
  add_table_columns();
  QTest::addColumn<int>("first_row_number");
  QTest::addColumn<int>("second_row_number");
  QTest::addColumn<int>("column_number");

  QTest::newRow("chords and modulations")
      << RowType::timeline_type << -1 << 0 << 3
      << static_cast<int>(TimelineColumn::interval_column);
  QTest::newRow("one chord")
      << RowType::timeline_type << -1 << 3 << 3
      << static_cast<int>(TimelineColumn::interval_column);
  QTest::newRow("two pitched notes")
      << RowType::pitched_note_type << 3 << 0 << 1
      << static_cast<int>(PitchedNoteColumn::voice_name_column);
  QTest::newRow("one pitched note")
      << RowType::pitched_note_type << 3 << 1 << 1
      << static_cast<int>(PitchedNoteColumn::voice_name_column);
  QTest::newRow("two unpitched notes")
      << RowType::unpitched_note_type << 3 << 0 << 1
      << static_cast<int>(
             UnpitchedNoteColumn::unpitched_note_voice_name_column);
  QTest::newRow("one unpitched note")
      << RowType::unpitched_note_type << 3 << 1 << 1
      << static_cast<int>(
             UnpitchedNoteColumn::unpitched_note_voice_name_column);
  QTest::newRow("two pitched voices")
      << RowType::pitched_voice_type << -1 << 0 << 1
      << static_cast<int>(PitchedVoiceColumn::instrument_column);
  QTest::newRow("one pitched voice")
      << RowType::pitched_voice_type << -1 << 1 << 1
      << static_cast<int>(PitchedVoiceColumn::instrument_column);
  QTest::newRow("two unpitched voices")
      << RowType::unpitched_voice_type << -1 << 0 << 1
      << static_cast<int>(UnpitchedVoiceColumn::midi_number_column);
  QTest::newRow("one unpitched voice")
      << RowType::unpitched_voice_type << -1 << 1 << 1
      << static_cast<int>(UnpitchedVoiceColumn::midi_number_column);
}

void PlaybackTests::test_play() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, first_row_number);
  QFETCH(const int, second_row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;
  auto& play_action = play_menu.play_action;

  switch_to(main_window, row_type, chord_number);

  auto& model = get_model(switch_table);
  get_selection_model(switch_table)
      .select(QItemSelection(model.index(first_row_number, column_number),
                             model.index(second_row_number, column_number)),
              SELECT_AND_CLEAR);
  play_action.trigger();
  // first cut off early
  play_action.trigger();
  // now play for a while
  QThread::msleep(WAIT_TIME);
  play_menu.stop_playing_action.trigger();

  maybe_switch_back_to_timeline(main_window, row_type);
}

void PlaybackTests::test_play_to_end_starts_playhead() {
  // regression test: "Play to end" is a separate action from "Play
  // selection" and must independently start the piano roll playhead
  // animation, not just trigger audio playback
  auto& window_body = main_window.window_body;
  auto& piano_roll_widget = main_window.piano_roll_widget;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;

  select_cell(switch_table, 0, 0);

  QVERIFY(!piano_roll_widget.notes_scene.playhead_active);
  play_menu.play_to_end_action.trigger();
  QVERIFY(piano_roll_widget.notes_scene.playhead_active);

  QThread::msleep(WAIT_TIME);
  play_menu.stop_playing_action.trigger();
  QVERIFY(!piano_roll_widget.notes_scene.playhead_active);
}

// unlike test_play, only exercises timeline_type/pitched_note_type/
// unpitched_note_type -- play_to_end_action has no voice_type branch, it
// Q_ASSERTs false for anything else
void PlaybackTests::test_play_to_end_data() {
  add_table_columns();
  QTest::addColumn<int>("row_number");
  QTest::addColumn<int>("column_number");

  QTest::newRow("chord") << RowType::timeline_type << -1 << 3
                         << static_cast<int>(TimelineColumn::interval_column);
  QTest::newRow("pitched note")
      << RowType::pitched_note_type << 3 << 1
      << static_cast<int>(PitchedNoteColumn::voice_name_column);
  QTest::newRow("unpitched note")
      << RowType::unpitched_note_type << 3 << 1
      << static_cast<int>(
             UnpitchedNoteColumn::unpitched_note_voice_name_column);
}

void PlaybackTests::test_play_to_end() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, row_number);
  QFETCH(const int, column_number);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;

  switch_to(main_window, row_type, chord_number);

  select_cell(switch_table, row_number, column_number);
  play_menu.play_to_end_action.trigger();
  QThread::msleep(WAIT_TIME);
  play_menu.stop_playing_action.trigger();

  maybe_switch_back_to_timeline(main_window, row_type);
}

// starting velocity 100 with a 2x note and/or voice velocity ratio exceeds
// MAX_VELOCITY (127), so playback must warn and abort instead of clamping. A
// 999x ratio gives 99900, past what a short holds, so the check has to happen
// before narrowing to the short FluidSynth takes
void PlaybackTests::test_play_velocity_error_data() {
  add_table_columns();
  QTest::addColumn<int>("velocity_numerator");
  QTest::addColumn<bool>("play_to_end");
  QTest::addColumn<QString>("error_message");

  QTest::newRow("play pitched note")
      << RowType::pitched_note_type << 0 << 2 << false
      << "Velocity 200 exceeds 127 for chord 1, pitched note 1";
  QTest::newRow("play unpitched note")
      << RowType::unpitched_note_type << 0 << 2 << false
      << "Velocity 200 exceeds 127 for chord 1, unpitched note 1";
  QTest::newRow("play pitched voice")
      << RowType::pitched_voice_type << -1 << 2 << false
      << "Velocity 200 exceeds 127 for pitched voice \"A\"";
  QTest::newRow("play unpitched voice")
      << RowType::unpitched_voice_type << -1 << 2 << false
      << "Velocity 200 exceeds 127 for unpitched voice \"D\"";
  QTest::newRow("play pitched note to end")
      << RowType::pitched_note_type << 0 << 2 << true
      << "Velocity 200 exceeds 127 for chord 1, pitched note 1";
  QTest::newRow("play unpitched note to end")
      << RowType::unpitched_note_type << 0 << 2 << true
      << "Velocity 200 exceeds 127 for chord 1, unpitched note 1";
  QTest::newRow("play pitched note past short")
      << RowType::pitched_note_type << 0 << 999 << false
      << "Velocity 99900 exceeds 127 for chord 1, pitched note 1";
  QTest::newRow("play unpitched voice past short")
      << RowType::unpitched_voice_type << -1 << 999 << false
      << "Velocity 99900 exceeds 127 for unpitched voice \"D\"";
}

void PlaybackTests::test_play_velocity_error() {
  QFETCH(const RowType, row_type);
  QFETCH(const int, chord_number);
  QFETCH(const int, velocity_numerator);
  QFETCH(const bool, play_to_end);
  QFETCH(const QString, error_message);

  const auto document =
      make_voice_song_document({"A"}, {"D"}, {{{0}, {0}}}, 100);
  add_velocity_ratio(get_first_row(document, "pitched_voices", "pitched_voice"),
                     velocity_numerator);
  add_velocity_ratio(
      get_first_row(document, "unpitched_voices", "unpitched_voice"),
      velocity_numerator);
  const auto song_text = document_to_qstring(document);

  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;

  open_text(main_window, song_text);
  switch_to(main_window, row_type, chord_number);
  select_cell(switch_table, 0, 0);

  close_message_later(main_window, waiting_for_message, error_message);
  (play_to_end ? play_menu.play_to_end_action : play_menu.play_action)
      .trigger();
  play_menu.stop_playing_action.trigger();

  maybe_switch_back_to_timeline(main_window, row_type);

  // restore the shared fixture
  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// every voice preview sounds for a second, so previewing more voices at once
// than there are MIDI channels leaves the last one with no free channel
void PlaybackTests::test_play_channel_exhausted() {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  auto& play_menu = main_window.song_menu_bar.play_menu;

  QList<QString> voice_names;
  for (auto voice_number = 0; voice_number <= NUMBER_OF_MIDI_CHANNELS;
       voice_number++) {
    voice_names.push_back(QString("Voice %1").arg(voice_number));
  }
  open_text(main_window, make_voice_song_xml(voice_names, {"D"}));

  switch_to(main_window, RowType::pitched_voice_type, -1);
  auto& model = get_model(switch_table);
  get_selection_model(switch_table)
      .select(QItemSelection(model.index(0, 0),
                             model.index(NUMBER_OF_MIDI_CHANNELS, 0)),
              SELECT_AND_CLEAR);

  close_message_later(main_window, waiting_for_message,
                      "More notes are sounding at once than there are "
                      "available MIDI channels");
  play_menu.play_action.trigger();
  play_menu.stop_playing_action.trigger();

  maybe_switch_back_to_timeline(main_window, RowType::pitched_voice_type);

  // restore the shared fixture
  open_file(main_window, test_dir.filePath("test_song.justly"));
}

// overlapping notes share a channel when program and pitch bend match, unless
// they're on the same key
void PlaybackTests::test_play_shares_channels() {
  static const auto NOTE_MILLISECONDS = 1000;
  static const auto SHARP_BEND = ZERO_PITCH_BEND + 100;
  static const auto MIDDLE_C = 60;
  static const auto OCTAVE = 12;
  static const auto THIRD = 4;
  static const auto FIFTH = 7;

  const auto& programs = get_some_programs(true);
  const auto& program = programs.at(0);
  const auto& other_program = programs.at(1);

  QList<ChannelState> channel_states(NUMBER_OF_MIDI_CHANNELS);
  const auto play = [&channel_states](const Program& note_program,
                                      const MidiPitch& pitch) -> int {
    const auto maybe_claim = claim_channel(channel_states, note_program, pitch,
                                           0, NOTE_MILLISECONDS);
    return maybe_claim.has_value() ? maybe_claim->channel_number : -1;
  };

  const auto channel_number = play(program, MidiPitch{MIDDLE_C});
  QVERIFY(channel_number >= 0);
  QCOMPARE(play(program, MidiPitch{MIDDLE_C + OCTAVE}), channel_number);
  QVERIFY(play(program, MidiPitch{MIDDLE_C}) != channel_number);
  QVERIFY(play(program, MidiPitch{MIDDLE_C + THIRD, SHARP_BEND}) !=
          channel_number);
  QVERIFY(play(other_program, MidiPitch{MIDDLE_C + FIFTH}) != channel_number);
}

// playing chords plays nothing if any note can't get a MIDI channel, whether
// it's pitched or unpitched
void PlaybackTests::test_play_chord_error_data() {
  QTest::addColumn<int>("number_of_pitched_notes");
  QTest::addColumn<int>("number_of_unpitched_notes");

  QTest::newRow("pitched") << NUMBER_OF_MIDI_CHANNELS + 1 << 0;
  QTest::newRow("unpitched") << NUMBER_OF_MIDI_CHANNELS << 1;
}

void PlaybackTests::test_play_chord_error() {
  QFETCH(const int, number_of_pitched_notes);
  QFETCH(const int, number_of_unpitched_notes);

  auto& window_body = main_window.window_body;
  auto& play_menu = main_window.song_menu_bar.play_menu;

  open_text(main_window,
            make_voice_song_xml({"A"}, {"D"},
                                {{QList<int>(number_of_pitched_notes, 0),
                                  QList<int>(number_of_unpitched_notes, 0)}}));
  select_cell(window_body.table_with_heading.switch_table, 0, 0);

  close_message_later(main_window, waiting_for_message,
                      "More notes are sounding at once than there are "
                      "available MIDI channels");
  play_menu.play_action.trigger();
  // checked before sending anything, so no channel was claimed
  QVERIFY(std::ranges::all_of(window_body.player.channel_states,
                              [](const ChannelState& state) -> bool {
                                return state.program_pointer == nullptr;
                              }));
  play_menu.stop_playing_action.trigger();

  // restore the shared fixture
  open_file(main_window, test_dir.filePath("test_song.justly"));
}

QTEST_MAIN(PlaybackTests)
