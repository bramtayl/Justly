#pragma once

#include "TestFixture.hpp"

struct TimelineTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_no_modulation_shown();
  void test_modulate_and_remove();
  void test_set_cell_adds_modulation();
  void test_paste_no_modulation_removes_it();
  void test_delete_cells_keeps_modulation();
  void test_interval_button_skips_unmodulated();
  void test_save_default_modulation();
  void test_grouped_header();
  void test_modulation_actions_enabled();
};
