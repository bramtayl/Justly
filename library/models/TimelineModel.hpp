#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/Chord.hpp"

// shown in the modulation cells of a chord that doesn't modulate
static const auto* const NO_MODULATION_TEXT = "—";

struct TimelineModel : public UndoRowsModel<Chord> {
  explicit TimelineModel(QWidget& parent_input, QUndoStack& undo_stack,
                         Song& song_input)
      : UndoRowsModel(parent_input, undo_stack, song_input) {}

  [[nodiscard]] auto get_status(int row_number, const Chord& row) const
      -> QString override;

  [[nodiscard]] auto make_empty_row_like(const Chord& row) const
      -> Chord override;

  // while viewing one voice, a new chord starts one of the voice's notes, so
  // it doesn't merge into the chord before it
  [[nodiscard]] auto make_empty_row() const -> Chord override;

  // while viewing one voice, modulations can't be edited, since they change
  // every voice
  [[nodiscard]] auto flags(const QModelIndex& index) const
      -> Qt::ItemFlags override;

  [[nodiscard]] auto data(const QModelIndex& index, int role) const
      -> QVariant override;
};
