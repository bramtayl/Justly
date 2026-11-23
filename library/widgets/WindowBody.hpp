#pragma once

#include <QtCore/QCoreApplication>
#include <QtGui/QUndoStack>

#include "song/Song.hpp"
#include "sound/Player.hpp"

struct ControlsColumn;
struct TableWithHeading;

struct WindowBody : public QWidget {
  Song song;
  Player player;
  QUndoStack undo_stack;
  QString current_file;
  QString current_folder;

  QTimer& save_backup_timer;

  TableWithHeading& table_with_heading;
  ControlsColumn& controls_column;

  explicit WindowBody();

  ~WindowBody() override;

  NO_MOVE_COPY(WindowBody)

  Q_DECLARE_TR_FUNCTIONS(WindowBody)
};

[[nodiscard]] auto get_row_after_selection(const WindowBody& window_body)
    -> int;
