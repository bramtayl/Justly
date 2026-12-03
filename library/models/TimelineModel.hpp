#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/Chord.hpp"

struct TimelineModel : public UndoRowsModel<Chord> {
  explicit TimelineModel(QWidget& parent_input, QUndoStack& undo_stack,
                         Song& song_input)
      : UndoRowsModel(parent_input, undo_stack, song_input) {}

  [[nodiscard]] auto get_status(int row_number, const Chord& row) const
      -> QString override;

  // while viewing some voices, a new chord starts a note for the first, so
  // it doesn't merge into the chord before it
  [[nodiscard]] auto make_empty_row() const -> Chord override;

  // while viewing some voices, modulations can't be edited, since they change
  // every voice
  [[nodiscard]] auto flags(const QModelIndex& index) const
      -> Qt::ItemFlags override;
};
