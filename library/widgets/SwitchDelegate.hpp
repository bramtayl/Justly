#pragma once

#include <QtWidgets/QStyledItemDelegate>

#include "rows/RowType.hpp"

struct Song;

struct SwitchDelegate : public QStyledItemDelegate {
  Song& song;
  RowType current_row_type = RowType::timeline_type;

  explicit SwitchDelegate(Song& song_input, QWidget* parent)
      : QStyledItemDelegate(parent), song(song_input) {}

  auto createEditor(QWidget* parent_pointer, const QStyleOptionViewItem& option,
                    const QModelIndex& index) const -> QWidget* override;
};

// the editor for an editable column of a row_type table
[[nodiscard]] auto create_switch_editor(const SwitchDelegate& delegate,
                                        QWidget* parent_pointer,
                                        RowType row_type, int column)
    -> QWidget&;
