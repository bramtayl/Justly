#include "song/Song.hpp"

#include "rows/Chord.hpp"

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

auto get_play_state_before_chord(const Song& song, const int chord_number)
    -> PlayState {
  auto play_state = initialize_playstate(song);
  walk_chords(play_state, song.chords, 0, chord_number,
              [](int /*chord_number*/, const Chord& /*chord*/) -> void {});
  return play_state;
}

auto get_play_state_at_chord(const Song& song, const int chord_number)
    -> PlayState {
  auto play_state = get_play_state_before_chord(song, chord_number);
  modulate(play_state, song.chords.at(chord_number));
  return play_state;
}

auto get_chord_start_times(const Song& song) -> QList<double> {
  QList<double> chord_start_times;
  auto play_state = initialize_playstate(song);
  walk_chords(play_state, song.chords, 0, static_cast<int>(song.chords.size()),
              [&chord_start_times, &play_state](
                  int /*chord_number*/, const Chord& /*chord*/) -> void {
                chord_start_times.push_back(play_state.current_time);
              });
  return chord_start_times;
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

auto get_pitched_status(const double frequency, const PlayState& play_state,
                        const double velocity, const double beats_double)
    -> QString {
  static const auto CENTS_PER_HALFSTEP = 100;
  const auto midi_float = frequency_to_midi_number(frequency);
  const auto closest_midi = to_int(midi_float);
  const auto cents = to_int((midi_float - closest_midi) * CENTS_PER_HALFSTEP);

  const auto frequency_string = QString::number(frequency);
  const auto note_name = get_note_name(closest_midi);
  const auto velocity_string = QString::number(to_int(velocity));
  const auto tempo_string = QString::number(to_int(play_state.current_tempo));
  const auto start_string = QString::number(to_int(play_state.current_time));
  const auto duration_string = QString::number(to_int(
      get_duration_in_milliseconds(play_state.current_tempo, beats_double)));
  if (cents == 0) {
    return Song::tr(
               "%1 Hz ≈ %2; Velocity %3; %4 bpm; Start at %5 ms; "
               "Duration %6 ms")
        .arg(frequency_string, note_name, velocity_string, tempo_string,
             start_string, duration_string);
  }
  return (cents > 0 ? Song::tr("%1 Hz ≈ %2 + %3 cents; Velocity %4; %5 "
                               "bpm; Start at %6 ms; Duration %7 ms")
                    : Song::tr("%1 Hz ≈ %2 − %3 cents; Velocity %4; %5 "
                               "bpm; Start at %6 ms; Duration %7 ms"))
      .arg(frequency_string, note_name, QString::number(abs(cents)),
           velocity_string, tempo_string, start_string, duration_string);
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
