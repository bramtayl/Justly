#include "TestFixture.hpp"

#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>
#include <QtGui/QClipboard>

#include "io/song_file.hpp"

TestFixture::TestFixture() {
  // redirects QStandardPaths::AppDataLocation (used by the crash-recovery
  // feature) away from the real per-user Justly data dir, so running tests
  // can't clobber a recovery file left behind by a real crashed session
  QStandardPaths::setTestModeEnabled(true);
  set_up();
  // ctest runs suites in parallel, as separate processes, so give each its
  // own AppDataLocation -- otherwise they race on the one recovery file
  QCoreApplication::setApplicationName(
      QFileInfo(QCoreApplication::applicationFilePath()).baseName());
  const auto fixture_file = test_dir.filePath("test_song.justly");
  // fail fast here instead of letting open_file's "Invalid XML file"
  // QMessageBox block forever with no user around to dismiss it
  Q_ASSERT(QFile::exists(fixture_file));
  open_file(main_window, fixture_file);

  QObject::connect(
      &unexpected_message_timer, &QTimer::timeout, this, [this]() -> auto {
        if (waiting_for_message) {
          return;
        }
        auto* const box_pointer = find_top_level_message_box();
        if (box_pointer == nullptr) {
          return;
        }
        const auto actual_text = box_pointer->text();
        box_pointer->close();
        QFAIL(qUtf8Printable(
            QString("Unexpected message box: %1").arg(actual_text)));
      });
  unexpected_message_timer.start(WAIT_TIME);
}

void TestFixture::init() { get_clipboard().clear(); }
