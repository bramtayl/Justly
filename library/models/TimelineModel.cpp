#include "models/TimelineModel.hpp"

#include "song/Song.hpp"

auto TimelineModel::get_status(const int row_number, const Chord& chord) const
    -> QString {
  auto play_state = get_play_state_at_row(song, row_number);
  return get_pitched_status(play_state.current_key, play_state,
                            play_state.current_velocity,
                            rational_to_double(chord.beats));
}

auto TimelineModel::make_empty_row() const -> Chord {
  const auto& voice_filter = song.voice_filter;
  if (!voice_filter.has_value()) {
    return Chord();
  }
  // for the first voice being viewed, pitched first
  Chord chord;
  const auto& pitched_voice_names = voice_filter->pitched_voice_names;
  if (!pitched_voice_names.empty()) {
    PitchedNote note;
    note.voice_name = pitched_voice_names.at(0);
    chord.pitched_notes.push_back(std::move(note));
  } else {
    UnpitchedNote note;
    note.voice_name = voice_filter->unpitched_voice_names.at(0);
    chord.unpitched_notes.push_back(std::move(note));
  }
  return chord;
}

auto TimelineModel::flags(const QModelIndex& index) const -> Qt::ItemFlags {
  const auto row_flags = UndoRowsModel::flags(index);
  if (song.voice_filter.has_value() && is_modulation_column(index.column())) {
    return row_flags & ~Qt::ItemIsEditable;
  }
  return row_flags;
}
