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
};
