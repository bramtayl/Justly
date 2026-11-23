#include "models/TimelineModel.hpp"

#include "song/Song.hpp"

auto TimelineModel::get_status(const int row_number,
                               const TimelineRow& row) const -> QString {
  auto play_state = get_play_state_at_row(song, row_number);
  const auto* const chord_pointer = get_chord_pointer(row);
  if (chord_pointer == nullptr) {
    return get_modulation_status(play_state);
  }
  return get_pitched_status(play_state.current_key, play_state,
                            play_state.current_velocity,
                            rational_to_double(chord_pointer->beats));
}

auto TimelineModel::make_empty_row_like(const TimelineRow& row) const
    -> TimelineRow {
  return make_empty_timeline_row_like(row);
}
