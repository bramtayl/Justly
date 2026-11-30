#include "widgets/TableWithHeading.hpp"

#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

#include "widgets/SwitchTable.hpp"

TableWithHeading::TableWithHeading(QUndoStack& undo_stack, Song& song)
    : heading(*(new QLabel(TableWithHeading::tr("Section A")))),
      switch_table(*new SwitchTable(undo_stack, song)) {
  auto& column_layout =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QVBoxLayout(this));
  column_layout.addWidget(&heading);
  column_layout.addWidget(&switch_table);
}

auto get_parent_chord_number(const SwitchTable& switch_table) -> int {
  return apply_to_current_model(switch_table,
                                [](const auto& rows_model) -> int {
                                  return rows_model.parent_chord_number;
                                });
}

auto get_selection_model(const QAbstractItemView& item_view)
    -> QItemSelectionModel& {
  return get_reference(item_view.selectionModel());
}

auto get_selected_range(const QAbstractItemView& table) -> QItemSelectionRange {
  return get_only(get_selection_model(table).selection());
}

auto get_table_selection(const SwitchTable& switch_table) -> TableSelection {
  TableSelection selection{
      .row_type = switch_table.delegate.current_row_type,
      .chord_number = get_parent_chord_number(switch_table)};
  // get_selected_range doesn't work on an empty selection
  if (!get_selection_model(switch_table).selection().empty()) {
    const auto& range = get_selected_range(switch_table);
    selection.first_row_number = range.top();
    selection.number_of_rows = get_number_of_rows(range);
  }
  return selection;
}

void select_rows_and_scroll_to(QAbstractItemView& item_view,
                               const QModelIndex& first_index,
                               const QModelIndex& last_index,
                               const QModelIndex& scroll_index) {
  get_selection_model(item_view).select(QItemSelection(first_index, last_index),
                                        QItemSelectionModel::Select |
                                            QItemSelectionModel::Clear |
                                            QItemSelectionModel::Rows);
  item_view.scrollTo(scroll_index);
}

void select_row_and_scroll_to(QAbstractItemView& item_view,
                              const QModelIndex& row_index) {
  select_rows_and_scroll_to(item_view, row_index, row_index, row_index);
}
