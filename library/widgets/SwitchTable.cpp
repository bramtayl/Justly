#include "widgets/SwitchTable.hpp"

#include <QtWidgets/QHeaderView>
#include <QtWidgets/QScrollBar>

#include "actions/SetTimeline.hpp"
#include "song/Song.hpp"

SwitchTable::SwitchTable(QUndoStack& undo_stack, Song& song)
    : timeline_model(*this, undo_stack, song),
      pitched_notes_model(*this, undo_stack, song),
      unpitched_notes_model(*this, undo_stack, song),
      pitched_voices_model(*this, undo_stack, song),
      unpitched_voices_model(*this, undo_stack, song),
      sections_model(*this, undo_stack, song),
      arrangement_model(*this, undo_stack, song),
      delegate(get_reference(
          new SwitchDelegate(  // NOLINT(cppcoreguidelines-owning-memory)
              song, this))),
      grouped_header(get_reference(new GroupedHeader(
          this))) {  // NOLINT(cppcoreguidelines-owning-memory)
  setHorizontalHeader(&grouped_header);
  timeline_model.set_rows_pointer(&song.timeline);
  // edits to the timeline and its notes replace the whole timeline, so they
  // work the same while viewing every voice or one
  const auto push_timeline_command = [this, &undo_stack,
                                      &song](QUndoCommand* const command) {
    push_timeline_edit(*this, song, undo_stack, command);
  };
  timeline_model.push_edit = push_timeline_command;
  pitched_notes_model.push_edit = push_timeline_command;
  unpitched_notes_model.push_edit = push_timeline_command;
  pitched_voices_model.set_rows_pointer(&song.pitched_voices);
  unpitched_voices_model.set_rows_pointer(&song.unpitched_voices);
  sections_model.set_rows_pointer(&song.sections);
  arrangement_model.set_rows_pointer(&song.arrangement);

  setItemDelegate(&delegate);
  auto& horizontal_header = get_reference(horizontalHeader());

  setSelectionMode(QAbstractItemView::ContiguousSelection);
  setSelectionBehavior(QAbstractItemView::SelectItems);
  setSizeAdjustPolicy(SizeAdjustPolicy::AdjustToContents);

  horizontal_header.setSectionResizeMode(QHeaderView::Fixed);
  horizontal_header.setStretchLastSection(true);
  get_reference(verticalHeader()).setSectionResizeMode(QHeaderView::Fixed);

  setMouseTracking(true);
}

auto SwitchTable::sizeHint() const -> QSize {
  const QScrollBar& vertical_scroll_bar = get_reference(verticalScrollBar());
  const QScrollBar& horizontal_scroll_bar =
      get_reference(horizontalScrollBar());
  const auto& viewport_size = viewportSizeHint();
  const auto double_frame_width = 2 * frameWidth();
  return {
      double_frame_width + viewport_size.width() +
          (vertical_scroll_bar.isVisible() ? vertical_scroll_bar.width() : 0),
      double_frame_width + viewport_size.height() +
          (horizontal_scroll_bar.isVisible() ? horizontal_scroll_bar.height()
                                             : 0)};
}

// so when the table has no rows, nothing is shown
auto SwitchTable::minimumSizeHint() const -> QSize { return {0, 0}; }
