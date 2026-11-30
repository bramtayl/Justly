#pragma once

#include <QtWidgets/QTableView>

#include "models/NotesModel.hpp"
#include "models/SectionsModel.hpp"
#include "models/TimelineModel.hpp"
#include "models/VoicesModel.hpp"
#include "widgets/GroupedHeader.hpp"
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
  SectionsModel sections_model;
  ArrangementModel arrangement_model;
  SwitchDelegate& delegate;
  GroupedHeader& grouped_header;
  // whether timeline edits keep the timing of the chords after them; see
  // push_timeline_edit
  bool keep_later_timing = false;
  // whether timeline edits keep the key, velocity, and tempo of the chords
  // after them; see push_timeline_edit
  bool keep_later_modulation = false;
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
    case RowType::section_type:
      return a_function(switch_table.sections_model);
    case RowType::arrangement_type:
      return a_function(switch_table.arrangement_model);
  }
  Q_UNREACHABLE();
}

// pushes the edit make_command makes for the current model, unless it makes
// nullptr, e.g. after a warning
template <typename Table, typename MakeCommand>
void push_current_model_edit(Table& switch_table, MakeCommand make_command) {
  apply_to_current_model(switch_table,
                         [&make_command](auto& rows_model) -> void {
                           rows_model.maybe_push_edit(make_command(rows_model));
                         });
}
