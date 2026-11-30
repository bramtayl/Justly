#include "menus/PasteMenu.hpp"

#include <QtCore/QMimeData>
#include <QtGui/QClipboard>

#include "actions/InsertRemoveRows.hpp"
#include "actions/OrphanedVoiceNameLocation.hpp"
#include "actions/SetCells.hpp"
#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "column_numbers/UnpitchedNoteColumn.hpp"
#include "common/helpers.hpp"
#include "io/XMLChildren.hpp"
#include "io/XMLDocument.hpp"
#include "io/XMLValidator.hpp"
#include "models/Cells.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

[[nodiscard]] auto get_mime_description(const QString& mime_type) -> QString {
  Q_ASSERT(mime_type.isValidUtf16());
  static const QMap<QString, QString> descriptions{
      {get_cells_mime<Chord>(), PasteMenu::tr("timeline cells")},
      {get_cells_mime<PitchedNote>(), PasteMenu::tr("pitched notes cells")},
      {get_cells_mime<UnpitchedNote>(), PasteMenu::tr("unpitched notes cells")},
      {get_cells_mime<PitchedVoice>(), PasteMenu::tr("pitched voices cells")},
      {get_cells_mime<UnpitchedVoice>(),
       PasteMenu::tr("unpitched voices cells")},
      {get_cells_mime<ArrangementRow>(), PasteMenu::tr("arrangement cells")},
  };
  // a type from another program is shown as is
  return descriptions.value(mime_type, mime_type);
}

[[nodiscard]] auto includes_column(const int left_column,
                                   const int right_column,
                                   const int column_number) -> bool {
  return left_column <= column_number && column_number <= right_column;
}

template <NoteInterface SubNote, VoiceInterface SubVoice>
[[nodiscard]] auto reassign_unknown_voices(QList<SubNote>& notes,
                                           const QList<SubVoice>& voices)
    -> int {
  auto reassigned_count = 0;
  for (auto& note : notes) {
    auto& voice_name = note.voice_name;
    if (!has_voice(voices, voice_name)) {
      ++reassigned_count;
      voice_name = voices.at(0).name;
    }
  }
  return reassigned_count;
}

template <NoteInterface SubNote, VoiceInterface SubVoice>
void maybe_warn_reassigned_voices(QWidget& parent, const int reassigned_count,
                                  const QList<SubVoice>& voices) {
  if (reassigned_count > 0) {
    warn_reassigned_voices(parent, reassigned_count, voices.at(0).name,
                           SubNote::is_pitched(), /*is_clipboard=*/true);
  }
}

template <RowInterface SubRow>
void reassign_unknown_pasted_voices(QWidget& parent, const Song& song,
                                    const int left_column,
                                    const int right_column,
                                    QList<SubRow>& rows) {
  if constexpr (NoteInterface<SubRow>) {
    if (!includes_column(
            left_column, right_column,
            SubRow::is_pitched()
                ? static_cast<int>(PitchedNoteColumn::voice_name_column)
                : static_cast<int>(
                      UnpitchedNoteColumn::unpitched_note_voice_name_column))) {
      return;
    }
    const auto& voices = get_voices<SubRow>(song);
    maybe_warn_reassigned_voices<SubRow>(
        parent, reassign_unknown_voices(rows, voices), voices);
  } else if constexpr (std::same_as<SubRow, Chord>) {
    if (includes_column(
            left_column, right_column,
            static_cast<int>(TimelineColumn::pitched_notes_column))) {
      const auto& pitched_voices = song.pitched_voices;
      auto pitched_count = 0;
      for (auto& chord : rows) {
        pitched_count =
            pitched_count +
            reassign_unknown_voices(chord.pitched_notes, pitched_voices);
      }
      maybe_warn_reassigned_voices<PitchedNote>(parent, pitched_count,
                                                pitched_voices);
    }
    if (includes_column(
            left_column, right_column,
            static_cast<int>(TimelineColumn::unpitched_notes_column))) {
      const auto& unpitched_voices = song.unpitched_voices;
      auto unpitched_count = 0;
      for (auto& chord : rows) {
        unpitched_count =
            unpitched_count +
            reassign_unknown_voices(chord.unpitched_notes, unpitched_voices);
      }
      maybe_warn_reassigned_voices<UnpitchedNote>(parent, unpitched_count,
                                                  unpitched_voices);
    }
  }
}

// warns and returns false if a pasted arrangement row plays a section that
// doesn't exist, e.g. one copied before its section was removed
template <RowInterface SubRow>
[[nodiscard]] auto check_pasted_sections(QWidget& parent, const Song& song,
                                         const int left_column,
                                         const int right_column,
                                         const QList<SubRow>& rows) -> bool {
  if constexpr (std::same_as<SubRow, ArrangementRow>) {
    if (!includes_column(
            left_column, right_column,
            static_cast<int>(ArrangementColumn::section_name_column))) {
      return true;
    }
    for (const auto& row : rows) {
      if (get_section_number(song.sections, row.section_name) < 0) {
        QMessageBox::warning(&parent, PasteMenu::tr("Paste error"),
                             PasteMenu::tr("Section \"%1\" doesn't exist")
                                 .arg(row.section_name));
        return false;
      }
    }
  }
  return true;
}

// a validated clipboard document, and where in it the cells are
struct ClipboardXML {
  XMLDocument document;
  int left_column = 0;
  int right_column = 0;
  xmlNode* rows_pointer = nullptr;
};

// nullopt (after warning) unless the clipboard holds mime_type cells that
// match validator's schema
[[nodiscard]] auto read_clipboard_xml(QWidget& parent, const QString& mime_type,
                                      XMLValidator& validator)
    -> std::optional<ClipboardXML> {
  const auto& mime_data = get_reference(get_clipboard().mimeData());
  if (!mime_data.hasFormat(mime_type)) {
    const auto formats = mime_data.formats();
    if (formats.empty()) {
      QMessageBox::warning(&parent, PasteMenu::tr("Empty paste error"),
                           PasteMenu::tr("Nothing to paste!"));
      return {};
    };
    QMessageBox::warning(&parent, PasteMenu::tr("MIME type error"),
                         PasteMenu::tr("Cannot paste %1 as %2")
                             .arg(get_mime_description(formats[0]),
                                  get_mime_description(mime_type)));
    return {};
  }

  ClipboardXML clipboard{.document =
                             read_xml_document(mime_data.data(mime_type))};
  auto& document = clipboard.document;
  if (document.get() == nullptr) {
    QMessageBox::warning(&parent, PasteMenu::tr("Paste error"),
                         PasteMenu::tr("Invalid XML"));
    return {};
  }

  if (validate_against_schema(validator, document) != 0) {
    QMessageBox::warning(&parent, PasteMenu::tr("Validation Error"),
                         PasteMenu::tr("Invalid clipboard"));
    return {};
  }

  for (auto& field_node : get_xml_children(get_root(document))) {
    const auto name = get_xml_name(field_node);
    if (name == "left_column") {
      clipboard.left_column = xml_to_int(field_node);
    } else if (name == "right_column") {
      clipboard.right_column = xml_to_int(field_node);
    } else {
      Q_ASSERT(name == "rows");
      clipboard.rows_pointer = &field_node;
    }
  }
  if (clipboard.left_column > clipboard.right_column) {
    QMessageBox::warning(&parent, PasteMenu::tr("Validation Error"),
                         PasteMenu::tr("Invalid clipboard"));
    return {};
  }
  return clipboard;
}

template <RowInterface SubRow>
[[nodiscard]] auto parse_clipboard(
    QWidget& parent, const Song& song,
    const int max_rows = std::numeric_limits<int>::max())
    -> std::optional<Cells<SubRow>> {
  static XMLValidator clipboard_validator(SubRow::get_clipboard_schema());

  auto maybe_clipboard =
      read_clipboard_xml(parent, get_cells_mime<SubRow>(), clipboard_validator);
  if (!maybe_clipboard.has_value()) {
    return {};
  }
  const auto& clipboard = maybe_clipboard.value();
  QList<SubRow> new_rows;
  xml_to_rows(new_rows, get_reference(clipboard.rows_pointer), max_rows);
  reassign_unknown_pasted_voices(parent, song, clipboard.left_column,
                                 clipboard.right_column, new_rows);
  if (!check_pasted_sections(parent, song, clipboard.left_column,
                             clipboard.right_column, new_rows)) {
    return {};
  }
  return Cells(clipboard.left_column, clipboard.right_column,
               std::move(new_rows));
}

template <RowInterface SubRow>
[[nodiscard]] auto make_paste_insert_command(QWidget& parent,
                                             RowsModel<SubRow>& rows_model,
                                             const int row_number)
    -> QUndoCommand* {
  Q_ASSERT(!VoiceInterface<SubRow>);
  auto maybe_cells = parse_clipboard<SubRow>(parent, rows_model.song);
  if (!maybe_cells.has_value()) {
    return nullptr;
  }
  auto& cells = maybe_cells.value();
  QList<SubRow> new_rows;
  for (const auto& row : cells.rows) {
    auto new_row = rows_model.make_empty_row();
    for (auto column_number = cells.left_column;
         column_number <= cells.right_column; column_number++) {
      copy_column(new_row, row, column_number);
    }
    new_rows.push_back(std::move(new_row));
  }
  return new InsertRemoveRows(  // NOLINT(cppcoreguidelines-owning-memory)
      rows_model, row_number, std::move(new_rows), cells.left_column,
      cells.right_column, false);
}

template <RowInterface SubRow>
[[nodiscard]] auto make_paste_cells_command(QWidget& parent,
                                            const int first_row_number,
                                            RowsModel<SubRow>& rows_model)
    -> QUndoCommand* {
  auto& rows = rows_model.get_rows();
  auto maybe_cells =
      parse_clipboard<SubRow>(parent, rows_model.song,
                              static_cast<int>(rows.size()) - first_row_number);
  if (!maybe_cells.has_value()) {
    return nullptr;
  }
  auto& cells = maybe_cells.value();
  if constexpr (VoiceInterface<SubRow>) {
    if (includes_column(cells.left_column, cells.right_column,
                        SubRow::get_name_column())) {
      QMessageBox::warning(&parent, PasteMenu::tr("Paste error"),
                           PasteMenu::tr("Cannot paste voice names!"));
      return nullptr;
    }
  }
  auto& copy_rows = cells.rows;
  return new SetCells(  // NOLINT(cppcoreguidelines-owning-memory)
      rows_model, first_row_number, static_cast<int>(copy_rows.size()),
      cells.left_column, cells.right_column, std::move(copy_rows));
}

void add_paste_insert(WindowBody& window_body, const int row_number) {
  auto& table_with_heading = window_body.table_with_heading;
  auto& switch_table = table_with_heading.switch_table;

  push_current_model_edit(
      switch_table,
      [&switch_table, row_number](auto& rows_model) -> QUndoCommand* {
        return make_paste_insert_command(switch_table, rows_model, row_number);
      });
}

}  // namespace

PasteMenu::PasteMenu(WindowBody& window_body)
    : QMenu(PasteMenu::tr("&Paste")),
      paste_over_action(PasteMenu::tr("&Over")),
      paste_into_start_action(PasteMenu::tr("&Into start")),
      paste_after_action(PasteMenu::tr("&After")) {
  add_menu_action(*this, paste_over_action, QKeySequence::Paste, false);
  add_menu_action(*this, paste_into_start_action);
  add_menu_action(*this, paste_after_action, QKeySequence::UnknownKey, false);
  paste_after_action.setShortcut(Qt::ControlModifier | Qt::ShiftModifier |
                                 Qt::Key_V);

  QObject::connect(
      &paste_over_action, &QAction::triggered, this, [&window_body]() -> auto {
        auto& switch_table = window_body.table_with_heading.switch_table;

        const auto first_row_number = get_selected_range(switch_table).top();

        push_current_model_edit(
            switch_table,
            [&switch_table,
             first_row_number](auto& rows_model) -> QUndoCommand* {
              return make_paste_cells_command(switch_table, first_row_number,
                                              rows_model);
            });
      });

  QObject::connect(
      &paste_into_start_action, &QAction::triggered, this,
      [&window_body]() -> auto { add_paste_insert(window_body, 0); });

  QObject::connect(
      &paste_after_action, &QAction::triggered, this, [&window_body]() -> auto {
        add_paste_insert(window_body, get_row_after_selection(window_body));
      });
}
