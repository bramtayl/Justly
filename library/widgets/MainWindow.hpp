#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMainWindow>

struct PianoRollWidget;
struct SongMenuBar;
struct WindowBody;

struct MainWindow : public QMainWindow {
 public:
  WindowBody& window_body;
  SongMenuBar& song_menu_bar;
  PianoRollWidget& piano_roll_widget;
  QDockWidget& piano_roll_dock;

  explicit MainWindow();

  void closeEvent(QCloseEvent* close_event_pointer) override;

  Q_DECLARE_TR_FUNCTIONS(MainWindow)
};

[[nodiscard]] auto get_required_share_files() -> QList<const char*>;

void set_up();
