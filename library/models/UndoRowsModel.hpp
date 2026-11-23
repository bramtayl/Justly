#pragma once

#include "actions/SetCells.hpp"
#include "models/RowsModel.hpp"

class QWidget;

// false if role isn't Qt::EditRole, new_value is already the cell's value, or
// new_value is an invalid interval (after warning)
[[nodiscard]] auto is_new_valid_value(QWidget& parent, const QModelIndex& index,
                                      const QVariant& new_value, int role)
    -> bool;

template <RowInterface SubRow>
struct UndoRowsModel : public RowsModel<SubRow> {
  QWidget& parent;
  QUndoStack& undo_stack;

  explicit UndoRowsModel(QWidget& parent_input, QUndoStack& undo_stack_input,
                         Song& song)
      : RowsModel<SubRow>(song),
        parent(parent_input),
        undo_stack(undo_stack_input) {};

  [[nodiscard]] auto setData(const QModelIndex& index,
                             const QVariant& new_value, const int role)
      -> bool override {
    // e.g. a chord's interval, which only modulations have
    if (!cell_is_editable(this->get_rows().at(index.row()), index.column())) {
      return false;
    }
    if (!is_new_valid_value(parent, index, new_value, role)) {
      return false;
    }
    if (!this->check_cell(index.column(), new_value)) {
      return false;
    };
    undo_stack.push(make_set_cell(index, new_value));
    return true;
  }

  [[nodiscard]] virtual auto make_set_cell(const QModelIndex& index,
                                           const QVariant& new_value)
      -> QUndoCommand* {
    const auto row_number = index.row();
    const auto column_number = index.column();
    auto new_row = this->get_rows().at(row_number);
    new_row.set_data(column_number, new_value);
    return new SetCells<SubRow>(  // NOLINT(cppcoreguidelines-owning-memory)
        *this, row_number, 1, column_number, column_number, {new_row});
  }
};
