#include "models/SectionsModel.hpp"

#include <QtWidgets/QMessageBox>

#include "column_numbers/ArrangementColumn.hpp"
#include "column_numbers/SectionColumn.hpp"
#include "song/Song.hpp"
#include "widgets/SwitchTable.hpp"

namespace {

const auto SECTION_NAME_COLUMN = static_cast<int>(SectionColumn::name_column);

void warn_section_name(QWidget& parent, const QString& message) {
  QMessageBox::warning(&parent, SectionsModel::tr("Section name error"),
                       message);
}

// renames a section, and the arrangement rows that play it
struct RenameSection : public QUndoCommand {
  SectionsModel& sections_model;
  const int row_number;
  const QString old_name;
  const QString new_name;

  RenameSection(SectionsModel& sections_model_input, const int row_number_input,
                QString new_name_input)
      : sections_model(sections_model_input),
        row_number(row_number_input),
        old_name(sections_model.get_rows().at(row_number).name),
        new_name(std::move(new_name_input)) {}

  void rename(const QString& from_name, const QString& to_name) {
    emit sections_model.open_table_for_chord_number(-1);
    for (auto& arrangement_row : sections_model.song.arrangement) {
      if (arrangement_row.section_name == from_name) {
        arrangement_row.section_name = to_name;
      }
    }
    sections_model.set_cell(row_number, SECTION_NAME_COLUMN, to_name);
  }

  void undo() override { rename(new_name, old_name); }

  void redo() override { rename(old_name, new_name); }
};

[[nodiscard]] auto in_rows(const int row_number, const int first_row_number,
                           const int number_of_rows) -> bool {
  return first_row_number <= row_number &&
         row_number < first_row_number + number_of_rows;
}

}  // namespace

SectionsModel::SectionsModel(SwitchTable& switch_table_input,
                             QUndoStack& undo_stack, Song& song_input)
    : UndoRowsModel(switch_table_input, undo_stack, song_input),
      switch_table(switch_table_input) {}

auto SectionsModel::data(const QModelIndex& index, const int role) const
    -> QVariant {
  if (index.column() == static_cast<int>(SectionColumn::chords_column) &&
      (role == Qt::DisplayRole || role == Qt::EditRole)) {
    return get_section_timeline(song, index.row()).size();
  }
  return UndoRowsModel::data(index, role);
}

auto SectionsModel::check_cell(const int column_number,
                               const QVariant& new_value) const -> bool {
  if (column_number != SECTION_NAME_COLUMN) {
    return true;
  }
  const auto new_name = variant_to<QString>(new_value);
  if (new_name.isEmpty()) {
    warn_section_name(parent, SectionsModel::tr("Section name is empty!"));
    return false;
  }
  if (get_section_number(get_rows(), new_name) >= 0) {
    warn_section_name(
        parent,
        SectionsModel::tr("Section \"%1\" already exists!").arg(new_name));
    return false;
  }
  return true;
}

auto SectionsModel::make_empty_row() const -> Section {
  Section section;
  section.name = get_new_section_name(song.sections);
  return section;
}

auto SectionsModel::get_status(const int row_number,
                               const Section& /*section*/) const -> QString {
  // the open section's chords aren't in its row
  return get_section_status(get_section_timeline(song, row_number));
}

auto SectionsModel::make_set_cell(const QModelIndex& index,
                                  const QVariant& new_value) -> QUndoCommand* {
  Q_ASSERT(index.column() == SECTION_NAME_COLUMN);
  return new RenameSection(  // NOLINT(cppcoreguidelines-owning-memory)
      *this, index.row(), variant_to<QString>(new_value));
}

InsertRemoveSections::InsertRemoveSections(SectionsModel& sections_model_input,
                                           const int first_row_number_input,
                                           QList<Section> new_rows_input,
                                           const bool backwards_input)
    : sections_model(sections_model_input),
      first_row_number(first_row_number_input),
      new_rows(std::move(new_rows_input)),
      backwards(backwards_input),
      removed_section_number(backwards &&
                                     in_rows(sections_model.song.section_number,
                                             first_row_number,
                                             static_cast<int>(new_rows.size()))
                                 ? sections_model.song.section_number
                                 : -1),
      removed_arrangement_row_number(
          removed_section_number >= 0
              ? sections_model.song.arrangement_row_number
              : -1) {}

void InsertRemoveSections::insert() {
  emit sections_model.open_table_for_chord_number(-1);
  auto& song = sections_model.song;
  const auto number_of_rows = static_cast<int>(new_rows.size());
  sections_model.insert_rows(first_row_number, new_rows, 0,
                             Section::get_number_of_columns() - 1);
  if (song.section_number >= first_row_number) {
    song.section_number = song.section_number + number_of_rows;
  }
  // reopen the section removing it opened another instead of
  if (removed_section_number >= 0) {
    open_section(song, removed_section_number, removed_arrangement_row_number);
    reset_timeline_models(sections_model.switch_table, song);
  }
}

void InsertRemoveSections::remove() {
  emit sections_model.open_table_for_chord_number(-1);
  auto& song = sections_model.song;
  const auto number_of_rows = static_cast<int>(new_rows.size());
  if (in_rows(song.section_number, first_row_number, number_of_rows)) {
    // the first section that's left
    open_section(song, first_row_number == 0 ? number_of_rows : 0);
    reset_timeline_models(sections_model.switch_table, song);
  }
  sections_model.remove_rows(first_row_number, number_of_rows);
  if (song.section_number >= first_row_number) {
    song.section_number = song.section_number - number_of_rows;
  }
}

void InsertRemoveSections::undo() {
  if (backwards) {
    insert();
  } else {
    remove();
  }
}

void InsertRemoveSections::redo() {
  if (backwards) {
    remove();
  } else {
    insert();
  }
}

auto make_remove_sections_command(SectionsModel& sections_model,
                                  const int first_row_number,
                                  const int number_of_rows) -> QUndoCommand* {
  const auto& song = sections_model.song;
  const auto removed_sections =
      get_full_sections(song).mid(first_row_number, number_of_rows);
  for (const auto& section : removed_sections) {
    if (std::ranges::any_of(
            song.arrangement,
            [&section](const ArrangementRow& arrangement_row) -> bool {
              return arrangement_row.section_name == section.name;
            })) {
      QMessageBox::warning(
          &sections_model.parent, SectionsModel::tr("Remove error"),
          SectionsModel::tr("The arrangement plays section \"%1\"; remove it "
                            "from the arrangement first")
              .arg(section.name));
      return nullptr;
    }
  }
  return new InsertRemoveSections(  // NOLINT(cppcoreguidelines-owning-memory)
      sections_model, first_row_number, removed_sections, true);
}

ArrangementModel::ArrangementModel(QWidget& parent_input,
                                   QUndoStack& undo_stack, Song& song_input)
    : UndoRowsModel(parent_input, undo_stack, song_input) {}

auto ArrangementModel::data(const QModelIndex& index, const int role) const
    -> QVariant {
  if (index.column() == static_cast<int>(ArrangementColumn::chords_column) &&
      (role == Qt::DisplayRole || role == Qt::EditRole)) {
    return get_section_timeline(
               song,
               get_section_number(song.sections,
                                  get_rows().at(index.row()).section_name))
        .size();
  }
  return UndoRowsModel::data(index, role);
}

auto ArrangementModel::make_empty_row() const -> ArrangementRow {
  ArrangementRow arrangement_row;
  arrangement_row.section_name = song.sections.at(song.section_number).name;
  return arrangement_row;
}

auto ArrangementModel::get_status(const int row_number,
                                  const ArrangementRow& /*row*/) const
    -> QString {
  return get_modulation_status(get_arrangement_play_state(song, row_number));
}

void reset_timeline_models(SwitchTable& switch_table, Song& song) {
  switch_table.pitched_notes_model.set_rows_pointer();
  switch_table.unpitched_notes_model.set_rows_pointer();
  switch_table.timeline_model.replace_all_rows(song.timeline);
}
