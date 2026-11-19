#pragma once

#include "TestFixture.hpp"

struct TableTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_column_count_data();
  void test_column_count();
  static void test_column_header_data();
  void test_column_header();
  static void test_copy_data();
  void test_copy();
  static void test_cut_data();
  void test_cut();
  static void test_delete_data();
  void test_delete();
  static void test_next_previous_data();
  void test_next_previous();
  void test_undo_shows_changed_rows();
  void test_double_click_outside_notes_columns();
  static void test_voice_cell_editors_data();
  void test_voice_cell_editors();
  void test_reconnecting_selection_model_does_not_duplicate_connections();
  void test_switching_tables_not_undoable();
  static void test_row_count_data();
  void test_row_count();
  static void test_row_header_data();
  void test_row_header();
  void test_starting_control_data();
  void test_starting_control();
  static void test_status_data();
  void test_status();
  static void test_set_value_data();
  void test_set_value();
  static void test_to_string_data();
  void test_to_string();
  static void test_unused_role_data();
  void test_unused_role();
};
