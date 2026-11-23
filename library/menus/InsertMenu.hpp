#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMenu>

struct WindowBody;

// inserts a new row into the table currently shown
void add_insert_row(WindowBody& window_body, int row_number);

// inserts a new modulation into the timeline, which must be shown
void add_insert_modulation(WindowBody& window_body, int row_number);

// inserts one voice of each kind, for new notes to use
void add_default_voices(WindowBody& window_body);

struct InsertMenu : public QMenu {
  QAction insert_after_action;
  QAction insert_into_start_action;
  // only for the timeline; the actions above insert chords there
  QAction insert_modulation_after_action;
  QAction insert_modulation_into_start_action;

  explicit InsertMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(InsertMenu)
};
