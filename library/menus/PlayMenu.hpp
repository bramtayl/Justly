#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMenu>

#include "models/TableSelection.hpp"

struct WindowBody;

[[nodiscard]] auto get_play_selection(const WindowBody& window_body)
    -> TableSelection;

struct PlayMenu : public QMenu {
  QAction play_action;
  QAction play_to_end_action;
  QAction stop_playing_action;

  explicit PlayMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(PlayMenu)
};
