#pragma once

#include "TestFixture.hpp"

struct VoiceTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_voice_error_data();
  void test_voice_error();
  static void test_edit_rejected_data();
  void test_edit_rejected();
  static void test_remove_voice_reassigns_notes_data();
  void test_remove_voice_reassigns_notes();
  void test_remove_voice_row_consistent_during_warning();
  static void test_remove_last_voice_disables_action_data();
  void test_remove_last_voice_disables_action();
  static void test_paste_stale_voice_data();
  void test_paste_stale_voice();
  static void test_paste_voice_after_insert_data();
  void test_paste_voice_after_insert();
  static void test_paste_voice_after_remove_data();
  void test_paste_voice_after_remove();
  static void test_paste_chord_voice_after_insert_data();
  void test_paste_chord_voice_after_insert();
  static void test_paste_unknown_voice_data();
  void test_paste_unknown_voice();
  static void test_voice_name_delete_disabled_data();
  void test_voice_name_delete_disabled();
  static void test_insert_voice_unique_name_data();
  void test_insert_voice_unique_name();
  static void test_paste_voice_name_rejected_data();
  void test_paste_voice_name_rejected();
  static void test_voice_velocity_ratio_data();
  void test_voice_velocity_ratio();
  static void test_voice_velocity_ratio_cells_data();
  void test_voice_velocity_ratio_cells();
  static void test_set_voice_name_data();
  void test_set_voice_name();
  static void test_rename_voice_renames_notes_data();
  void test_rename_voice_renames_notes();
  static void test_voice_paste_insert_disabled_data();
  void test_voice_paste_insert_disabled();
};
