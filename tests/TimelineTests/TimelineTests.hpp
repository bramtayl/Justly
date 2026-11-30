#pragma once

#include "TestFixture.hpp"

struct TimelineTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_modulates();
  void test_set_cell_modulates();
  void test_delete_cells_stops_modulating();
  void test_interval_button();
  void test_save_modulations();
  void test_grouped_header();
  void test_keep_later_modulation_edit();
  void test_keep_later_modulation_remove();
  void test_keep_later_modulation_paste_insert();
  void test_keep_later_modulation_out_of_range();
};
