#include "widgets/MainWindow.hpp"

#include <QtCore/QTimer>
#include <QtGui/QActionGroup>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDockWidget>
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

// fills in the voice menu, which has to change whenever voices do
void fill_voice_menu(MainWindow& main_window) {
  auto& voice_menu = main_window.song_menu_bar.view_menu.voice_menu;
  voice_menu.clear();
  auto& action_group =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QActionGroup(&voice_menu));
  const auto& song = main_window.window_body.song;
  const auto add_voice_action =
      [&main_window, &voice_menu, &action_group, &song](
          const QString& text,
          const std::optional<VoiceFilter>& voice_filter) -> void {
    auto& action = get_reference(voice_menu.addAction(text));
    action.setCheckable(true);
    action.setChecked(song.voice_filter == voice_filter);
    action_group.addAction(&action);
    QObject::connect(&action, &QAction::triggered, &main_window,
                     [&main_window, voice_filter]() -> void {
                       show_voice(main_window, voice_filter);
                     });
  };
  add_voice_action(MainWindow::tr("&All voices"), std::nullopt);
  voice_menu.addSeparator();
  for (const auto& voice : song.pitched_voices) {
    add_voice_action(voice.name,
                     VoiceFilter{.is_pitched = true, .voice_name = voice.name});
  }
  voice_menu.addSeparator();
  for (const auto& voice : song.unpitched_voices) {
    add_voice_action(
        voice.name, VoiceFilter{.is_pitched = false, .voice_name = voice.name});
  }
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
      piano_roll_dock(*(new QDockWidget(MainWindow::tr("Piano Roll"), this))) {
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
          // while viewing one voice, only its kind of notes are shown
          const auto& voice_filter = window_body.song.voice_filter;
          const auto shows_kind = !voice_filter.has_value() ||
                                  voice_filter->is_pitched == is_pitched_notes;
          if ((is_pitched_notes || is_unpitched_notes) && shows_kind) {
            show_table(song_menu_bar, window_body,
                       (is_pitched_notes ? RowType::pitched_note_type
                                         : RowType::unpitched_note_type),
                       index.row(), piano_roll_widget);
          }
        }
      });

  QObject::connect(&song_menu_bar.view_menu.voice_menu, &QMenu::aboutToShow,
                   this, [this]() -> void { fill_voice_menu(*this); });
  fill_voice_menu(*this);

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

  // when a note is double clicked, open the notes table of its chord
  QObject::connect(&piano_roll_widget.notes_scene,
                   &NotesScene::note_double_clicked, this,
                   [this](const int chord_number, const int note_number,
                          const bool is_pitched) -> void {
                     show_table(song_menu_bar, window_body,
                                is_pitched ? RowType::pitched_note_type
                                           : RowType::unpitched_note_type,
                                chord_number, piano_roll_widget, note_number);
                   });

  auto& play_menu = song_menu_bar.play_menu;
  QObject::connect(
      &play_menu.play_action, &QAction::triggered, this, [this]() -> auto {
        play_selection(window_body, false);
        const auto selection = get_body_table_selection(window_body);
        // the piano roll only shows the open section's timeline
        if (!is_section_timeline_type(selection.row_type)) {
          stop_piano_roll_playhead(piano_roll_widget.notes_scene);
          return;
        }
        const auto [start_milliseconds, end_milliseconds] =
            get_selection_time_bounds(window_body.song, selection);
        start_piano_roll_playhead(piano_roll_widget.notes_scene,
                                  start_milliseconds, end_milliseconds);
      });
  QObject::connect(
      &play_menu.play_to_end_action, &QAction::triggered, this,
      [this]() -> auto {
        play_selection(window_body, true);
        const auto& song = window_body.song;
        const auto selection = get_body_table_selection(window_body);
        if (!is_section_timeline_type(selection.row_type)) {
          stop_piano_roll_playhead(piano_roll_widget.notes_scene);
          return;
        }
        const auto first_row_number =
            selection.row_type == RowType::timeline_type
                ? selection.first_row_number
                : selection.chord_number;
        const auto [start_milliseconds, end_milliseconds] =
            get_timeline_time_bounds(
                song, first_row_number,
                static_cast<int>(song.timeline.size()) - first_row_number);
        start_piano_roll_playhead(piano_roll_widget.notes_scene,
                                  start_milliseconds, end_milliseconds);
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
}
