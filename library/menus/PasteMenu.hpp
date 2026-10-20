#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QMimeData>
#include <QtGui/QClipboard>
#include <QtWidgets/QMenu>

#include "actions/InsertRemoveRows.hpp"
#include "actions/OrphanedVoiceNameLocation.hpp"
#include "actions/SetCells.hpp"
#include "column_numbers/ChordColumn.hpp"
#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/UnpitchedNoteColumn.hpp"
#include "io/XMLChildren.hpp"
#include "io/XMLDocument.hpp"
#include "io/XMLValidator.hpp"
#include "models/Cells.hpp"
#include "widgets/WindowBody.hpp"

struct PasteMenu : public QMenu {
  QAction paste_over_action;
  QAction paste_into_start_action;
  QAction paste_after_action;

  explicit PasteMenu(WindowBody& window_body);

  Q_DECLARE_TR_FUNCTIONS(PasteMenu)
};

[[nodiscard]] auto get_mime_description(const QString& mime_type) -> QString;

[[nodiscard]] auto includes_column(int left_column, int right_column,
                                   int column_number) -> bool;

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
    if (includes_column(left_column, right_column,
                        static_cast<int>(ChordColumn::pitched_notes_column))) {
      const auto& pitched_voices = song.pitched_voices;
      auto pitched_count = 0;
      for (auto& chord : rows) {
        pitched_count = pitched_count + reassign_unknown_voices(
                                            chord.pitched_notes, pitched_voices);
      }
      maybe_warn_reassigned_voices<PitchedNote>(parent, pitched_count,
                                                pitched_voices);
    }
    if (includes_column(left_column, right_column,
                        static_cast<int>(ChordColumn::unpitched_notes_column))) {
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

template <RowInterface SubRow>
[[nodiscard]] auto parse_clipboard(
    QWidget& parent, const Song& song,
    const int max_rows = std::numeric_limits<int>::max())
    -> std::optional<Cells<SubRow>> {
  const auto& mime_data = get_reference(get_clipboard().mimeData());
  const auto mime_type = get_cells_mime<SubRow>();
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

  auto document = read_xml_document(mime_data.data(mime_type));
  if (document.get() == nullptr) {
    QMessageBox::warning(&parent, PasteMenu::tr("Paste error"),
                         PasteMenu::tr("Invalid XML"));
    return {};
  }

  static XMLValidator clipboard_validator(SubRow::get_clipboard_schema());

  if (validate_against_schema(clipboard_validator, document) != 0) {
    QMessageBox::warning(&parent, PasteMenu::tr("Validation Error"),
                         PasteMenu::tr("Invalid clipboard"));
    return {};
  }

  QList<SubRow> new_rows;
  auto left_column = 0;
  auto right_column = 0;

  for (auto& field_node : get_xml_children(get_root(document))) {
    const auto name = get_xml_name(field_node);
    if (name == "left_column") {
      left_column = xml_to_int(field_node);
    } else if (name == "right_column") {
      right_column = xml_to_int(field_node);
    } else {
      Q_ASSERT(name == "rows");
      xml_to_rows(new_rows, field_node, max_rows);
    }
  }
  if (left_column > right_column) {
    QMessageBox::warning(&parent, PasteMenu::tr("Validation Error"),
                         PasteMenu::tr("Invalid clipboard"));
    return {};
  }
  reassign_unknown_pasted_voices(parent, song, left_column, right_column,
                                 new_rows);
  return Cells(left_column, right_column, std::move(new_rows));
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
