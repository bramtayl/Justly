#include "models/ChordsModel.hpp"

#include "song/Song.hpp"

auto ChordsModel::get_status(const int row_number, const Chord& chord) const
    -> QString {
  auto play_state = get_play_state_at_chord(song, row_number);
  return get_pitched_status(play_state.current_key, play_state,
                            play_state.current_velocity,
                            rational_to_double(chord.beats));
}
