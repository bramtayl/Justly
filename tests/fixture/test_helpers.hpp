#pragma once

#include "io/XMLDocument.hpp"
#include "rows/RowType.hpp"
#include "widgets/MainWindow.hpp"
#include <QtCore/QItemSelectionModel>
#include <QtCore/QTimer>
#include <QtTest/QTest>
#include <QtWidgets/QMessageBox>

#include <string>
#include <utility>

class QAbstractItemModel;
class QAbstractItemView;
class QFileDialog;
class QPushButton;
class QUndoStack;

static const auto BIG_VELOCITY = 126;
static const auto PERCUSSION_ROWS = 16;
static const auto SALTARELLO_ROWS = 184;
static const auto MUSIC_XML_ROWS = 576;
static const auto NEW_GAIN_1 = 2;
static const auto NEW_GAIN_2 = 3;
static const auto RATIO_SHIFT_TIMES = 6;

static const auto SELECT_AND_CLEAR =
    QItemSelectionModel::Select | QItemSelectionModel::Clear;
static const auto STARTING_KEY_1 = 401.0;
static const auto STARTING_KEY_2 = 402.0;
static const auto STARTING_TEMPO_1 = 150.0;
static const auto STARTING_TEMPO_2 = 125.0;
static const auto STARTING_VELOCITY_1 = 70.0;
static const auto STARTING_VELOCITY_2 = 80.0;
static const auto WAIT_TIME = 500;

static const auto RECOVERY_PROMPT_TEXT =
    "Justly didn't close properly last time. Restore the unsaved work "
    "from your last session?";

static const auto A_MINUS_FREQUENCY = 217;
static const auto A_PLUS_FREQUENCY = 223;
static const auto A_FREQUENCY = 220;
static const auto B_FLAT_FREQUENCY = 233;
static const auto B_FREQUENCY = 247;
static const auto C_FREQUENCY = 262;
static const auto C_SHARP_FREQUENCY = 277;
static const auto D_FREQUENCY = 294;
static const auto E_FLAT_FREQUENCY = 311;
static const auto E_FREQUENCY = 330;
static const auto F_FREQUENCY = 349;
static const auto F_SHARP_FREQUENCY = 370;
static const auto G_FREQUENCY = 392;
static const auto A_FLAT_FREQUENCY = 415;

static const auto FIVE = 5;
static const auto SIX = 6;
static const auto SEVEN = 7;
static const auto EIGHT = 8;


auto get_model(QAbstractItemView& table) -> QAbstractItemModel&;

void double_click_cell(QAbstractItemView& table, int row_number,
                       int column_number);

void select_cell(QAbstractItemView& table, int row, int column);

void switch_to(MainWindow& main_window, RowType row_type, int chord_number);

void maybe_switch_back_to_timeline(MainWindow& main_window, RowType row_type);

void open_text(MainWindow& main_window, const QString& song_text);

// the name of voice_number in voice_names, or, past the end, a name no
// fixture voice has
auto get_fixture_voice_name(const QList<QString>& voice_names,
                            int voice_number) -> std::string;

// the first element child of node named field_name
auto get_xml_child(xmlNode& node, const char* field_name) -> xmlNode&;

// adds one <note_name> per voice number, each referencing a voice by name
void add_fixture_notes(xmlNode& chord_node, const char* notes_name,
                       const char* note_name,
                       const QList<QString>& voice_names,
                       const QList<int>& voice_numbers);

// a <song> with a fixed gain, key, and tempo, so each fixture only spells out
// the parts its test cares about
auto make_song_document(int starting_velocity) -> XMLDocument;

// builds a minimal <song> fixture with one pitched/unpitched voice per given
// name and, optionally, one <chord> per entry in chord_voice_numbers whose
// pitched/unpitched notes reference voices by number (first/second of the
// pair respectively), written out as that voice's name.
// Names are plain text; libxml2 escapes them.
// Instrument/percussion_set/midi_number are arbitrary, since no voice test
// asserts on them -- only on voice names, counts, and voice_numbers.
auto make_voice_song_document(
    const QList<QString>& pitched_voice_names,
    const QList<QString>& unpitched_voice_names,
    const QList<std::pair<QList<int>, QList<int>>>& chord_voice_numbers = {},
    int starting_velocity = 10) -> XMLDocument;

// the first <row_name> in the song's <rows_name>, for tests that add fields
// to it
auto get_first_row(const XMLDocument& document, const char* rows_name,
                   const char* row_name) -> xmlNode&;

// the first chord's first pitched note, for tests that add fields to it
auto get_first_pitched_note(const XMLDocument& document) -> xmlNode&;

void add_velocity_ratio(xmlNode& node, int numerator);

auto document_to_qstring(const XMLDocument& document) -> QString;

auto make_voice_song_xml(
    const QList<QString>& pitched_voice_names,
    const QList<QString>& unpitched_voice_names,
    const QList<std::pair<QList<int>, QList<int>>>& chord_voice_numbers = {})
    -> QString;

[[nodiscard]] auto find_top_level_message_box() -> QMessageBox*;

[[nodiscard]] auto find_top_level_file_dialog() -> QFileDialog*;

// simulates a user picking a file and accepting a Save/Export dialog,
// exercising FileMenu's dialog-accept lambdas (maybe_choose_file and
// whatever it hands the selected path to) instead of only the reject path
// test_file_dialog_cleanup drives
void accept_file_dialog_later(QWidget& parent, const QString& file_path);

// closes the next message box, then passes its text to check_text
template <typename CheckText>
inline void check_message_later(QWidget& parent, bool& waiting_for_message,
                                const CheckText& check_text) {
  const auto waiting_before = waiting_for_message;
  waiting_for_message = true;
  auto& timer =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QTimer(&parent));
  timer.setSingleShot(true);
  QObject::connect(&timer, &QTimer::timeout, &parent,
                   [check_text, &waiting_for_message]() -> auto {
                     auto* const box_pointer = find_top_level_message_box();
                     if (box_pointer != nullptr) {
                       auto actual_text = box_pointer->text();
                       waiting_for_message = false;
                       QTest::keyEvent(QTest::Press, box_pointer,
                                       Qt::Key_Enter);
                       check_text(actual_text);
                     }
                   });
  timer.start(WAIT_TIME);
  QVERIFY(!waiting_before);
}

void close_message_later(QWidget& parent, bool& waiting_for_message,
                         const QString& expected_text);

// like close_message_later, but for an action that pops up several message
// boxes in a row (e.g. pasting a chord whose pitched and unpitched notes
// both need reassigning to the first voice); re-arms the
// timer after each box closes so every expected text gets matched in order
void close_messages_later(QWidget& parent, bool& waiting_for_message,
                          const QList<QString>& expected_texts);

// like close_message_later, but for a Yes/No QMessageBox::question -- clicks
// the given standard button instead of always accepting via Enter, so tests
// can drive either branch (e.g. the recovery-restore prompt)
void answer_question_later(QWidget& parent, bool& waiting_for_message,
                           const QString& expected_text,
                           QMessageBox::StandardButton answer);

void press_times(QPushButton& plus_button, int count);

void undo_times(QUndoStack& undo_stack, int count);

// QTest data columns and rows shared by several data-driven tests
void add_table_columns();
void add_tables();
void add_cells();
void add_editable_cell_pairs();
// pitched/unpitched voice columns other than name: unlike
// add_editable_cell_pairs's rows, row 0 doesn't hold each column's
// compile-time default value, so these can't be shared with test_cut (which
// checks that cutting produces the default) -- only with tests that just
// need two distinct existing values (test_copy, test_set_value)
void add_voice_column_pairs();
void add_cell_pairs();

// the file's text, with line endings normalized to \n
auto get_file_text(const QString& filename) -> QString;
