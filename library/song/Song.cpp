#include "song/Song.hpp"

#include "rows/Chord.hpp"
#include "song/VoiceTimeline.hpp"

Song::Song()
    : starting_key(midi_number_to_frequency(DEFAULT_STARTING_MIDI)),
      sections(make_single_section({})),
      arrangement(make_single_section_arrangement()) {}

auto get_full_timeline(const Song& song) -> const QList<Chord>& {
  return song.voice_filter.has_value() ? song.full_timeline : song.timeline;
}

auto get_full_timeline(Song& song) -> QList<Chord>& {
  return song.voice_filter.has_value() ? song.full_timeline : song.timeline;
}

void set_full_timeline(Song& song, QList<Chord> full_timeline,
                       const std::optional<VoiceFilter>& voice_filter) {
  song.voice_filter = voice_filter;
  if (voice_filter.has_value()) {
    song.timeline = make_voice_timeline(full_timeline, *voice_filter);
    song.full_timeline = std::move(full_timeline);
  } else {
    song.timeline = std::move(full_timeline);
    song.full_timeline.clear();
  }
}

void update_shown_timeline(Song& song) {
  if (song.voice_filter.has_value()) {
    song.timeline = make_voice_timeline(song.full_timeline, *song.voice_filter);
  }
}

auto get_section_timeline(const Song& song, const int section_number)
    -> const QList<Chord>& {
  return section_number == song.section_number
             ? get_full_timeline(song)
             : song.sections.at(section_number).timeline;
}

auto get_section_timeline(Song& song, const int section_number)
    -> QList<Chord>& {
  return section_number == song.section_number
             ? get_full_timeline(song)
             : song.sections[section_number].timeline;
}

auto get_full_sections(const Song& song) -> QList<Section> {
  auto sections = song.sections;
  sections[song.section_number].timeline = get_full_timeline(song);
  return sections;
}

void open_section(Song& song, const int section_number,
                  const int arrangement_row_number) {
  song.arrangement_row_number = arrangement_row_number;
  if (section_number == song.section_number) {
    return;
  }
  auto& sections = song.sections;
  sections[song.section_number].timeline = get_full_timeline(song);
  auto new_timeline = std::move(sections[section_number].timeline);
  sections[section_number].timeline.clear();
  song.section_number = section_number;
  const auto voice_filter = song.voice_filter;
  set_full_timeline(song, std::move(new_timeline), voice_filter);
}

auto get_opening_arrangement_row(const Song& song) -> int {
  const auto& arrangement = song.arrangement;
  const auto& section_name = song.sections.at(song.section_number).name;
  const auto row_number = song.arrangement_row_number;
  if (row_number >= 0 && row_number < arrangement.size() &&
      arrangement.at(row_number).section_name == section_name) {
    return row_number;
  }
  const auto row_iterator = std::ranges::find_if(
      arrangement, [&section_name](const ArrangementRow& row) -> bool {
        return row.section_name == section_name;
      });
  if (row_iterator == arrangement.cend()) {
    return -1;
  }
  return static_cast<int>(row_iterator - arrangement.cbegin());
}

namespace {

[[nodiscard]] auto get_arrangement_row_timeline(const Song& song,
                                                const int row_number)
    -> const QList<Chord>& {
  const auto section_number = get_section_number(
      song.sections, song.arrangement.at(row_number).section_name);
  Q_ASSERT(section_number >= 0);
  return get_section_timeline(song, section_number);
}

}  // namespace

auto get_arrangement_play_state(const Song& song, const int row_number)
    -> PlayState {
  auto play_state = get_starting_play_state(song);
  for (auto previous_row_number = 0; previous_row_number < row_number;
       ++previous_row_number) {
    modulate(play_state, song.arrangement.at(previous_row_number).modulation);
    const auto& timeline =
        get_arrangement_row_timeline(song, previous_row_number);
    walk_timeline(play_state, timeline, 0, static_cast<int>(timeline.size()),
                  [](int /*chord_number*/, const Chord& /*chord*/) -> void {});
  }
  modulate(play_state, song.arrangement.at(row_number).modulation);
  return play_state;
}

auto get_arranged_chord_number(const Song& song, const int row_number) -> int {
  auto chord_number = 0;
  for (auto previous_row_number = 0; previous_row_number < row_number;
       ++previous_row_number) {
    chord_number =
        chord_number +
        static_cast<int>(
            get_arrangement_row_timeline(song, previous_row_number).size());
  }
  return chord_number;
}

void set_sections(Song& song, QList<Section> sections,
                  QList<ArrangementRow> arrangement) {
  Q_ASSERT(!sections.empty());
  auto first_timeline = std::move(sections[0].timeline);
  sections[0].timeline.clear();
  song.sections = std::move(sections);
  song.section_number = 0;
  song.arrangement_row_number = -1;
  song.arrangement = std::move(arrangement);
  set_full_timeline(song, std::move(first_timeline), std::nullopt);
}

auto make_single_section(QList<Chord> timeline) -> QList<Section> {
  return {Section{.name = get_default_section_name(),
                  .timeline = std::move(timeline)}};
}

auto make_single_section_arrangement() -> QList<ArrangementRow> {
  ArrangementRow arrangement_row;
  arrangement_row.section_name = get_default_section_name();
  return {arrangement_row};
}

auto get_arranged_timeline(const Song& song) -> QList<Chord> {
  QList<Chord> arranged_timeline;
  // from arrangement rows whose sections haven't had a chord to put it on yet
  Modulation waiting_modulation;
  for (const auto& arrangement_row : song.arrangement) {
    waiting_modulation =
        combine_modulations(waiting_modulation, arrangement_row.modulation);
    const auto section_number =
        get_section_number(song.sections, arrangement_row.section_name);
    Q_ASSERT(section_number >= 0);
    for (auto chord : get_section_timeline(song, section_number)) {
      chord.modulation =
          combine_modulations(waiting_modulation, chord.modulation);
      waiting_modulation = Modulation();
      arranged_timeline.push_back(std::move(chord));
    }
  }
  return arranged_timeline;
}

auto get_arranged_song(const Song& song) -> Song {
  auto arranged_song = song;
  set_sections(arranged_song, make_single_section(get_arranged_timeline(song)),
               make_single_section_arrangement());
  return arranged_song;
}

auto get_octave_degree(int midi_interval) -> std::tuple<int, int> {
  const int octave =
      to_int(std::floor((1.0 * midi_interval) / HALFSTEPS_PER_OCTAVE));
  return std::make_tuple(octave,
                         midi_interval - (octave * HALFSTEPS_PER_OCTAVE));
}

auto get_starting_play_state(const Song& song, const double current_time)
    -> PlayState {
  return {.current_time = current_time,
          .current_key = song.starting_key,
          .current_velocity = song.starting_velocity,
          .current_tempo = song.starting_tempo};
}

auto initialize_playstate(const Song& song, const double current_time)
    -> PlayState {
  const auto row_number = get_opening_arrangement_row(song);
  if (row_number < 0) {
    return get_starting_play_state(song, current_time);
  }
  auto play_state = get_arrangement_play_state(song, row_number);
  play_state.current_time = current_time;
  return play_state;
}

auto get_play_state_before_row(const Song& song, const int row_number)
    -> PlayState {
  auto play_state = initialize_playstate(song);
  walk_timeline(play_state, song.timeline, 0, row_number,
                [](int /*row_number*/, const Chord& /*row*/) -> void {});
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
                [&row_start_times, &play_state](int /*row_number*/,
                                                const Chord& /*row*/) -> void {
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
