#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/PitchedNote.hpp"
#include "rows/UnpitchedNote.hpp"
#include "song/Song.hpp"

template <NoteInterface SubNote>
struct NotesModel : public UndoRowsModel<SubNote> {
  explicit NotesModel(QWidget& parent_input, QUndoStack& undo_stack, Song& song)
      : UndoRowsModel<SubNote>(parent_input, undo_stack, song) {}

  // for the first voice being viewed, if any, or else the first voice
  [[nodiscard]] auto make_empty_row() const -> SubNote override {
    SubNote sub_note;
    const auto& voice_filter = this->song.voice_filter;
    sub_note.voice_name =
        voice_filter.has_value() &&
                !get_filter_names<SubNote>(*voice_filter).empty()
            ? get_filter_names<SubNote>(*voice_filter).at(0)
            : get_voices<SubNote>(this->song).at(0).name;
    return sub_note;
  }

  [[nodiscard]] auto get_status(const int /*row_number*/,
                                const SubNote& sub_note) const
      -> QString override {
    const auto& song = this->song;
    auto play_state = get_play_state_at_row(song, this->parent_chord_number);
    const auto velocity =
        get_note_velocity(song, sub_note, play_state.current_velocity);
    const auto beats_double = rational_to_double(sub_note.beats);
    if constexpr (SubNote::is_pitched()) {
      return get_pitched_status(
          play_state.current_key * interval_to_double(sub_note.interval),
          play_state, velocity, beats_double);
    } else {
      return get_unpitched_status(play_state, velocity, beats_double);
    }
  }
};

using PitchedNotesModel = NotesModel<PitchedNote>;
using UnpitchedNotesModel = NotesModel<UnpitchedNote>;
