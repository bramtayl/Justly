#include "common/helpers.hpp"

#include <QtCore/QItemSelectionModel>
#include <QtGui/QGuiApplication>
#include <QtGui/QUndoStack>

auto to_int(const double value) -> int {
  return static_cast<int>(std::round(value));
}

auto get_pitched(const bool is_pitched) -> const char* {
  return is_pitched ? QT_TRANSLATE_NOOP("QObject", "pitched")
                    : QT_TRANSLATE_NOOP("QObject", "unpitched");
}

auto get_clipboard() -> QClipboard& {
  return get_reference(QGuiApplication::clipboard());
}

void clear_and_clean(QUndoStack& undo_stack) {
  undo_stack.clear();
  undo_stack.setClean();
}

void maybe_push(QUndoStack& undo_stack, QUndoCommand* const undo_command) {
  if (undo_command != nullptr) {
    undo_stack.push(undo_command);
  }
}

auto get_number_of_rows(const QItemSelectionRange& range) -> int {
  Q_ASSERT(range.isValid());
  return range.bottom() - range.top() + 1;
}

auto make_range(QAbstractItemModel& model, const int first_row_number,
                const int number_of_rows, const int left_column,
                const int right_column) -> QItemSelectionRange {
  return {model.index(first_row_number, left_column),
          model.index(first_row_number + number_of_rows - 1, right_column)};
}

auto get_share_folder() -> QDir {
  QDir folder(QCoreApplication::applicationDirPath());
  folder.cdUp();
  folder.cd(JUSTLY_SHARE_SUB_FOLDER);
  return folder;
}

auto get_share_file(const char* file_name) -> std::string {
  static const auto share_folder = get_share_folder();
  const auto result_file = share_folder.filePath(file_name);
  // main checks the bundled files exist before anything uses them
  Q_ASSERT(QFile::exists(result_file));
  return result_file.toStdString();
}

auto get_missing_share_files(const QList<const char*>& file_names)
    -> QStringList {
  const auto share_folder = get_share_folder();
  QStringList missing_files;
  for (const auto* const file_name : file_names) {
    const auto file = share_folder.filePath(file_name);
    if (!QFile::exists(file)) {
      missing_files.append(file);
    }
  }
  return missing_files;
}
