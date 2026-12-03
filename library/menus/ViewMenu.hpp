#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMenu>

struct ViewMenu : public QMenu {
  QAction back_to_timeline_action;
  QAction edit_pitched_voices_action;
  QAction edit_unpitched_voices_action;
  QAction edit_sections_action;
  QAction edit_arrangement_action;
  // shows the dock for viewing every voice, or some
  QAction show_voices_action;
  QAction previous_chord_action;
  QAction next_chord_action;
  QAction show_piano_roll_action;
  QAction zoom_in_action;
  QAction zoom_out_action;

  explicit ViewMenu();

  Q_DECLARE_TR_FUNCTIONS(ViewMenu)
};
