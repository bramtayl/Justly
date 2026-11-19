#pragma once

#include <QtCore/QTimer>

#include "test_helpers.hpp"

// state and setup shared by every test suite. Each suite is its own QObject
// subclass in its own executable (one QTEST_MAIN per *_tests.cpp), so each
// gets a fresh MainWindow opened on the fixture song
struct TestFixture : public QObject {
  Q_OBJECT
 public:
  MainWindow main_window;
  QDir test_dir = get_share_folder();
  bool waiting_for_message = false;
  // watches for a QMessageBox that pops up while no test is expecting one
  // (via close_message_later) and fails fast instead of leaving it open --
  // QMessageBox::exec() runs a nested event loop, so this timer still fires
  // while a test is blocked waiting on it
  QTimer unexpected_message_timer;

  TestFixture();

  // QtTest finds init() through the meta-object, which includes base
  // classes, so it runs before every test in every suite
 private slots:
  // the OS clipboard is a process-global singleton that outlives any single
  // test, so a stale copy left over from an earlier test must not bleed into
  // a later test's paste
  static void init();
};
