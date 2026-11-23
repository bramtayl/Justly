#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QItemSelectionModel>
#include <QtWidgets/QWidget>

#include "models/TableSelection.hpp"

class QLabel;
class QUndoStack;
struct Song;
class QAbstractItemView;
struct SwitchTable;

struct TableWithHeading : public QWidget {
  QLabel& heading;
  SwitchTable& switch_table;

  TableWithHeading(QUndoStack& undo_stack, Song& song);

  Q_DECLARE_TR_FUNCTIONS(TableWithHeading)
};

[[nodiscard]] auto get_parent_chord_number(const SwitchTable& switch_table)
    -> int;

template <typename Iterable>
[[nodiscard]] auto get_only(const Iterable& iterable) -> const auto& {
  Q_ASSERT(iterable.size() == 1);
  return iterable.at(0);
}

[[nodiscard]] auto get_selection_model(const QAbstractItemView& item_view)
    -> QItemSelectionModel&;

[[nodiscard]] auto get_selected_range(const QAbstractItemView& table)
    -> QItemSelectionRange;

[[nodiscard]] auto get_table_selection(const SwitchTable& switch_table)
    -> TableSelection;

void select_rows_and_scroll_to(QAbstractItemView& item_view,
                               const QModelIndex& first_index,
                               const QModelIndex& last_index,
                               const QModelIndex& scroll_index);

void select_row_and_scroll_to(QAbstractItemView& item_view,
                              const QModelIndex& row_index);
