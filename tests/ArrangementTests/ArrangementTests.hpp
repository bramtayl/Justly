#pragma once

#include "TestFixture.hpp"

struct ArrangementTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_open_sections();
  void test_old_timeline();
  void test_new_song();
  static void test_drift_repeats();
  static void test_arrangement_modulation();
  void test_save_sections();
  static void test_open_error_data();
  void test_open_error();
  void test_rename_voice_in_other_section();
  void test_remove_voice_in_other_section();
  void test_sections_table();
  void test_rename_section();
  static void test_rename_section_error_data();
  void test_rename_section_error();
  void test_insert_section();
  void test_remove_played_section();
  void test_remove_open_section();
  void test_open_section_from_arrangement();
  void test_undo_reopens_section();
  void test_arrangement_insert();
  void test_arrangement_interval_button();
  void test_paste_missing_section();
  void test_play_arrangement();
  void test_voice_view_across_sections();
  void test_piano_roll_draws_arrangement();
  void test_piano_roll_open_instance();
  void test_piano_roll_arrangement_selection();
  void test_piano_roll_double_click_other_instance();
  void test_play_to_end_through_arrangement();
  void test_keep_later_at_section_end();
  static void test_section_status_data();
  static void test_section_status();
  void test_sections_table_status();
};
