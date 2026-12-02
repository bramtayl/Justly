#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/Section.hpp"

struct SwitchTable;

// the song's sections. Their chords are edited in the timeline, so this only
// renames, inserts, and removes them
struct SectionsModel : public UndoRowsModel<Section> {
  SwitchTable& switch_table;

  explicit SectionsModel(SwitchTable& switch_table_input,
                         QUndoStack& undo_stack, Song& song_input);

  // the chords column counts the open section's chords too, which aren't in
  // its row
  [[nodiscard]] auto data(const QModelIndex& index, int role) const
      -> QVariant override;

  // names must be unique and not empty
  [[nodiscard]] auto check_cell(int column_number,
                                const QVariant& new_value) const
      -> bool override;

  [[nodiscard]] auto make_empty_row() const -> Section override;

  // how the section changes the key, velocity, and tempo, and how long it is
  [[nodiscard]] auto get_status(int row_number, const Section& section) const
      -> QString override;

  // renames the section's arrangement rows too
  [[nodiscard]] auto make_set_cell(const QModelIndex& index,
                                   const QVariant& new_value)
      -> QUndoCommand* override;

  Q_DECLARE_TR_FUNCTIONS(SectionsModel)
};

// inserts sections, or, if backwards, removes them, keeping the open
// section's chords where they belong. Removing the open section opens
// another
struct InsertRemoveSections : public QUndoCommand {
  SectionsModel& sections_model;
  const int first_row_number;
  // with their chords
  const QList<Section> new_rows;
  const bool backwards;
  // the open section, and its arrangement row, before removing it, if
  // removing it, or -1
  const int removed_section_number;
  const int removed_arrangement_row_number;

  InsertRemoveSections(SectionsModel& sections_model_input,
                       int first_row_number_input,
                       QList<Section> new_rows_input, bool backwards_input);

  void insert();

  void remove();

  void undo() override;

  void redo() override;
};

// nullptr, after warning, if the arrangement plays any of the sections
[[nodiscard]] auto make_remove_sections_command(SectionsModel& sections_model,
                                                int first_row_number,
                                                int number_of_rows)
    -> QUndoCommand*;

// the song's arrangement
struct ArrangementModel : public UndoRowsModel<ArrangementRow> {
  explicit ArrangementModel(QWidget& parent_input, QUndoStack& undo_stack,
                            Song& song_input);

  // the chords column counts the chords of the row's section
  [[nodiscard]] auto data(const QModelIndex& index, int role) const
      -> QVariant override;

  // plays the open section
  [[nodiscard]] auto make_empty_row() const -> ArrangementRow override;

  // the key, velocity, and tempo the row plays its section with, and when
  [[nodiscard]] auto get_status(int row_number, const ArrangementRow& row) const
      -> QString override;
};

// after opening another section: the notes tables point into the old
// timeline, so this detaches them, and tells the timeline model its rows
// changed
void reset_timeline_models(SwitchTable& switch_table, Song& song);
