#include "widgets/IntervalRow.hpp"

#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>

#include "actions/SetCells.hpp"
#include "cell_editors/IntervalEditor.hpp"
#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/PitchedNoteColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"

namespace {

[[nodiscard]] auto get_interval(PitchedNote& pitched_note) -> Interval& {
  return pitched_note.interval;
}

[[nodiscard]] auto get_interval(Chord& chord) -> Interval& {
  return chord.modulation.interval;
}

[[nodiscard]] auto get_interval(ArrangementRow& arrangement_row) -> Interval& {
  return arrangement_row.modulation.interval;
}

// multiplies the interval column of each selected row by interval, or
// returns nullptr (after warning) if any result would be out of range
template <RowInterface SubRow>
[[nodiscard]] auto make_update_interval_command(
    QWidget& parent_widget, RowsModel<SubRow>& rows_model,
    const QItemSelectionRange& range, const int interval_column,
    const Interval& interval) -> QUndoCommand* {
  const auto first_row_number = range.top();
  const auto number_of_rows = get_number_of_rows(range);
  auto new_rows =
      copy_items(rows_model.get_rows(), first_row_number, number_of_rows);
  for (auto& row : new_rows) {
    auto& row_interval = get_interval(row);
    const auto new_interval = row_interval * interval;
    if (!check_interval(parent_widget, new_interval)) {
      return nullptr;
    }
    row_interval = new_interval;
  }
  return new SetCells(  // NOLINT(cppcoreguidelines-owning-memory)
      rows_model, first_row_number, number_of_rows, interval_column,
      interval_column, std::move(new_rows));
}

}  // namespace

void update_interval(SwitchTable& switch_table, const Interval& interval) {
  const auto& range = get_selected_range(switch_table);

  switch (switch_table.delegate.current_row_type) {
    case RowType::timeline_type:
      switch_table.timeline_model.maybe_push_edit(make_update_interval_command(
          switch_table, switch_table.timeline_model, range,
          static_cast<int>(TimelineColumn::interval_column), interval));
      return;
    case RowType::pitched_note_type:
      switch_table.pitched_notes_model.maybe_push_edit(
          make_update_interval_command(
              switch_table, switch_table.pitched_notes_model, range,
              static_cast<int>(PitchedNoteColumn::interval_column), interval));
      return;
    case RowType::arrangement_type:
      switch_table.arrangement_model.maybe_push_edit(
          make_update_interval_command(
              switch_table, switch_table.arrangement_model, range,
              static_cast<int>(ArrangementColumn::interval_column), interval));
      return;
    case RowType::unpitched_note_type:
    case RowType::pitched_voice_type:
    case RowType::unpitched_voice_type:
    case RowType::section_type:
      // interval rows are disabled for these row types; see
      // replace_table.cpp's update_actions/set_interval_rows_are_enabled
      Q_UNREACHABLE();
  }
}

void make_square(QPushButton& button) {
  button.setFixedWidth(button.sizeHint().height());
}

IntervalRow::IntervalRow(SwitchTable& switch_table_input,
                         const char* const interval_name,
                         Interval interval_input)
    : switch_table(switch_table_input),
      minus_button(*(new QPushButton("−", this))),
      plus_button(*(new QPushButton("+", this))),
      interval(interval_input) {
  make_square(minus_button);
  make_square(plus_button);
  auto& row_layout =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QHBoxLayout(this));
  row_layout.addWidget(&minus_button);
  row_layout.addWidget(
      new QLabel(interval_name));  // NOLINT(cppcoreguidelines-owning-memory)
  row_layout.addWidget(&plus_button);

  QObject::connect(&minus_button, &QPushButton::released, this,
                   [this]() -> auto {
                     update_interval(switch_table, Interval() / interval);
                   });

  QObject::connect(
      &plus_button, &QPushButton::released, this,
      [this]() -> auto { update_interval(switch_table, interval); });
}
