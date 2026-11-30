#include "models/TimelineModel.hpp"

#include "song/Song.hpp"

auto TimelineModel::get_status(const int row_number, const Chord& chord) const
    -> QString {
  auto play_state = get_play_state_at_row(song, row_number);
  return get_pitched_status(play_state.current_key, play_state,
                            play_state.current_velocity,
                            rational_to_double(chord.beats));
}

auto TimelineModel::make_empty_row_like(const Chord& row) const -> Chord {
  return make_empty_chord_like(row);
}

auto TimelineModel::make_empty_row() const -> Chord {
  const auto& voice_filter = song.voice_filter;
  if (!voice_filter.has_value()) {
    return Chord();
  }
  Chord chord;
  if (voice_filter->is_pitched) {
    PitchedNote note;
    note.voice_name = voice_filter->voice_name;
    chord.pitched_notes.push_back(std::move(note));
  } else {
    UnpitchedNote note;
    note.voice_name = voice_filter->voice_name;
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

auto TimelineModel::data(const QModelIndex& index, const int role) const
    -> QVariant {
  // a dash shows the chord doesn't modulate, unlike a blank, which shows it
  // modulates by a default value
  if (role == Qt::DisplayRole && is_modulation_column(index.column()) &&
      !get_rows().at(index.row()).modulation.has_value()) {
    return NO_MODULATION_TEXT;
  }
  return UndoRowsModel::data(index, role);
}
