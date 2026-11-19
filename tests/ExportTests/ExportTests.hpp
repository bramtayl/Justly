#pragma once

#include "TestFixture.hpp"

struct ExportTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_export_via_dialog();
  void test_export_unwritable_path();
  void test_export_write_error();
  void test_file_dialog_cleanup();
};
