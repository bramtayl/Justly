#include "widgets/WindowBody.hpp"

#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtWidgets/QHBoxLayout>

#include "widgets/ControlsColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"

WindowBody::WindowBody()
    : player(*this),
      current_folder(
          QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)),
      save_backup_timer(*(new QTimer(this))),
      table_with_heading(*(new TableWithHeading(undo_stack, song))),
      controls_column(*(new ControlsColumn(song, player.synth, undo_stack,
                                           table_with_heading.switch_table))) {
  auto& row_layout =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QHBoxLayout(this));
  row_layout.addWidget(&controls_column, 0, Qt::AlignTop);
  row_layout.addWidget(&table_with_heading, 0, Qt::AlignTop);
}

WindowBody::~WindowBody() { undo_stack.disconnect(); }

auto get_row_after_selection(const WindowBody& window_body) -> int {
  // name type to avoid unused include warning
  const SwitchTable& switch_table = window_body.table_with_heading.switch_table;
  return get_selected_range(switch_table).bottom() + 1;
}
