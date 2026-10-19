#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>

#include "common/helpers.hpp"
#include "io/FileOpener.hpp"
#include "io/song_file.hpp"
#include "widgets/MainWindow.hpp"

auto main(int number_of_arguments, char* arguments[]) -> int {
  QApplication const app(number_of_arguments, arguments);
  // some Linux platform theme plugins (e.g. GTK3) call setlocale(LC_ALL, "")
  // during QApplication construction, which can switch LC_NUMERIC to a
  // locale using a comma decimal separator; force it back to "C" so any
  // remaining locale-sensitive C calls stay consistent
  static_cast<void>(std::setlocale(  // NOLINT(concurrency-mt-unsafe)
      LC_NUMERIC, "C"));

  // check up front, so a broken installation fails here rather than the
  // first time something deep in the event loop needs a missing file
  const auto missing_files =
      get_missing_share_files(get_required_share_files());
  if (!missing_files.empty()) {
    QMessageBox::critical(
        nullptr, QCoreApplication::translate("main", "Missing resource files"),
        QCoreApplication::translate("main",
                                    "Justly is missing bundled files:\n%1")
            .arg(missing_files.join('\n')));
    return EXIT_FAILURE;
  }

  set_up();
  MainWindow main_window;
  main_window.show();

  // a file to open, e.g. from double-clicking a song, comes on the command
  // line on Linux and Windows, or in a file open event on macOS
  FileOpener file_opener(main_window);
  QApplication::instance()->installEventFilter(&file_opener);
  const auto command_line = QApplication::arguments();
  if (command_line.size() > 1) {
    file_opener.open(command_line.at(1));
  }

  maybe_restore_recovery(main_window);
  file_opener.start();
  return QApplication::exec();
}
