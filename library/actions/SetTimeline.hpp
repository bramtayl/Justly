#pragma once

#include <QtCore/QCoreApplication>
#include <QtGui/QUndoCommand>

#include "rows/RowType.hpp"
#include "song/Song.hpp"

class QUndoStack;
struct SwitchTable;

// which table is shown, and which of its cells are selected
struct TableState {
  // the open section, and the arrangement row it was opened through; -1 to
  // keep the open one
  int section_number = -1;
  int arrangement_row_number = -1;
  RowType row_type = RowType::timeline_type;
  int chord_number = -1;
  bool has_selection = false;
  int first_row_number = 0;
  int last_row_number = 0;
  int left_column = 0;
  int right_column = 0;
};

[[nodiscard]] auto get_table_state(const SwitchTable& switch_table)
    -> TableState;

// opens the section table_state says, and shows full_timeline, its chords, as
// voice_filter sees them, in the table table_state says, if it still exists,
// and otherwise in the timeline
void show_full_timeline(SwitchTable& switch_table, Song& song,
                        QList<Chord> full_timeline,
                        const std::optional<VoiceFilter>& voice_filter,
                        const TableState& table_state);

// replaces the song's whole timeline, so it can undo any edit to the timeline
// or its notes, whether made while viewing every voice or one. Undoing or
// redoing goes back to the view, table, and cells of the edit
struct SetTimeline : public QUndoCommand {
  SwitchTable& switch_table;
  Song& song;
  const std::optional<VoiceFilter> voice_filter;
  const QList<Chord> old_full_timeline;
  const QList<Chord> new_full_timeline;
  const TableState old_table_state;
  const TableState new_table_state;

  SetTimeline(SwitchTable& switch_table_input, Song& song_input,
              std::optional<VoiceFilter> voice_filter_input,
              QList<Chord> old_full_timeline_input,
              QList<Chord> new_full_timeline_input,
              const TableState& old_table_state_input,
              const TableState& new_table_state_input);

  void undo() override;

  void redo() override;
};

// Runs command, which edits the timeline or notes table, to see what it
// changes, then pushes a SetTimeline that makes the same change to the song.
// While viewing one voice, that merges the voice's timeline back into the
// song's (see merge_voice_timeline). With keep_later_timing, a timeline edit
// that changes how long its chords last takes the difference from a
// neighboring chord, so the chords after it start at the same time. With
// keep_later_modulation, a timeline edit that changes how its chords
// modulate changes the next chord's modulation the opposite way, so the
// chords after it keep their key, velocity, and tempo. Warns and pushes
// nothing if the edit isn't possible
void push_timeline_edit(SwitchTable& switch_table, Song& song,
                        QUndoStack& undo_stack, QUndoCommand* command);

struct TimelineEdit {
  Q_DECLARE_TR_FUNCTIONS(TimelineEdit)
};
