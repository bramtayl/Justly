#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMenu>

struct WindowBody;

struct PasteMenu : public QMenu {
  QAction paste_over_action;
  QAction paste_into_start_action;
  QAction paste_after_action;

  explicit PasteMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(PasteMenu)
};
