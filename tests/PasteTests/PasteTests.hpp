#pragma once

#include "TestFixture.hpp"

struct PasteTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_insert_after_data();
  void test_insert_after();
  static void test_insert_into_data();
  void test_insert_into();
  static void test_paste_after_data();
  void test_paste_after();
  static void test_paste_error_data();
  void test_paste_error();
  static void test_paste_after_error_data();
  void test_paste_after_error();
  static void test_paste_into_data();
  void test_paste_into();
  static void test_remove_row_data();
  void test_remove_row();
  static void test_remove_rows_inside_selection_data();
  void test_remove_rows_inside_selection();
};
