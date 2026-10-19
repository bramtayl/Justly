#pragma once

#include <QtWidgets/QMessageBox>

#include "rows/Note.hpp"
#include "song/Song.hpp"
#include "sound/Player.hpp"

void initialize_play(Player& player, const Song& song);

// the pitch wheel's center, for notes that play their key's own pitch
static const auto ZERO_PITCH_BEND = 8192;

struct MidiPitch {
  short midi_number;
  int pitch_bend = ZERO_PITCH_BEND;
};

// joins a channel already set to program and pitch.pitch_bend if one has
// pitch.midi_number free (see ChannelState), so octaves and repeated pitches
// can share. Otherwise claims the least-recently-busy channel and sends it
// program and pitch bend; nullopt (after warning) if every channel is still
// sounding, so the caller should abort
[[nodiscard]] auto get_channel_number(Player& player, const Program& program,
                                      const MidiPitch& pitch,
                                      double current_time)
    -> std::optional<int>;

// the nearest MIDI key to note's exact pitch, and the bend to reach it;
// nullopt (after warning) if the frequency is out of MIDI range, so the caller
// should abort rather than play a bogus note
[[nodiscard]] auto get_closest_midi(Player& player, const PitchedNote& note,
                                    int chord_number, int note_number)
    -> std::optional<MidiPitch>;

void play_note(Player& player, int channel_number, const Program& program,
               short midi_number, short velocity, double current_time,
               double end_time);

// plays program from the current time until end_time on a free channel,
// shared by notes and voice previews once they've checked pitch and velocity;
// returns false (after warning) if no channel is free
[[nodiscard]] auto play_pitch(Player& player, const Program& program,
                              const MidiPitch& pitch, short velocity,
                              double end_time) -> bool;

[[nodiscard]] inline auto round_velocity(const double velocity) -> short {
  return static_cast<short>(std::round(velocity));
}

template <VoiceInterface SubVoice>
[[nodiscard]] auto play_voices(Player& player, const QList<SubVoice>& voices,
                               const int first_voice_number,
                               const int number_of_voices) -> bool {
  static const auto VOICE_PREVIEW_MILLISECONDS = 1000;

  const auto& play_state = player.play_state;
  const auto& programs = get_some_programs(SubVoice::is_pitched());

  for (auto voice_number = first_voice_number;
       voice_number < first_voice_number + number_of_voices; ++voice_number) {
    const auto& voice = voices.at(voice_number);
    const auto velocity = round_velocity(
        play_state.current_velocity * rational_to_double(voice.velocity_ratio));
    if (velocity > MAX_VELOCITY) {
      QMessageBox::warning(
          &player.parent, QObject::tr("Velocity error"),
          (SubVoice::is_pitched()
               ? QObject::tr("Velocity %1 exceeds %2 for pitched voice \"%3\"")
               : QObject::tr(
                     "Velocity %1 exceeds %2 for unpitched voice \"%3\""))
              .arg(QString::number(velocity), QString::number(MAX_VELOCITY),
                   voice.name));
      return false;
    }
    if (!play_pitch(player, get_voice_program(programs, voice),
                    MidiPitch{.midi_number = voice.get_preview_midi_number()},
                    velocity,
                    play_state.current_time + VOICE_PREVIEW_MILLISECONDS)) {
      return false;
    }
  }
  return true;
}

template <NoteInterface SubNote>
[[nodiscard]] auto play_notes(Player& player, const Song& song,
                              const int chord_number,
                              const QList<SubNote>& sub_notes,
                              const int first_note_number,
                              const int number_of_notes) -> bool {
  const auto& play_state = player.play_state;

  for (auto note_number = first_note_number;
       note_number < first_note_number + number_of_notes; ++note_number) {
    const auto& sub_note = sub_notes.at(note_number);

    std::optional<MidiPitch> maybe_pitch;
    if constexpr (SubNote::is_pitched()) {
      maybe_pitch =
          get_closest_midi(player, sub_note, chord_number, note_number);
    } else {
      maybe_pitch = MidiPitch{.midi_number = static_cast<short>(
                                  get_note_voice(song, sub_note).midi_number)};
    }
    if (!maybe_pitch.has_value()) {
      return false;
    }

    const auto velocity = round_velocity(
        get_note_velocity(song, sub_note, play_state.current_velocity));
    if (velocity > MAX_VELOCITY) {
      QMessageBox::warning(
          &player.parent, QObject::tr("Velocity error"),
          (SubNote::is_pitched()
               ? QObject::tr(
                     "Velocity %1 exceeds %2 for chord %3, pitched note %4")
               : QObject::tr(
                     "Velocity %1 exceeds %2 for chord %3, unpitched note %4"))
              .arg(QString::number(velocity), QString::number(MAX_VELOCITY),
                   QString::number(chord_number + 1),
                   QString::number(note_number + 1)));
      return false;
    }

    if (!play_pitch(player, get_note_program(song, sub_note), *maybe_pitch,
                    velocity,
                    play_state.current_time +
                        get_duration_in_milliseconds(
                            play_state.current_tempo,
                            rational_to_double(sub_note.beats)))) {
      return false;
    }
  }
  return true;
}

template <NoteInterface SubNote>
[[nodiscard]] auto play_all_notes(Player& player, const Song& song,
                                  const int chord_number,
                                  const QList<SubNote>& sub_notes) -> bool {
  return play_notes(player, song, chord_number, sub_notes, 0,
                    static_cast<int>(sub_notes.size()));
}

void update_final_time(Player& player, double new_final_time);

void play_chords(Player& player, const Song& song, int first_chord_number,
                 int number_of_chords, int wait_frames = 0);

void export_to_file(Player& player, const Song& song,
                    const QString& output_file);
