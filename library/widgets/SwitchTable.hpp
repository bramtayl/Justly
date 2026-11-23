#pragma once

#include <QtWidgets/QTableView>

#include "models/NotesModel.hpp"
#include "models/TimelineModel.hpp"
#include "models/VoicesModel.hpp"
#include "widgets/SwitchDelegate.hpp"

template <RowInterface SubRow>
void set_model(QAbstractItemView& item_view, RowsModel<SubRow>& rows_model) {
  item_view.setModel(&rows_model);
  rows_model.selection_model_pointer = item_view.selectionModel();
}

struct SwitchTable : public QTableView {
  TimelineModel timeline_model;
  PitchedNotesModel pitched_notes_model;
  UnpitchedNotesModel unpitched_notes_model;
  PitchedVoicesModel pitched_voices_model;
  UnpitchedVoicesModel unpitched_voices_model;
  SwitchDelegate& delegate;
  SwitchTable(QUndoStack& undo_stack, Song& song);

  [[nodiscard]] auto sizeHint() const -> QSize override;

  [[nodiscard]] auto minimumSizeHint() const -> QSize override;
};

template <typename Table, typename AFunction>
auto apply_to_current_model(Table& switch_table, AFunction a_function) {
  switch (switch_table.delegate.current_row_type) {
    case RowType::timeline_type:
      return a_function(switch_table.timeline_model);
    case RowType::pitched_note_type:
      return a_function(switch_table.pitched_notes_model);
    case RowType::unpitched_note_type:
      return a_function(switch_table.unpitched_notes_model);
    case RowType::pitched_voice_type:
      return a_function(switch_table.pitched_voices_model);
    case RowType::unpitched_voice_type:
      return a_function(switch_table.unpitched_voices_model);
  }
  Q_UNREACHABLE();
}
