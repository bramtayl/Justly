#pragma once

#include "TestFixture.hpp"

struct SaveRecoveryTests : public TestFixture {
  Q_OBJECT
 private slots:
  void test_save();
  void test_save_error_does_not_lose_work();
  void test_recovery_removed_on_save_and_open();
  void test_save_backup_timer_debounce();
  void test_recovery_restore_accepted();
  void test_recovery_restore_declined();
  void test_recovery_no_prompt_when_missing();
  void test_recovery_restore_invalid_file();
  void test_close_event_discard_declined();
  void test_close_event_removes_recovery_file();
};
