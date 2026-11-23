#pragma once

#include "TestFixture.hpp"

struct TimelineTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_insert_modulation();
  void test_insert_modulation_only_in_timeline();
  static void test_paste_over_other_kind_data();
  void test_paste_over_other_kind();
  void test_delete_modulation_cells();
  void test_interval_button_skips_chords();
  void test_set_unused_cell_rejected();
  void test_modulations_take_no_time();
};
