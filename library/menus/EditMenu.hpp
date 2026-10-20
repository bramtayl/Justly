#pragma once

#include <QtCore/QCoreApplication>

#include "menus/InsertMenu.hpp"
#include "menus/PasteMenu.hpp"

struct EditMenu : public QMenu {
  QAction cut_action;
  QAction copy_action;
  PasteMenu paste_menu;
  InsertMenu insert_menu;
  QAction delete_cells_action;
  QAction remove_rows_action;

  explicit EditMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(EditMenu)
};
