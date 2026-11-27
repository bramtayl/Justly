#include "menus/InsertMenu.hpp"

#include "actions/InsertRemoveRows.hpp"
#include "common/helpers.hpp"
#include "models/NotesModel.hpp"
#include "models/VoicesModel.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

template <RowInterface SubRow>
[[nodiscard]] auto make_insert_row(RowsModel<SubRow>& rows_model,
                                   const int row_number, SubRow new_row)
    -> QUndoCommand* {
  return new InsertRemoveRows(  // NOLINT(cppcoreguidelines-owning-memory)
      rows_model, row_number, QList<SubRow>({std::move(new_row)}), 0,
      SubRow::get_number_of_columns() - 1, false);
}

// inserts a new row; overloaded below for notes and voices, which need more
// than make_empty_row
template <RowInterface SubRow>
[[nodiscard]] auto make_insert_command(RowsModel<SubRow>& rows_model,
                                       const int row_number) -> QUndoCommand* {
  return make_insert_row(rows_model, row_number, rows_model.make_empty_row());
}

template <NoteInterface SubNote>
[[nodiscard]] auto make_insert_command(NotesModel<SubNote>& notes_model,
                                       const int row_number) -> QUndoCommand* {
  auto sub_note = notes_model.make_empty_row();
  sub_note.beats =
      get_chord(notes_model.song.timeline.at(notes_model.parent_chord_number))
          .beats;
  return make_insert_row(notes_model, row_number, std::move(sub_note));
}

template <VoiceInterface SubVoice, NoteInterface SubNote>
[[nodiscard]] auto make_insert_command(
    VoicesModel<SubVoice, SubNote>& voices_model, const int row_number)
    -> QUndoCommand* {
  const auto& voices = voices_model.get_rows();
  SubVoice sub_voice;
  // skip names already taken, e.g. by a voice loaded from a file
  sub_voice.name =
      get_unused_name(voices, get_default_voice_name(SubVoice::is_pitched()));
  return make_insert_row(voices_model, row_number, std::move(sub_voice));
}

}  // namespace

void add_insert_row(WindowBody& window_body, const int row_number) {
  push_current_model_edit(window_body.table_with_heading.switch_table,
                          [row_number](auto& rows_model) -> QUndoCommand* {
                            return make_insert_command(rows_model, row_number);
                          });
}

void add_insert_modulation(WindowBody& window_body, const int row_number) {
  auto& switch_table = window_body.table_with_heading.switch_table;
  Q_ASSERT(switch_table.delegate.current_row_type == RowType::timeline_type);
  switch_table.timeline_model.push_edit(make_insert_row(
      switch_table.timeline_model, row_number, {.content = Modulation()}));
}

void add_default_voices(WindowBody& window_body) {
  auto& undo_stack = window_body.undo_stack;
  auto& switch_table = window_body.table_with_heading.switch_table;
  undo_stack.push(make_insert_command(switch_table.pitched_voices_model, 0));
  undo_stack.push(make_insert_command(switch_table.unpitched_voices_model, 0));
}

InsertMenu::InsertMenu(WindowBody& window_body)
    : QMenu(InsertMenu::tr("&Insert row")),
      insert_after_action(InsertMenu::tr("&After")),
      insert_into_start_action(InsertMenu::tr("&Into start")),
      insert_modulation_after_action(InsertMenu::tr("&Modulation after")),
      insert_modulation_into_start_action(
          InsertMenu::tr("Modulation into &start")) {
  add_menu_action(*this, insert_after_action, QKeySequence::InsertLineSeparator,
                  false);
  add_menu_action(*this, insert_into_start_action, QKeySequence::AddTab);
  addSeparator();
  add_menu_action(*this, insert_modulation_after_action,
                  QKeySequence::UnknownKey, false);
  add_menu_action(*this, insert_modulation_into_start_action);

  QObject::connect(&insert_after_action, &QAction::triggered, this,
                   [&window_body]() -> auto {
                     add_insert_row(window_body,
                                    get_row_after_selection(window_body));
                   });

  QObject::connect(
      &insert_into_start_action, &QAction::triggered, this,
      [&window_body]() -> auto { add_insert_row(window_body, 0); });

  QObject::connect(&insert_modulation_after_action, &QAction::triggered, this,
                   [&window_body]() -> auto {
                     add_insert_modulation(
                         window_body, get_row_after_selection(window_body));
                   });

  QObject::connect(
      &insert_modulation_into_start_action, &QAction::triggered, this,
      [&window_body]() -> auto { add_insert_modulation(window_body, 0); });
}
