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
  // for the selected chords
  QAction modulate_action;
  QAction remove_modulations_action;
  // whether timeline edits keep the timing of the chords after them
  QAction keep_later_timing_action;

  explicit EditMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(EditMenu)
};
