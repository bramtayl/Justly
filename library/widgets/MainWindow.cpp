#include "widgets/MainWindow.hpp"

#include <QtCore/QTimer>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>

#include "actions/SetTimeline.hpp"
#include "actions/replace_table.hpp"
#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/SectionColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "io/song_file.hpp"
#include "menus/InsertMenu.hpp"
#include "menus/SongMenuBar.hpp"
#include "piano_roll/NotesScene.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "rows/PitchedNote.hpp"
#include "rows/PitchedVoice.hpp"
#include "rows/UnpitchedNote.hpp"
#include "rows/UnpitchedVoice.hpp"
#include "sound/Player.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/VoicesPanel.hpp"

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
      &rows_model, &RowsModelBase::open_table_for_chord_number, &context,
      [&song_menu_bar, &window_body, &piano_roll_widget,
       row_type](const int chord_number) -> auto {
        const auto& switch_table = window_body.table_with_heading.switch_table;
        // don't reset the table, and its selection, if it's already shown
        if (switch_table.delegate.current_row_type != row_type ||
            get_parent_chord_number(switch_table) != chord_number) {
          replace_table(song_menu_bar, window_body, row_type, chord_number,
                        piano_roll_widget);
        }
      });
  QObject::connect(&rows_model, &RowsModelBase::reopen_table_for_chord_number,
                   &context,
                   [&song_menu_bar, &window_body, &piano_roll_widget,
                    row_type](const int chord_number) -> auto {
                     replace_table(song_menu_bar, window_body, row_type,
                                   chord_number, piano_roll_widget);
                   });
}

// views the voices checked in the voices panel, unless none are, which
// can't be shown, so the panel goes back to the voices being viewed
void show_checked_voices(MainWindow& main_window) {
  auto& voices_panel = main_window.voices_panel;
  if (has_checked_voice(voices_panel)) {
    show_voice(main_window, get_checked_filter(voices_panel));
  } else {
    fill_voices_panel(voices_panel, main_window.window_body.song);
  }
}

void connect_voices_panel(MainWindow& main_window) {
  auto& voices_panel = main_window.voices_panel;
  auto& voices_list = voices_panel.voices_list;
  QObject::connect(
      &voices_list, &QListWidget::itemChanged, &main_window,
      [&main_window]() -> void { show_checked_voices(main_window); });
  QObject::connect(&voices_list, &QListWidget::itemDoubleClicked, &main_window,
                   [&main_window, &voices_panel,
                    &voices_list](QListWidgetItem* item_pointer) -> void {
                     check_only_voice(voices_panel,
                                      voices_list.row(item_pointer));
                     show_checked_voices(main_window);
                   });
  QObject::connect(
      &voices_panel.show_all_button, &QPushButton::clicked, &main_window,
      [&main_window]() -> void { show_voice(main_window, std::nullopt); });

  // the voices, or the voices being viewed, may have changed
  const auto refill = [&main_window]() -> void {
    fill_voices_panel(main_window.voices_panel, main_window.window_body.song);
  };
  auto& window_body = main_window.window_body;
  QObject::connect(&window_body.undo_stack, &QUndoStack::indexChanged,
                   &main_window, refill);
  auto& switch_table = window_body.table_with_heading.switch_table;
  QObject::connect(&switch_table.pitched_voices_model,
                   &QAbstractItemModel::modelReset, &main_window, refill);
  QObject::connect(&switch_table.unpitched_voices_model,
                   &QAbstractItemModel::modelReset, &main_window, refill);

  auto& voices_dock = main_window.voices_dock;
  voices_dock.setWidget(&voices_panel);
  main_window.addDockWidget(Qt::RightDockWidgetArea, &voices_dock);
  voices_dock.setVisible(false);
  auto& show_voices_action =
      main_window.song_menu_bar.view_menu.show_voices_action;
  QObject::connect(&show_voices_action, &QAction::toggled, &voices_dock,
                   &QDockWidget::setVisible);
  QObject::connect(&voices_dock, &QDockWidget::visibilityChanged,
                   &show_voices_action, &QAction::setChecked);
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

// shows the timeline of section_number, played as arrangement_row_number
// plays it, or, if -1, as the arrangement first plays it
void show_section(MainWindow& main_window, const int section_number,
                  const int arrangement_row_number) {
  auto& window_body = main_window.window_body;
  auto& song = window_body.song;
  open_section(song, section_number, arrangement_row_number);
  reset_timeline_models(window_body.table_with_heading.switch_table, song);
  show_table(main_window.song_menu_bar, window_body, RowType::timeline_type, -1,
             main_window.piano_roll_widget);
}

void connect_navigate_chord_action(QAction& action, QObject& context,
                                   SongMenuBar& song_menu_bar,
                                   WindowBody& window_body,
                                   PianoRollWidget& piano_roll_widget,
                                   const int direction) {
  QObject::connect(
      &action, &QAction::triggered, &context,
      [&song_menu_bar, &window_body, &piano_roll_widget, direction]() -> auto {
        const auto& switch_table = window_body.table_with_heading.switch_table;
        show_table(song_menu_bar, window_body,
                   switch_table.delegate.current_row_type,
                   get_parent_chord_number(switch_table) + direction,
                   piano_roll_widget);
      });
}

}  // namespace

MainWindow::MainWindow()
    : window_body(*(new WindowBody)),
      song_menu_bar(*(new SongMenuBar(window_body))),
      piano_roll_widget(*(new PianoRollWidget(window_body))),
      piano_roll_dock(*(new QDockWidget(MainWindow::tr("Piano Roll"), this))),
      voices_panel(*(new VoicesPanel)),
      voices_dock(*(new QDockWidget(MainWindow::tr("Shown Voices"), this))) {
  setWindowIcon(QIcon(get_share_file("Justly.svg")));

  auto& switch_table = window_body.table_with_heading.switch_table;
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

  connect_show_rows(switch_table.timeline_model, *this, song_menu_bar,
                    window_body, piano_roll_widget, RowType::timeline_type);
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
  connect_show_rows(switch_table.sections_model, *this, song_menu_bar,
                    window_body, piano_roll_widget, RowType::section_type);
  connect_show_rows(switch_table.arrangement_model, *this, song_menu_bar,
                    window_body, piano_roll_widget, RowType::arrangement_type);

  connect_switch_to_table(song_menu_bar.view_menu.back_to_timeline_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::timeline_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_pitched_voices_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::pitched_voice_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_unpitched_voices_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::unpitched_voice_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_sections_action, *this,
                          song_menu_bar, window_body, piano_roll_widget,
                          RowType::section_type);
  connect_switch_to_table(song_menu_bar.view_menu.edit_arrangement_action,
                          *this, song_menu_bar, window_body, piano_roll_widget,
                          RowType::arrangement_type);

  QObject::connect(
      &switch_table, &QAbstractItemView::doubleClicked, this,
      [this](const QModelIndex& index) -> auto {
        const auto row_type = window_body.table_with_heading.switch_table
                                  .delegate.current_row_type;
        const auto column = index.column();
        const auto row_number = index.row();
        // double clicking a section's chords opens its timeline
        if (row_type == RowType::section_type &&
            column == static_cast<int>(SectionColumn::chords_column)) {
          show_section(*this, row_number, -1);
        } else if (row_type == RowType::arrangement_type &&
                   column ==
                       static_cast<int>(ArrangementColumn::chords_column)) {
          const auto& song = window_body.song;
          show_section(
              *this,
              get_section_number(song.sections,
                                 song.arrangement.at(row_number).section_name),
              row_number);
        } else if (row_type == RowType::timeline_type) {
          const auto is_pitched_notes =
              column == static_cast<int>(TimelineColumn::pitched_notes_column);
          const auto is_unpitched_notes =
              column ==
              static_cast<int>(TimelineColumn::unpitched_notes_column);
          // while viewing some voices, only their kinds of notes are shown
          const auto& voice_filter = window_body.song.voice_filter;
          const auto shows_kind =
              !voice_filter.has_value() ||
              !(is_pitched_notes ? voice_filter->pitched_voice_names
                                 : voice_filter->unpitched_voice_names)
                   .empty();
          if ((is_pitched_notes || is_unpitched_notes) && shows_kind) {
            show_table(song_menu_bar, window_body,
                       (is_pitched_notes ? RowType::pitched_note_type
                                         : RowType::unpitched_note_type),
                       index.row(), piano_roll_widget);
          }
        }
      });

  connect_voices_panel(*this);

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
                   &piano_roll_widget, [this]() -> auto {
                     zoom_in_piano_roll(piano_roll_widget.notes_scene);
                   });
  QObject::connect(&song_menu_bar.view_menu.zoom_out_action,
                   &QAction::triggered, &piano_roll_widget, [this]() -> auto {
                     zoom_out_piano_roll(piano_roll_widget.notes_scene);
                   });

  QObject::connect(
      &undo_stack, &QUndoStack::indexChanged, this,
      [this]() -> auto { rebuild_piano_roll_scene(piano_roll_widget); });

  connect_save_backup_timer(window_body);

  QObject::connect(
      &song_menu_bar.file_menu.open_action, &QAction::triggered, this,
      [this]() -> auto {
        if (!can_discard_changes(window_body)) {
          return;
        }
        const auto maybe_file = maybe_choose_file(
            window_body, MainWindow::tr("Open — Justly"),
            MainWindow::tr("Justly song or MusicXML file (*.justly *.musicxml "
                           "*.mxl);;Justly song (*.justly);;MusicXML file "
                           "(*.musicxml *.mxl)"),
            QFileDialog::AcceptOpen, ".justly");
        if (maybe_file.has_value()) {
          load_file(*this, *maybe_file);
        }
      });

  // when a note is double clicked, open the notes table of its chord, first
  // opening its section where the arrangement row plays it, if it's not
  // already open there
  QObject::connect(
      &piano_roll_widget.notes_scene, &NotesScene::note_double_clicked, this,
      [this](const int arrangement_row_number, const int chord_number,
             const int note_number, const bool is_pitched) -> void {
        auto& song = window_body.song;
        if (arrangement_row_number >= 0 &&
            arrangement_row_number != get_opening_arrangement_row(song)) {
          open_section(
              song,
              get_section_number(
                  song.sections,
                  song.arrangement.at(arrangement_row_number).section_name),
              arrangement_row_number);
          reset_timeline_models(window_body.table_with_heading.switch_table,
                                song);
        }
        show_table(song_menu_bar, window_body,
                   is_pitched ? RowType::pitched_note_type
                              : RowType::unpitched_note_type,
                   chord_number, piano_roll_widget, note_number);
      });

  auto& play_menu = song_menu_bar.play_menu;
  QObject::connect(&play_menu.play_action, &QAction::triggered, this,
                   [this]() -> auto {
                     play_selection(window_body, false);
                     start_piano_roll_playhead_for_selection(
                         piano_roll_widget.notes_scene,
                         get_body_table_selection(window_body), false);
                   });
  QObject::connect(&play_menu.play_to_end_action, &QAction::triggered, this,
                   [this]() -> auto {
                     play_selection(window_body, true);
                     start_piano_roll_playhead_for_selection(
                         piano_roll_widget.notes_scene,
                         get_body_table_selection(window_body), true);
                   });
  QObject::connect(&play_menu.stop_playing_action, &QAction::triggered, this,
                   [this]() -> auto {
                     stop_playing(window_body.player);
                     stop_piano_roll_playhead(piano_roll_widget.notes_scene);
                   });

  add_default_voices(window_body);
  show_table(song_menu_bar, window_body, RowType::timeline_type, -1,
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
  return {"Justly.svg", "MS_Basic.sf3", "song.xsd",
          // the other schemas include it
          "common.xsd", Chord::get_clipboard_schema(),
          PitchedNote::get_clipboard_schema(),
          PitchedVoice::get_clipboard_schema(),
          UnpitchedNote::get_clipboard_schema(),
          UnpitchedVoice::get_clipboard_schema(),
          ArrangementRow::get_clipboard_schema(),
          // musicxml.xsd imports xml.xsd and xlink.xsd
          "musicxml/musicxml.xsd", "musicxml/xml.xsd", "musicxml/xlink.xsd",
          "musicxml/container.xsd"};
}

void set_up() {
  LIBXML_TEST_VERSION

  // needed for QStandardPaths::AppDataLocation
  QApplication::setOrganizationName("Justly");
  QApplication::setApplicationName("Justly");
  QApplication::setApplicationDisplayName("Justly");

  const QPixmap pixmap(get_share_file("Justly.svg"));
  Q_ASSERT(!pixmap.isNull());
  QApplication::setWindowIcon(QIcon(pixmap));

  QMetaType::registerConverter<Rational, QString>(rational_to_qstring);
  QMetaType::registerConverter<Interval, QString>(interval_to_qstring);
}

void show_voice(MainWindow& main_window,
                const std::optional<VoiceFilter>& voice_filter) {
  auto& window_body = main_window.window_body;
  auto& song = window_body.song;
  show_full_timeline(window_body.table_with_heading.switch_table, song,
                     get_full_timeline(song), voice_filter, TableState());
  rebuild_piano_roll_scene(main_window.piano_roll_widget);
  fill_voices_panel(main_window.voices_panel, song);
}
