#include "song/Song.hpp"

#include "rows/TimelineRow.hpp"

Song::Song() : starting_key(midi_number_to_frequency(DEFAULT_STARTING_MIDI)) {}

auto get_octave_degree(int midi_interval) -> std::tuple<int, int> {
  const int octave =
      to_int(std::floor((1.0 * midi_interval) / HALFSTEPS_PER_OCTAVE));
  return std::make_tuple(octave,
                         midi_interval - (octave * HALFSTEPS_PER_OCTAVE));
}

auto initialize_playstate(const Song& song, const double current_time)
    -> PlayState {
  return {.current_time = current_time,
          .current_key = song.starting_key,
          .current_velocity = song.starting_velocity,
          .current_tempo = song.starting_tempo};
}

auto get_play_state_before_row(const Song& song, const int row_number)
    -> PlayState {
  auto play_state = initialize_playstate(song);
  walk_timeline(play_state, song.timeline, 0, row_number,
                [](int /*row_number*/, const TimelineRow& /*row*/) -> void {});
  return play_state;
}

auto get_play_state_at_row(const Song& song, const int row_number)
    -> PlayState {
  auto play_state = get_play_state_before_row(song, row_number);
  modulate(play_state, song.timeline.at(row_number));
  return play_state;
}

auto get_row_start_times(const Song& song) -> QList<double> {
  QList<double> row_start_times;
  auto play_state = initialize_playstate(song);
  walk_timeline(play_state, song.timeline, 0,
                static_cast<int>(song.timeline.size()),
                [&row_start_times, &play_state](
                    int /*row_number*/, const TimelineRow& /*row*/) -> void {
                  row_start_times.push_back(play_state.current_time);
                });
  return row_start_times;
}

auto get_note_name(const int closest_midi) -> QString {
  static const QMap<int, QString> degrees_to_name{
      {0, Song::tr("C")},  {1, Song::tr("C♯")},  {2, Song::tr("D")},
      {3, Song::tr("E♭")}, {4, Song::tr("E")},   {5, Song::tr("F")},
      {6, Song::tr("F♯")}, {7, Song::tr("G")},   {8, Song::tr("A♭")},
      {9, Song::tr("A")},  {10, Song::tr("B♭")}, {11, Song::tr("B")},
  };
  const auto [octave, degree] = get_octave_degree(closest_midi - C_0_MIDI);
  return degrees_to_name[degree] + QString::number(octave);
}

namespace {

// e.g. "261.626 Hz ≈ C4 + 5 cents"
auto get_frequency_description(const double frequency) -> QString {
  static const auto CENTS_PER_HALFSTEP = 100;
  const auto midi_float = frequency_to_midi_number(frequency);
  const auto closest_midi = to_int(midi_float);
  const auto cents = to_int((midi_float - closest_midi) * CENTS_PER_HALFSTEP);

  const auto frequency_string = QString::number(frequency);
  const auto note_name = get_note_name(closest_midi);
  if (cents == 0) {
    return Song::tr("%1 Hz ≈ %2").arg(frequency_string, note_name);
  }
  return (cents > 0 ? Song::tr("%1 Hz ≈ %2 + %3 cents")
                    : Song::tr("%1 Hz ≈ %2 − %3 cents"))
      .arg(frequency_string, note_name, QString::number(abs(cents)));
}

}  // namespace

auto get_pitched_status(const double frequency, const PlayState& play_state,
                        const double velocity, const double beats_double)
    -> QString {
  return Song::tr("%1; Velocity %2; %3 bpm; Start at %4 ms; Duration %5 ms")
      .arg(get_frequency_description(frequency))
      .arg(to_int(velocity))
      .arg(to_int(play_state.current_tempo))
      .arg(to_int(play_state.current_time))
      .arg(to_int(get_duration_in_milliseconds(play_state.current_tempo,
                                               beats_double)));
}

auto get_modulation_status(const PlayState& play_state) -> QString {
  return Song::tr("Key %1; Velocity %2; %3 bpm; Start at %4 ms")
      .arg(get_frequency_description(play_state.current_key))
      .arg(to_int(play_state.current_velocity))
      .arg(to_int(play_state.current_tempo))
      .arg(to_int(play_state.current_time));
}

auto get_unpitched_status(const PlayState& play_state, const double velocity,
                          const double beats_double) -> QString {
  return Song::tr("Velocity %1; %2 bpm; Start at %3 ms; Duration %4 ms")
      .arg(to_int(velocity))
      .arg(to_int(play_state.current_tempo))
      .arg(to_int(play_state.current_time))
      .arg(to_int(get_duration_in_milliseconds(play_state.current_tempo,
                                               beats_double)));
}
