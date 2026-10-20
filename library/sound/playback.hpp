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

// previews voice at midi_number; returns false (after warning) if its velocity
// is too high or no channel is free
[[nodiscard]] auto play_voice(Player& player, const Voice& voice,
                              short midi_number, bool is_pitched) -> bool;

template <VoiceInterface SubVoice>
[[nodiscard]] auto play_voices(Player& player, const QList<SubVoice>& voices,
                               const int first_voice_number,
                               const int number_of_voices) -> bool {
  for (auto voice_number = first_voice_number;
       voice_number < first_voice_number + number_of_voices; ++voice_number) {
    const auto& voice = voices.at(voice_number);
    if (!play_voice(player, voice, voice.get_preview_midi_number(),
                    SubVoice::is_pitched())) {
      return false;
    }
  }
  return true;
}

// plays a note of program at pitch for beats from the current time; returns
// false (after warning) if velocity is too high or no channel is free
[[nodiscard]] auto play_one_note(Player& player, const Program& program,
                                 const MidiPitch& pitch, double velocity,
                                 double beats, int chord_number,
                                 int note_number, bool is_pitched) -> bool;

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

    if (!play_one_note(
            player, get_note_program(song, sub_note), *maybe_pitch,
            get_note_velocity(song, sub_note, play_state.current_velocity),
            rational_to_double(sub_note.beats), chord_number, note_number,
            SubNote::is_pitched())) {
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
