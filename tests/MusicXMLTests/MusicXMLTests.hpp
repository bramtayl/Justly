#pragma once

#include "TestFixture.hpp"

struct MusicXMLTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_musicxml_data();
  void test_musicxml();
  static void test_musicxml_error_data();
  void test_musicxml_error();
  static void test_musicxml_inline_error_data();
  void test_musicxml_inline_error();
  void test_musicxml_schema_error();
  void test_musicxml_repeat_times();
  void test_musicxml_octave_change();
  void test_musicxml_transposed_key();
  static void test_musicxml_jumps_data();
  void test_musicxml_jumps();
  void test_musicxml_jump_in_one_part();
  void test_musicxml_tie_into_endings();
  void test_musicxml_ties_in_voices();
  static void test_musicxml_accidentals_data();
  void test_musicxml_accidentals();
  static void test_musicxml_note_words_data();
  void test_musicxml_note_words();
  void test_import_musicxml_voice_named_like_program();
  void test_import_musicxml_midi_program();
  void test_import_musicxml_tempo();
  static void test_repeats_keep_pitches_data();
  void test_repeats_keep_pitches();
  void test_repeat_from_another_key();
  void test_import_musicxml_unnamed_voice();
  void test_import_musicxml_duplicate_voice_names();
  void test_musicxml_endings();
  void test_measure_marks_data() const;
  static void test_measure_marks();
  void test_import_musicxml_after_editing_chord_notes();
  void test_open_after_editing_chord_notes_resets_menu();
  void test_open_action_enabled_outside_chords_view();
  void test_failed_import_does_not_reset_notes_view();
};
