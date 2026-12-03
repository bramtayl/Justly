#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMainWindow>
#include <optional>

#include "song/Song.hpp"

struct PianoRollWidget;
struct SongMenuBar;
struct VoicesPanel;
struct WindowBody;

struct MainWindow : public QMainWindow {
 public:
  WindowBody& window_body;
  SongMenuBar& song_menu_bar;
  PianoRollWidget& piano_roll_widget;
  QDockWidget& piano_roll_dock;
  VoicesPanel& voices_panel;
  QDockWidget& voices_dock;

  explicit MainWindow();

  void closeEvent(QCloseEvent* close_event_pointer) override;

  Q_DECLARE_TR_FUNCTIONS(MainWindow)
};

[[nodiscard]] auto get_required_share_files() -> QList<const char*>;

void set_up();

// shows every voice's notes, or, with a voice_filter, only its voices', in the
// timeline. Not undoable, since it doesn't change the song
void show_voice(MainWindow& main_window,
                const std::optional<VoiceFilter>& voice_filter);
