#pragma once

#include "TestFixture.hpp"

struct IOTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_file_dialog_reject_data();
  void test_file_dialog_reject();
  void test_open_via_dialog();
  void test_save_escapes_text();
  void test_import_via_dialog();
  static void test_open_asks_to_discard_changes_data();
  void test_open_asks_to_discard_changes();
  static void test_fluid_driver_move_assign();
  static void test_xml_bytes_size_is_safe_data();
  static void test_xml_bytes_size_is_safe();
  void test_get_share_file_existing() const;
  void test_get_missing_share_files() const;
  static void test_open_error_data();
  void test_open_error();
  void test_open_or_import();
  void test_file_opener();
};
