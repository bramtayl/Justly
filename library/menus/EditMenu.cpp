#include "menus/EditMenu.hpp"

#include <QtCore/QMimeData>
#include <QtGui/QClipboard>

#include "actions/InsertRemoveRows.hpp"
#include "actions/RemoveVoiceRows.hpp"
#include "actions/SetCells.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "common/helpers.hpp"
#include "io/XMLDocument.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

template <RowInterface SubRow>
[[nodiscard]] auto make_remove_command(RowsModel<SubRow>& rows_model,
                                       const int first_row_number,
                                       const int number_of_rows)
    -> QUndoCommand* {
  return new InsertRemoveRows(  // NOLINT(cppcoreguidelines-owning-memory)
      rows_model, first_row_number,
      copy_items(rows_model.get_rows(), first_row_number, number_of_rows), 0,
      SubRow::get_number_of_columns() - 1, true);
}

// removing voices also reassigns their notes
template <VoiceInterface SubVoice, NoteInterface SubNote>
[[nodiscard]] auto make_remove_command(
    VoicesModel<SubVoice, SubNote>& voices_model, const int first_row_number,
    const int number_of_rows) -> QUndoCommand* {
  return new RemoveVoiceRows<  // NOLINT(cppcoreguidelines-owning-memory)
      SubVoice, SubNote>(voices_model, first_row_number, number_of_rows);
}

// starts a clipboard document for range's columns, returning the node for
// their rows
[[nodiscard]] auto make_clipboard_rows(XMLDocument& document,
                                       const QItemSelectionRange& range)
    -> xmlNode& {
  auto& root_node = make_root(document, "clipboard");
  set_xml_int(root_node, "left_column", range.left());
  set_xml_int(root_node, "right_column", range.right());
  return get_new_child(root_node, "rows");
}

template <RowInterface SubRow>
void copy_from_model(QMimeData& mime_data, const RowsModel<SubRow>& rows_model,
                     const QItemSelectionRange& range) {
  XMLDocument document;
  rows_to_xml(
      make_clipboard_rows(document, range),
      copy_items(rows_model.get_rows(), range.top(), get_number_of_rows(range)),
      range.left(), range.right());

  mime_data.setData(get_cells_mime<SubRow>(), document_to_byte_array(document));
}

void add_delete_cells(WindowBody& window_body) {
  auto& switch_table = window_body.table_with_heading.switch_table;

  const auto& range = get_selected_range(switch_table);

  push_current_model_edit(
      switch_table, [&range](auto& rows_model) -> QUndoCommand* {
        const auto first_row_number = range.top();
        const auto number_of_rows = get_number_of_rows(range);
        // each row is emptied into a row of its own kind, so deleting a
        // modulation's cells doesn't turn it into a chord
        const auto& rows = rows_model.get_rows();
        QList<std::remove_cvref_t<decltype(rows.at(0))>> empty_rows;
        for (auto row_number = first_row_number;
             row_number < first_row_number + number_of_rows; ++row_number) {
          empty_rows.push_back(
              rows_model.make_empty_row_like(rows.at(row_number)));
        }
        return new SetCells(  // NOLINT(cppcoreguidelines-owning-memory)
            rows_model, first_row_number, number_of_rows, range.left(),
            range.right(), std::move(empty_rows));
      });
}

// makes the selected chords modulate, keeping any modulations they already
// have, or stop modulating
void set_selected_modulations(WindowBody& window_body, const bool modulates) {
  auto& timeline_model =
      window_body.table_with_heading.switch_table.timeline_model;
  const auto& range =
      get_selected_range(window_body.table_with_heading.switch_table);
  const auto first_chord_number = range.top();
  const auto number_of_chords = get_number_of_rows(range);
  auto new_chords = copy_items(timeline_model.get_rows(), first_chord_number,
                               number_of_chords);
  for (auto& chord : new_chords) {
    if (!modulates) {
      chord.modulation.reset();
    } else if (!chord.modulation.has_value()) {
      chord.modulation = Modulation();
    }
  }
  timeline_model.push_edit(
      new SetCells(  // NOLINT(cppcoreguidelines-owning-memory)
          timeline_model, first_chord_number, number_of_chords,
          static_cast<int>(TimelineColumn::interval_column),
          static_cast<int>(TimelineColumn::words_column),
          std::move(new_chords)));
}

void copy_selection(const SwitchTable& switch_table) {
  const auto& range = get_selected_range(switch_table);
  auto& mime_data =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QMimeData);

  apply_to_current_model(switch_table,
                         [&mime_data, &range](const auto& rows_model) -> void {
                           copy_from_model(mime_data, rows_model, range);
                         });
  get_clipboard().setMimeData(&mime_data);
}

}  // namespace

EditMenu::EditMenu(WindowBody& window_body)
    : QMenu(EditMenu::tr("&Edit")),
      cut_action(EditMenu::tr("&Cut")),
      copy_action(EditMenu::tr("&Copy")),
      paste_menu(window_body),
      insert_menu(window_body),
      delete_cells_action(EditMenu::tr("&Delete cells")),
      remove_rows_action(EditMenu::tr("&Remove rows")),
      modulate_action(EditMenu::tr("&Modulate")),
      remove_modulations_action(EditMenu::tr("Remove &modulations")),
      keep_later_timing_action(EditMenu::tr("&Keep later timing")) {
  auto& undo_stack = window_body.undo_stack;
  auto& switch_table = window_body.table_with_heading.switch_table;

  auto& undo_action = get_reference(undo_stack.createUndoAction(this));
  undo_action.setShortcuts(QKeySequence::Undo);

  auto& redo_action = get_reference(undo_stack.createRedoAction(this));
  redo_action.setShortcuts(QKeySequence::Redo);

  addAction(&undo_action);
  addAction(&redo_action);
  addSeparator();

  add_menu_action(*this, cut_action, QKeySequence::Cut);
  add_menu_action(*this, copy_action, QKeySequence::Copy);
  addMenu(&paste_menu);
  addSeparator();

  addMenu(&insert_menu);
  add_menu_action(*this, delete_cells_action, QKeySequence::Delete, false);
  add_menu_action(*this, remove_rows_action, QKeySequence::DeleteStartOfWord,
                  false);
  addSeparator();
  add_menu_action(*this, modulate_action, QKeySequence::UnknownKey, false);
  add_menu_action(*this, remove_modulations_action, QKeySequence::UnknownKey,
                  false);
  QObject::connect(&modulate_action, &QAction::triggered, this,
                   [&window_body]() -> auto {
                     set_selected_modulations(window_body, true);
                   });
  QObject::connect(&remove_modulations_action, &QAction::triggered, this,
                   [&window_body]() -> auto {
                     set_selected_modulations(window_body, false);
                   });
  addSeparator();
  add_menu_action(*this, keep_later_timing_action);
  keep_later_timing_action.setCheckable(true);
  QObject::connect(&keep_later_timing_action, &QAction::toggled, &switch_table,
                   [&switch_table](const bool checked) -> void {
                     switch_table.keep_later_timing = checked;
                   });
  addSeparator();

  QObject::connect(
      &cut_action, &QAction::triggered, this, [&window_body]() -> auto {
        copy_selection(window_body.table_with_heading.switch_table);
        add_delete_cells(window_body);
      });

  QObject::connect(&copy_action, &QAction::triggered, &switch_table,
                   [&switch_table]() -> auto { copy_selection(switch_table); });

  QObject::connect(&delete_cells_action, &QAction::triggered, this,
                   [&window_body]() -> auto { add_delete_cells(window_body); });

  QObject::connect(
      &remove_rows_action, &QAction::triggered, this, [&window_body]() -> auto {
        auto& switch_table = window_body.table_with_heading.switch_table;
        const auto& range = get_selected_range(switch_table);

        push_current_model_edit(
            switch_table, [&range](auto& rows_model) -> QUndoCommand* {
              return make_remove_command(rows_model, range.top(),
                                         get_number_of_rows(range));
            });
      });
}
