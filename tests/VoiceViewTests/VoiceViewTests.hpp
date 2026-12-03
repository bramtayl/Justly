#pragma once

#include "TestFixture.hpp"

struct VoiceViewTests : public TestFixture {
  Q_OBJECT
 private slots:
  void init();
  void test_voice_rows();
  void test_unpitched_voice_rows();
  void test_unchanged_merge();
  void test_notes_show_only_voice();
  void test_ripple_moves_later_chords();
  void test_new_onset_splits_chord();
  void test_chord_without_voice_notes_merges();
  void test_insert_starts_voice_note();
  void test_past_modulation_rejected();
  void test_modulations_read_only();
  void test_keep_later_timing();
  void test_keep_later_timing_voice();
  void test_undo_returns_to_view();
  void test_save_while_viewing();
  void test_rename_viewed_voice();
  void test_remove_viewed_voice();
  void test_voices_panel();
  void test_several_voices_rows();
  void test_several_pitched_voices();
  void test_rename_one_of_several_voices();
  void test_remove_one_of_several_voices();
};
