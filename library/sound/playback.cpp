#include "sound/playback.hpp"

void initialize_play(Player& player, const Song& song) {
  player.play_state = initialize_playstate(
      song, fluid_sequencer_get_tick(player.sequencer.internal_pointer));

  // the synth keeps whatever program and bend each channel had, but forgetting
  // them here just means the next note on each channel sends its own
  auto& channel_states = player.channel_states;
  Q_ASSERT(channel_states.size() == NUMBER_OF_MIDI_CHANNELS);
  std::ranges::fill(channel_states, ChannelState());
}

auto claim_channel(QList<ChannelState>& channel_states, const Program& program,
                   const MidiPitch& pitch, const double start_time,
                   const double end_time) -> std::optional<ChannelClaim> {
  const auto key_is_free = [&pitch,
                            start_time](const ChannelState& state) -> bool {
    return state.key_free_times.at(pitch.midi_number) <= start_time;
  };

  auto claimed = std::ranges::find_if(
      channel_states,
      [&program, &pitch, &key_is_free](const ChannelState& state) -> bool {
        return state.program_pointer == &program &&
               state.pitch_bend == pitch.pitch_bend && key_is_free(state);
      });
  const auto is_new = claimed == channel_states.end();
  if (is_new) {
    claimed = std::ranges::min_element(
        channel_states, {},
        [](const ChannelState& state) -> double { return state.free_time; });
    if (claimed->free_time > start_time) {
      return std::nullopt;
    }
    claimed->program_pointer = &program;
    claimed->pitch_bend = pitch.pitch_bend;
  }

  claimed->key_free_times.at(pitch.midi_number) = end_time;
  claimed->free_time =
      std::max(claimed->free_time, end_time + program.release_milliseconds);
  return ChannelClaim{.channel_number = static_cast<int>(
                          std::distance(channel_states.begin(), claimed)),
                      .is_new = is_new};
}

namespace {

// message has %1 for the frequency, %2 for the chord number, %3 for the note
// number, and %4 for the limit
void warn_frequency(QWidget& parent, const QString& message,
                    const double frequency, const int chord_number,
                    const int note_number, const double limit) {
  QMessageBox::warning(&parent, Player::tr("Frequency error"),
                       message.arg(QString::number(frequency, 'g', 3),
                                   QString::number(chord_number + 1),
                                   QString::number(note_number + 1),
                                   QString::number(limit, 'g', 3)));
}

// still a double, since compounded velocity ratios can far exceed what a short
// holds; only narrow to the short FluidSynth takes after checking
// MAX_VELOCITY
[[nodiscard]] auto round_velocity(const double velocity) -> double {
  return std::round(velocity);
}

// the nearest MIDI key to the event's exact pitch, and the bend to reach it;
// nullopt (after warning) if the frequency is out of MIDI range
[[nodiscard]] auto get_closest_midi(Player& player, const NoteEvent& event)
    -> std::optional<MidiPitch> {
  static const auto BEND_PER_HALFSTEP = 4096;
  static const auto MAX_FREQUENCY = 12911.41;  // MIDI 127 plus half step
  static const auto QUARTER_STEP = 0.5;

  auto& parent = player.parent;
  const auto frequency = event.frequency;
  static const auto minimum_frequency =
      midi_number_to_frequency(0 - QUARTER_STEP);
  if (frequency < minimum_frequency) {
    warn_frequency(parent,
                   Player::tr("Frequency %1 for chord %2, pitched note %3 "
                              "less than minimum frequency %4"),
                   frequency, event.chord_number, event.note_number,
                   minimum_frequency);
    return {};
  }

  if (frequency >= MAX_FREQUENCY) {
    warn_frequency(parent,
                   Player::tr("Frequency %1 for chord %2, pitched note %3 "
                              "greater than or equal to maximum frequency %4"),
                   frequency, event.chord_number, event.note_number,
                   MAX_FREQUENCY);
    return {};
  }

  const auto midi_float = frequency_to_midi_number(frequency);
  const auto closest_midi = static_cast<short>(round(midi_float));
  // the integer bend actually sent, so near-identical pitches (e.g. octaves)
  // compare equal when looking for a channel to share
  return MidiPitch{closest_midi,
                   ZERO_PITCH_BEND +
                       to_int((midi_float - closest_midi) * BEND_PER_HALFSTEP)};
}

// the event checked for pitch and velocity; nullopt (after warning) if it
// can't play
[[nodiscard]] auto plan_event(Player& player, const Song& song,
                              const NoteEvent& event)
    -> std::optional<PlannedNote> {
  const auto is_pitched = event.is_pitched;
  const auto voice_number = event.voice_number;

  const auto velocity = round_velocity(event.velocity);
  if (velocity > MAX_VELOCITY) {
    QMessageBox::warning(
        &player.parent, Player::tr("Velocity error"),
        (is_pitched
             ? Player::tr(
                   "Velocity %1 exceeds %2 for chord %3, pitched note %4")
             : Player::tr(
                   "Velocity %1 exceeds %2 for chord %3, unpitched note %4"))
            .arg(QString::number(velocity), QString::number(MAX_VELOCITY),
                 QString::number(event.chord_number + 1),
                 QString::number(event.note_number + 1)));
    return std::nullopt;
  }

  std::optional<MidiPitch> maybe_pitch;
  if (is_pitched) {
    maybe_pitch = get_closest_midi(player, event);
  } else {
    maybe_pitch =
        MidiPitch{.midi_number = static_cast<short>(
                      song.unpitched_voices.at(voice_number).midi_number)};
  }
  if (!maybe_pitch.has_value()) {
    return std::nullopt;
  }

  const auto& voice =
      is_pitched
          ? static_cast<const Voice&>(song.pitched_voices.at(voice_number))
          : song.unpitched_voices.at(voice_number);
  return PlannedNote{
      .program_pointer =
          &get_voice_program(get_some_programs(is_pitched), voice),
      .pitch = *maybe_pitch,
      .velocity = static_cast<short>(velocity),
      .start_time = event.start_time_milliseconds,
      .end_time = event.start_time_milliseconds + event.duration_milliseconds};
}

}  // namespace

auto play_planned_notes(Player& player, const QList<PlannedNote>& notes)
    -> bool {
  // claims channels on a copy, so nothing changes unless every note fits
  auto channel_states = player.channel_states;
  QList<ChannelClaim> claims;
  for (const auto& note : notes) {
    const auto maybe_claim =
        claim_channel(channel_states, get_reference(note.program_pointer),
                      note.pitch, note.start_time, note.end_time);
    if (!maybe_claim.has_value()) {
      QMessageBox::warning(
          &player.parent, Player::tr("MIDI channel exhausted"),
          Player::tr("More notes are sounding at once than there are "
                     "available MIDI channels"));
      return false;
    }
    claims.push_back(*maybe_claim);
  }
  player.channel_states = std::move(channel_states);

  auto& sequencer = player.sequencer;
  auto& event = player.event;
  for (auto note_number = 0; note_number < notes.size(); ++note_number) {
    const auto& note = notes.at(note_number);
    const auto& program = get_reference(note.program_pointer);
    const auto midi_number = note.pitch.midi_number;
    const auto start_time = note.start_time;
    const auto [channel_number, is_new] = claims.at(note_number);

    if (is_new) {
      fluid_event_program_select(event.get(), channel_number,
                                 player.soundfont_id, program.bank_number,
                                 program.preset_number);
      send_event_at(sequencer, event, start_time);
      fluid_event_pitch_bend(event.get(), channel_number,
                             note.pitch.pitch_bend);
      send_event_at(sequencer, event, start_time);
    }

    fluid_event_noteon(event.get(), channel_number, midi_number, note.velocity);
    send_event_at(sequencer, event, start_time);

    fluid_event_noteoff(event.get(), channel_number, midi_number);
    send_event_at(sequencer, event, note.end_time);
  }
  return true;
}

auto plan_voice(const Player& player, const Voice& voice,
                const short midi_number, const bool is_pitched)
    -> std::optional<PlannedNote> {
  static const auto VOICE_PREVIEW_MILLISECONDS = 1000;

  const auto& play_state = player.play_state;
  const auto velocity = round_velocity(
      play_state.current_velocity * rational_to_double(voice.velocity_ratio));
  if (velocity > MAX_VELOCITY) {
    QMessageBox::warning(
        &player.parent, Player::tr("Velocity error"),
        (is_pitched
             ? Player::tr("Velocity %1 exceeds %2 for pitched voice \"%3\"")
             : Player::tr("Velocity %1 exceeds %2 for unpitched voice \"%3\""))
            .arg(QString::number(velocity), QString::number(MAX_VELOCITY),
                 voice.name));
    return std::nullopt;
  }
  const auto current_time = play_state.current_time;
  return PlannedNote{.program_pointer = &get_voice_program(
                         get_some_programs(is_pitched), voice),
                     .pitch = MidiPitch{.midi_number = midi_number},
                     .velocity = static_cast<short>(velocity),
                     .start_time = current_time,
                     .end_time = current_time + VOICE_PREVIEW_MILLISECONDS};
}

auto play_note_events(Player& player, const Song& song,
                      const QList<NoteEvent>& events) -> bool {
  QList<PlannedNote> planned_notes;
  for (const auto& event : events) {
    const auto maybe_planned_note = plan_event(player, song, event);
    if (!maybe_planned_note.has_value()) {
      return false;
    }
    planned_notes.push_back(*maybe_planned_note);
  }
  return play_planned_notes(player, planned_notes);
}

void update_final_time(Player& player, const double new_final_time) {
  player.final_time = std::max(new_final_time, player.final_time);
}

auto play_timeline_rows(Player& player, const Song& song,
                        const int first_row_number, const int number_of_rows,
                        const int wait_frames) -> bool {
  auto& play_state = player.play_state;
  play_state.current_time = play_state.current_time + wait_frames;
  QList<NoteEvent> events;
  append_timeline_events(events, song, play_state, first_row_number,
                         first_row_number + number_of_rows);
  if (!play_note_events(player, song, events)) {
    return false;
  }
  // time only ever moves forward, so this is the latest time played
  update_final_time(player, play_state.current_time);
  return true;
}

void export_to_file(Player& player, const Song& song,
                    const QString& output_file) {
  Q_ASSERT(output_file.isValidUtf16());

  auto& settings = player.settings;
  auto& event = player.event;
  auto& sequencer = player.sequencer;
  auto& driver = player.driver;

  stop_playing(player);

  driver.reset();

  set_fluid_string(settings, "audio.file.name",
                   output_file.toStdString().c_str());

  set_fluid_int(settings, "synth.lock-memory", 0);

  auto finished = false;
  const auto finished_timer_id = fluid_sequencer_register_client(
      player.sequencer.internal_pointer, "finished timer",
      [](unsigned int /*time*/, fluid_event_t* /*event*/,
         fluid_sequencer_t* /*seq*/, void* data_pointer) -> auto {
        get_reference(static_cast<bool*>(data_pointer)) = true;
      },
      &finished);
  Q_ASSERT(finished_timer_id >= 0);

  initialize_play(player, song);
  // nothing to write if a note can't play, which has already warned about it
  if (play_timeline_rows(player, song, 0,
                         static_cast<int>(song.timeline.size()),
                         EXPORT_PADDING_MILLISECONDS)) {
    set_destination(event, finished_timer_id);
    fluid_event_timer(event.get(), nullptr);
    send_event_at(sequencer, event,
                  player.final_time + EXPORT_PADDING_MILLISECONDS);

    auto* const renderer_pointer = new_fluid_file_renderer(player.synth.get());
    if (renderer_pointer == nullptr) {
      QMessageBox::warning(&player.parent, Player::tr("Export error"),
                           Player::tr("Cannot write to file"));
    } else {
      auto& renderer = get_reference(renderer_pointer);
      while (!finished) {
        if (fluid_file_renderer_process_block(&renderer) != FLUID_OK) {
          QMessageBox::warning(&player.parent, Player::tr("Export error"),
                               Player::tr("Error writing file"));
          break;
        }
      }
      delete_fluid_file_renderer(&renderer);
    }
  }
  // while finished still exists: the sequencer calls its clients' callbacks
  // once more when it's destroyed
  fluid_sequencer_unregister_client(sequencer.internal_pointer,
                                    finished_timer_id);

  set_destination(event, player.sequencer.sequencer_id);
  set_fluid_int(settings, "synth.lock-memory", 1);
  player.driver =
      make_audio_driver(player.parent, player.settings, player.synth);
}
