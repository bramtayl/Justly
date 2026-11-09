#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMenu>

#include "models/TableSelection.hpp"

struct WindowBody;

[[nodiscard]] auto get_body_table_selection(const WindowBody& window_body)
    -> TableSelection;

void play_selection(WindowBody& window_body, bool to_end);

struct PlayMenu : public QMenu {
  QAction play_action;
  QAction play_to_end_action;
  QAction stop_playing_action;

  PlayMenu();

  Q_DECLARE_TR_FUNCTIONS(PlayMenu)
};
