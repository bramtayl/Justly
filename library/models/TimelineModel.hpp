#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/TimelineRow.hpp"

struct TimelineModel : public UndoRowsModel<TimelineRow> {
  explicit TimelineModel(QWidget& parent_input, QUndoStack& undo_stack,
                         Song& song_input)
      : UndoRowsModel(parent_input, undo_stack, song_input) {}

  [[nodiscard]] auto get_status(int row_number, const TimelineRow& row) const
      -> QString override;

  [[nodiscard]] auto make_empty_row_like(const TimelineRow& row) const
      -> TimelineRow override;
};
