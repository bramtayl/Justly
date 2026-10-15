#include "widgets/MainWindow.hpp"

#include <QtCore/QTimer>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QStatusBar>

#include "actions/replace_table.hpp"
#include "column_numbers/ChordColumn.hpp"
#include "io/musicxml_import.hpp"
#include "io/song_file.hpp"
#include "menus/SongMenuBar.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "rows/PitchedNote.hpp"
#include "rows/PitchedVoice.hpp"
#include "rows/UnpitchedNote.hpp"
#include "rows/UnpitchedVoice.hpp"
#include "widgets/SwitchColumn.hpp"
#include "widgets/SwitchTable.hpp"

namespace {

// switching tables isn't undoable, since it doesn't change the song, but
// the piano roll still has to redraw, since it only shows the current chord
// while editing that chord's notes
void show_table(SongMenuBar& song_menu_bar, WindowBody& window_body,
                const RowType new_row_type, const int new_chord_number,
                PianoRollWidget& piano_roll_widget,
                const int new_note_number = -1) {
  replace_table(song_menu_bar, window_body, new_row_type, new_chord_number,
                piano_roll_widget, new_note_number);
  rebuild_piano_roll_scene(piano_roll_widget);
}

void connect_show_rows(RowsModelBase& rows_model, QObject& context,
                       SongMenuBar& song_menu_bar, WindowBody& window_body,
                       PianoRollWidget& piano_roll_widget,
                       const RowType row_type) {
  QObject::connect(
      &rows_model, &RowsModelBase::show_rows_requested, &context,
      [&song_menu_bar, &window_body, &piano_roll_widget,
       row_type](const int chord_number) -> auto {
        const auto& switch_table = window_body.switch_column.switch_table;
        // don't reset the table, and its selection, if it's already shown
        if (switch_table.delegate.current_row_type != row_type ||
            get_parent_chord_number(switch_table) != chord_number) {
          // the undo stack redraws the piano roll after the command finishes
          replace_table(song_menu_bar, window_body, row_type, chord_number,
                        piano_roll_widget);
        }
      });
}

void connect_switch_to_table(QAction& action, QObject& context,
                             SongMenuBar& song_menu_bar,
                             WindowBody& window_body,
                             PianoRollWidget& piano_roll_widget,
                             const RowType row_type) {
  QObject::connect(
      &action, &QAction::triggered, &context,
      [&song_menu_bar, &window_body, &piano_roll_widget, row_type]() -> auto {
        show_table(song_menu_bar, window_body, row_type, -1, piano_roll_widget);
      });
}

void connect_navigate_chord_action(QAction& action, QObject& context,
                                   SongMenuBar& song_menu_bar,
                                   WindowBody& window_body,
                                   PianoRollWidget& piano_roll_widget,
                                   const int delta) {
  QObject::connect(
      &action, &QAction::triggered, &context,
      [&song_menu_bar, &window_body, &piano_roll_widget, delta]() -> auto {
        const auto& switch_table = window_body.switch_column.switch_table;
        show_table(
            song_menu_bar, window_body, switch_table.delegate.current_row_type,
            get_parent_chord_number(switch_table) + delta, piano_roll_widget);
      });
}

// asks to discard unsaved changes, then loads the chosen file with load
void connect_load_action(QAction& action, MainWindow& main_window,
                         const QString& caption, const QString& filter,
                         const QString& suffix,
                         auto (*load)(MainWindow&, const QString&)->bool) {
  QObject::connect(&action, &QAction::triggered, &main_window,
                   [&main_window, caption, filter, suffix, load]() -> auto {
                     auto& window_body = main_window.window_body;
                     if (!can_discard_changes(window_body)) {
                       return;
                     }
                     const auto maybe_file =
                         maybe_choose_file(window_body, caption, filter,
                                           QFileDialog::AcceptOpen, suffix);
                     if (maybe_file.has_value()) {
                       load(main_window, *maybe_file);
                     }
                   });
}

}  // namespace

MainWindow::MainWindow()
    : window_body(*(new WindowBody)),
      song_menu_bar(*(new SongMenuBar(window_body))),
      piano_roll_widget(*(new PianoRollWidget(window_body))),
      piano_roll_dock(*(new QDockWidget(MainWindow::tr("Piano Roll"), this))) {
  setWindowIcon(QIcon(QString::fromStdString(get_share_file("Justly.svg"))));

  auto& switch_table = window_body.switch_column.switch_table;
  auto& undo_stack = window_body.undo_stack;

  get_reference(statusBar()).showMessage("");

  setWindowTitle("Justly");
  setCentralWidget(&window_body);
  setMenuBar(&song_menu_bar);
  resize(QSize(get_reference(QGuiApplication::primaryScreen())
                   .availableGeometry()
                   .size()
                   .width(),
               minimumSizeHint().height()));

  connect_show_rows(switch_table.chords_model, *this, song_menu_bar,
                    window_body, piano_roll_widget, RowType::chord_type);
  connect_show_rows(switch_table.pitched_notes_model, *this, song_menu_bar,
                    window_body, piano_roll_widget, RowType::pitched_note_type);
  connect_show_rows(switch_table.unpitched_notes_model, *this, song_menu_bar,
                    window_body, piano_roll_widget,
                    RowType::unpitched_note_type);
  connect_show_rows(switch_table.pitched_voices_model, *this, song_menu_bar,
                    window_body, piano_roll_widget,
                    RowType::pitched_voice_type);
  connect_show_rows(switch_table.unpitched_voices_model, *this, song_menu_bar,
                    window_body, piano_roll_widget,
                    RowType::unpitched_voice_type);

  connect_switch_to_table(song_menu_bar.view_menu.back_to_chords_action, *this,
                          song_menu_bar, window_body, piano_roll_widget,
                          RowType::chord_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_pitched_voices_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::pitched_voice_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_unpitched_voices_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::unpitched_voice_type);

  QObject::connect(
      &switch_table, &QAbstractItemView::doubleClicked, this,
      [this](const QModelIndex& index) -> auto {
        if (window_body.switch_column.switch_table.delegate.current_row_type ==
            RowType::chord_type) {
          const auto column = index.column();
          const auto is_pitched =
              column == static_cast<int>(ChordColumn::pitched_notes_column);
          if (is_pitched ||
              (column ==
               static_cast<int>(ChordColumn::unpitched_notes_column))) {
            show_table(song_menu_bar, window_body,
                       (is_pitched ? RowType::pitched_note_type
                                   : RowType::unpitched_note_type),
                       index.row(), piano_roll_widget);
          }
        }
      });

  connect_navigate_chord_action(song_menu_bar.view_menu.previous_chord_action,
                                *this, song_menu_bar, window_body,
                                piano_roll_widget, -1);
  connect_navigate_chord_action(song_menu_bar.view_menu.next_chord_action,
                                *this, song_menu_bar, window_body,
                                piano_roll_widget, 1);

  piano_roll_dock.setWidget(&piano_roll_widget);
  addDockWidget(Qt::BottomDockWidgetArea, &piano_roll_dock);
  piano_roll_dock.setVisible(false);

  auto& show_piano_roll_action = song_menu_bar.view_menu.show_piano_roll_action;
  QObject::connect(&show_piano_roll_action, &QAction::toggled, &piano_roll_dock,
                   &QDockWidget::setVisible);
  QObject::connect(&piano_roll_dock, &QDockWidget::visibilityChanged,
                   &show_piano_roll_action, &QAction::setChecked);

  QObject::connect(&song_menu_bar.view_menu.zoom_in_action, &QAction::triggered,
                   &piano_roll_widget,
                   [this]() -> auto { zoom_in_piano_roll(piano_roll_widget); });
  QObject::connect(&song_menu_bar.view_menu.zoom_out_action,
                   &QAction::triggered, &piano_roll_widget, [this]() -> auto {
                     zoom_out_piano_roll(piano_roll_widget);
                   });

  QObject::connect(
      &undo_stack, &QUndoStack::indexChanged, this,
      [this]() -> auto { rebuild_piano_roll_scene(piano_roll_widget); });

  connect_recovery_timer(window_body);

  connect_load_action(song_menu_bar.file_menu.open_action, *this,
                      MainWindow::tr("Open — Justly"),
                      MainWindow::tr("Justly song (*.justly)"), ".justly",
                      open_file);
  connect_load_action(song_menu_bar.file_menu.import_action, *this,
                      MainWindow::tr("Import MusicXML — Justly"),
                      MainWindow::tr("MusicXML file (*.musicxml *.mxl)"),
                      ".musicxml", import_musicxml);

  // double-clicking a note in the piano roll opens the pitched/unpitched
  // notes table for its chord, scrolled to and highlighting that note --
  // mirroring the chords table's own double-click-into-notes behavior
  QObject::connect(&piano_roll_widget, &PianoRollWidget::note_double_clicked,
                   this,
                   [this](const int chord_number, const int note_number,
                          const bool is_pitched) -> void {
                     show_table(song_menu_bar, window_body,
                                is_pitched ? RowType::pitched_note_type
                                           : RowType::unpitched_note_type,
                                chord_number, piano_roll_widget, note_number);
                   });

  // wires the piano roll's playhead animation to the existing Play/Stop
  // actions, since playback itself remains fire-and-forget (no
  // pause/resume, no "now playing" callback from FluidSynth) — the
  // playhead is driven purely by wall-clock elapsed time against the same
  // precomputed schedule bounds.
  auto& play_menu = song_menu_bar.play_menu;
  QObject::connect(
      &play_menu.play_action, &QAction::triggered, this, [this]() -> auto {
        const auto selection = get_play_selection(window_body);
        if (is_voice_type(selection.row_type)) {
          // voice audition/preview has no timeline position
          stop_piano_roll_playhead(piano_roll_widget);
          return;
        }
        const auto [baseline_ms, end_ms] =
            get_selection_time_bounds(window_body.song, selection);
        start_piano_roll_playhead(piano_roll_widget, baseline_ms, end_ms);
      });
  QObject::connect(
      &play_menu.play_to_end_action, &QAction::triggered, this,
      [this]() -> auto {
        const auto& song = window_body.song;
        const auto selection = get_play_selection(window_body);
        // play_to_end_action is disabled for voice rows; see
        // replace_table.cpp's update_actions
        Q_ASSERT(!is_voice_type(selection.row_type));
        const auto first_chord_number =
            selection.row_type == RowType::chord_type
                ? selection.first_row_number
                : selection.chord_number;
        const auto baseline_ms =
            get_selection_time_bounds(song, selection).first;
        // "play to end" always continues through every remaining chord in
        // full, regardless of note-row selection, so the end bound must
        // span the whole remaining song rather than just the selected notes
        const auto end_ms =
            get_chords_time_bounds(
                song, first_chord_number,
                static_cast<int>(song.chords.size()) - first_chord_number)
                .second;
        start_piano_roll_playhead(piano_roll_widget, baseline_ms, end_ms);
      });
  QObject::connect(
      &play_menu.stop_playing_action, &QAction::triggered, this,
      [this]() -> auto { stop_piano_roll_playhead(piano_roll_widget); });

  // start with one voice of each kind, for new notes to use
  undo_stack.push(make_insert_command(switch_table.pitched_voices_model, 0));
  undo_stack.push(make_insert_command(switch_table.unpitched_voices_model, 0));
  show_table(song_menu_bar, window_body, RowType::chord_type, -1,
             piano_roll_widget);
  clear_and_clean(undo_stack);
}

void MainWindow::closeEvent(QCloseEvent* close_event_pointer) {
  if (!can_discard_changes(window_body)) {
    get_reference(close_event_pointer).ignore();
    return;
  }
  remove_recovery_file();
  QMainWindow::closeEvent(close_event_pointer);
}

auto get_required_share_files() -> QList<const char*> {
  QList<const char*> file_names = {"Justly.svg",
                                   "MS_Basic.sf3",
                                   "song.xsd",
                                   // the other schemas include it
                                   "common.xsd",
                                   Chord::get_clipboard_schema(),
                                   PitchedNote::get_clipboard_schema(),
                                   PitchedVoice::get_clipboard_schema(),
                                   UnpitchedNote::get_clipboard_schema(),
                                   UnpitchedVoice::get_clipboard_schema(),
                                   "import_score.py"};
  const auto* const bundled_python = get_bundled_python();
  if (bundled_python != nullptr) {
    file_names.append(bundled_python);
  }
  return file_names;
}

void set_up() {
  LIBXML_TEST_VERSION

  // needed for QStandardPaths::AppDataLocation and QSettings (used by the
  // crash-recovery feature) to resolve to a stable, Justly-specific location
  QApplication::setOrganizationName("Justly");
  QApplication::setApplicationName("Justly");
  QApplication::setApplicationDisplayName("Justly");

  const QPixmap pixmap(get_share_file("Justly.svg").c_str());
  if (!pixmap.isNull()) {
    QApplication::setWindowIcon(QIcon(pixmap));
  }

  QMetaType::registerConverter<Rational, QString>(rational_to_qstring);
  QMetaType::registerConverter<Interval, QString>(interval_to_qstring);
}
