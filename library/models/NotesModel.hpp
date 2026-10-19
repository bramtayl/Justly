#pragma once

#include "models/UndoRowsModel.hpp"
#include "rows/PitchedNote.hpp"
#include "rows/UnpitchedNote.hpp"
#include "song/Song.hpp"

template <NoteInterface SubNote>
struct NotesModel : public UndoRowsModel<SubNote> {
  explicit NotesModel(QWidget& parent_input, QUndoStack& undo_stack, Song& song)
      : UndoRowsModel<SubNote>(parent_input, undo_stack, song) {}

  [[nodiscard]] auto make_empty_row() const -> SubNote override {
    SubNote sub_note;
    sub_note.voice_name = get_voices<SubNote>(this->song).at(0).name;
    return sub_note;
  }

  [[nodiscard]] auto get_status(const int /*row_number*/,
                                const SubNote& sub_note) const
      -> QString override {
    const auto& song = this->song;
    auto play_state = get_play_state_at_chord(song, this->parent_chord_number);
    const auto velocity =
        get_note_velocity(song, sub_note, play_state.current_velocity);
    const auto beats_double = rational_to_double(sub_note.beats);
    if constexpr (SubNote::is_pitched()) {
      return get_pitched_status(
          play_state.current_key * interval_to_double(sub_note.interval),
          play_state, velocity, beats_double);
    } else {
      return QObject::tr("Velocity %1; %2 bpm; Start at %3 ms; Duration %4 ms")
          .arg(to_int(velocity))
          .arg(to_int(play_state.current_tempo))
          .arg(to_int(play_state.current_time))
          .arg(to_int(get_duration_in_milliseconds(play_state.current_tempo,
                                                   beats_double)));
    }
  }
};

using PitchedNotesModel = NotesModel<PitchedNote>;
using UnpitchedNotesModel = NotesModel<UnpitchedNote>;
