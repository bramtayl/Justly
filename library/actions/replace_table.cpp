#include "actions/replace_table.hpp"

#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <memory>

#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/TimelineColumn.hpp"
#include "menus/SongMenuBar.hpp"
#include "piano_roll/NotesScene.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"

namespace {

// the names of the voices being viewed, or, if there are many, how many
[[nodiscard]] auto describe_voice_filter(const VoiceFilter& voice_filter)
    -> QString {
  static const auto MAX_NAMED_VOICES = 3;
  const auto voice_names = get_all_filter_names(voice_filter);
  const auto number_of_voices = static_cast<int>(voice_names.size());
  return number_of_voices <= MAX_NAMED_VOICES
             ? voice_names.join(", ")
             : SongMenuBar::tr("%n voices", nullptr, number_of_voices);
}

template <RowInterface SubRow>
void show_model(SwitchTable& switch_table, RowsModel<SubRow>& rows_model,
                const RowType row_type) {
  // before showing the model, so the table makes room for the group's label
  if constexpr (std::same_as<SubRow, Chord>) {
    set_column_group(switch_table.grouped_header, SongMenuBar::tr("Modulation"),
                     static_cast<int>(TimelineColumn::interval_column),
                     static_cast<int>(TimelineColumn::words_column));
  } else if constexpr (std::same_as<SubRow, ArrangementRow>) {
    set_column_group(switch_table.grouped_header, SongMenuBar::tr("Modulation"),
                     static_cast<int>(ArrangementColumn::interval_column),
                     static_cast<int>(ArrangementColumn::words_column));
  } else {
    clear_column_group(switch_table.grouped_header);
  }
  set_model(switch_table, rows_model);
  const auto grid_width = switch_table.showGrid() ? 1 : 0;
  auto row_height = 0;
  for (auto column = 0; column < SubRow::get_number_of_columns(); column++) {
    switch_table.resizeColumnToContents(column);
    if (!column_is_editable<SubRow>(column)) {
      continue;
    }
    const std::unique_ptr<QWidget> editor_pointer(&create_switch_editor(
        switch_table.delegate, nullptr, row_type, column));
    const auto editor_size = editor_pointer->sizeHint();
    switch_table.setColumnWidth(column,
                                std::max(editor_size.width() + grid_width,
                                         switch_table.columnWidth(column)));
    row_height = std::max(row_height, editor_size.height() + grid_width);
  }
  get_reference(switch_table.verticalHeader())
      .setDefaultSectionSize(row_height);
}

template <NoteInterface SubNote>
void show_notes(SwitchTable& switch_table, RowsModel<SubNote>& notes_model,
                QList<SubNote>& notes, const RowType row_type,
                const bool row_type_changed, const int chord_number,
                const int new_note_number) {
  notes_model.set_rows_pointer(&notes, chord_number);
  if (row_type_changed) {
    show_model(switch_table, notes_model, row_type);
  }
  if (new_note_number >= 0) {
    select_row_and_scroll_to(switch_table,
                             notes_model.index(new_note_number, 0));
  }
}

template <RowInterface SubRow>
auto selects_voice_name(const RowsModel<SubRow>& /*rows_model*/,
                        const QItemSelection& selection) -> bool {
  if constexpr (VoiceInterface<SubRow>) {
    return std::ranges::any_of(
        selection, [](const QItemSelectionRange& range) -> bool {
          return range.contains(range.top(), SubRow::get_name_column(),
                                range.parent());
        });
  } else {
    return false;
  }
}

auto every_row_selected(const QAbstractItemModel& model,
                        const QItemSelection& selection) -> bool {
  return selection.size() == 1 &&
         get_number_of_rows(selection.at(0)) >= model.rowCount();
}

void update_piano_roll_selection(PianoRollWidget& piano_roll_widget,
                                 const WindowBody& window_body) {
  set_piano_roll_selection(
      piano_roll_widget.notes_scene,
      get_table_selection(window_body.table_with_heading.switch_table));
}

void update_actions(SongMenuBar& song_menu_bar, WindowBody& window_body,
                    const QItemSelectionModel& selector) {
  auto& edit_menu = song_menu_bar.edit_menu;
  auto& controls_column = window_body.controls_column;

  const auto selection = selector.selection();

  const auto anything_selected = !selection.empty();

  const auto& switch_table = window_body.table_with_heading.switch_table;

  const auto current_row_type = switch_table.delegate.current_row_type;
  const auto is_voice = is_voice_type(current_row_type);
  // sections can only be renamed, inserted, and removed
  const auto is_section = current_row_type == RowType::section_type;

  set_interval_rows_are_enabled(
      controls_column,
      anything_selected && (current_row_type == RowType::timeline_type ||
                            current_row_type == RowType::pitched_note_type ||
                            current_row_type == RowType::arrangement_type));

  song_menu_bar.play_menu.play_action.setEnabled(anything_selected &&
                                                 !is_section);
  song_menu_bar.play_menu.play_to_end_action.setEnabled(
      anything_selected && !is_voice && !is_section);

  const auto name_column_selected = apply_to_current_model(
      switch_table, [&selection](const auto& rows_model) -> bool {
        return selects_voice_name(rows_model, selection);
      });
  const auto can_copy_paste =
      anything_selected && !name_column_selected && !is_section;

  edit_menu.cut_action.setEnabled(can_copy_paste);
  edit_menu.copy_action.setEnabled(can_copy_paste);
  auto& paste_menu = edit_menu.paste_menu;
  paste_menu.paste_over_action.setEnabled(can_copy_paste);
  paste_menu.paste_after_action.setEnabled(can_copy_paste && !is_voice);
  paste_menu.paste_into_start_action.setEnabled(!is_voice && !is_section);
  edit_menu.delete_cells_action.setEnabled(can_copy_paste);
  // there's always at least one voice of each kind, and one section
  const auto removing_every_row =
      (is_voice || is_section) &&
      every_row_selected(get_reference(switch_table.model()), selection);
  edit_menu.remove_rows_action.setEnabled(anything_selected &&
                                          !removing_every_row);

  edit_menu.insert_menu.insert_after_action.setEnabled(anything_selected);
}

}  // namespace

void replace_table(SongMenuBar& song_menu_bar, WindowBody& window_body,
                   const RowType new_row_type, const int new_chord_number,
                   PianoRollWidget& piano_roll_widget,
                   const int new_note_number) {
  auto& table_with_heading = window_body.table_with_heading;
  auto& switch_table = table_with_heading.switch_table;
  auto& view_menu = song_menu_bar.view_menu;

  auto& timeline = window_body.song.timeline;
  const auto to_notes = is_note_type(new_row_type);

  const auto old_row_type = switch_table.delegate.current_row_type;
  const auto row_type_changed = old_row_type != new_row_type;

  view_menu.previous_chord_action.setEnabled(to_notes && new_chord_number > 0);
  view_menu.next_chord_action.setEnabled(to_notes && new_chord_number <
                                                         timeline.size() - 1);
  view_menu.back_to_timeline_action.setEnabled(new_row_type !=
                                               RowType::timeline_type);
  view_menu.edit_pitched_voices_action.setEnabled(new_row_type !=
                                                  RowType::pitched_voice_type);
  view_menu.edit_unpitched_voices_action.setEnabled(
      new_row_type != RowType::unpitched_voice_type);
  view_menu.edit_sections_action.setEnabled(new_row_type !=
                                            RowType::section_type);
  view_menu.edit_arrangement_action.setEnabled(new_row_type !=
                                               RowType::arrangement_type);

  QString label_text;

  if (new_row_type == RowType::timeline_type) {
    const auto& song = window_body.song;
    const auto& voice_filter = song.voice_filter;
    const auto& section_name = song.sections.at(song.section_number).name;
    label_text =
        voice_filter.has_value()
            ? SongMenuBar::tr("Section %1 for %2")
                  .arg(section_name, describe_voice_filter(*voice_filter))
            : SongMenuBar::tr("Section %1").arg(section_name);

    const auto old_parent_chord_number = get_parent_chord_number(switch_table);

    show_model(switch_table, switch_table.timeline_model, new_row_type);

    if (old_parent_chord_number >= 0) {
      select_row_and_scroll_to(switch_table, switch_table.timeline_model.index(
                                                 old_parent_chord_number, 0));
    }

    switch (old_row_type) {
      case RowType::timeline_type:
      case RowType::pitched_voice_type:
      case RowType::unpitched_voice_type:
      case RowType::section_type:
      case RowType::arrangement_type:
        break;
      case RowType::pitched_note_type:
        switch_table.pitched_notes_model.set_rows_pointer();
        break;
      case RowType::unpitched_note_type:
        switch_table.unpitched_notes_model.set_rows_pointer();
        break;
    }
  } else if (new_row_type == RowType::pitched_voice_type) {
    // the notes tables point into the timeline, which editing voices can
    // replace
    switch_table.pitched_notes_model.set_rows_pointer();
    switch_table.unpitched_notes_model.set_rows_pointer();
    label_text = SongMenuBar::tr("Pitched voices");
    show_model(switch_table, switch_table.pitched_voices_model, new_row_type);
  } else if (new_row_type == RowType::unpitched_voice_type) {
    switch_table.pitched_notes_model.set_rows_pointer();
    switch_table.unpitched_notes_model.set_rows_pointer();
    label_text = SongMenuBar::tr("Unpitched voices");
    show_model(switch_table, switch_table.unpitched_voices_model, new_row_type);
  } else if (new_row_type == RowType::section_type) {
    // the notes tables point into the timeline, which opening another
    // section replaces
    switch_table.pitched_notes_model.set_rows_pointer();
    switch_table.unpitched_notes_model.set_rows_pointer();
    label_text = SongMenuBar::tr("Sections");
    show_model(switch_table, switch_table.sections_model, new_row_type);
  } else if (new_row_type == RowType::arrangement_type) {
    switch_table.pitched_notes_model.set_rows_pointer();
    switch_table.unpitched_notes_model.set_rows_pointer();
    label_text = SongMenuBar::tr("Arrangement");
    show_model(switch_table, switch_table.arrangement_model, new_row_type);
  } else {
    auto& chord = timeline[new_chord_number];
    if (new_row_type == RowType::pitched_note_type) {
      label_text = SongMenuBar::tr("Pitched notes for chord %1")
                       .arg(new_chord_number + 1);
      show_notes(switch_table, switch_table.pitched_notes_model,
                 chord.pitched_notes, new_row_type, row_type_changed,
                 new_chord_number, new_note_number);
    } else {
      Q_ASSERT(new_row_type == RowType::unpitched_note_type);
      label_text = SongMenuBar::tr("Unpitched notes for chord %1")
                       .arg(new_chord_number + 1);
      show_notes(switch_table, switch_table.unpitched_notes_model,
                 chord.unpitched_notes, new_row_type, row_type_changed,
                 new_chord_number, new_note_number);
    }
  }

  table_with_heading.heading.setText(label_text);

  switch_table.delegate.current_row_type = new_row_type;
  auto& selection_model = get_selection_model(switch_table);
  update_actions(song_menu_bar, window_body, selection_model);
  update_piano_roll_selection(piano_roll_widget, window_body);
  // disconnect first to avoid duplicating connection
  QObject::disconnect(&selection_model, &QItemSelectionModel::selectionChanged,
                      &selection_model, nullptr);
  QObject::connect(
      &selection_model, &QItemSelectionModel::selectionChanged,
      &selection_model,
      [&song_menu_bar, &window_body, &selection_model,
       &piano_roll_widget]() -> auto {
        update_actions(song_menu_bar, window_body, selection_model);
        update_piano_roll_selection(piano_roll_widget, window_body);
      });
}
