#pragma once

#include <QtWidgets/QMessageBox>

#include "song/NoteEvent.hpp"
#include "sound/Player.hpp"

void initialize_play(Player& player, const Song& song);

// silence an export adds before the first chord and after the last one
static const auto EXPORT_PADDING_MILLISECONDS = 500;

// the pitch wheel's center, for notes that play their key's own pitch
static const auto ZERO_PITCH_BEND = 8192;

struct MidiPitch {
  short midi_number;
  int pitch_bend = ZERO_PITCH_BEND;
};

// the channel a note got, and whether it was newly claimed, so still needs
// the note's program and pitch bend sent
struct ChannelClaim {
  int channel_number;
  bool is_new;
};

// gives a note of program at pitch from start_time until end_time a channel,
// and marks it busy in channel_states. Joins a channel already set to program
// and pitch.pitch_bend if one has pitch.midi_number free (see ChannelState),
// so octaves and repeated pitches can share. Otherwise claims the
// least-recently-busy channel; nullopt if every channel is still sounding
[[nodiscard]] auto claim_channel(QList<ChannelState>& channel_states,
                                 const Program& program, const MidiPitch& pitch,
                                 double start_time, double end_time)
    -> std::optional<ChannelClaim>;

// a note already checked for pitch and velocity, ready to send
struct PlannedNote {
  const Program* program_pointer = nullptr;
  MidiPitch pitch;
  short velocity = 0;
  double start_time = 0;
  double end_time = 0;
};

// sends every note to the sequencer, or (after warning) none of them if there
// aren't enough free channels for all of them; returns whether it sent them
[[nodiscard]] auto play_planned_notes(Player& player,
                                      const QList<PlannedNote>& notes) -> bool;

// a preview of voice at midi_number from the current time; nullopt (after
// warning) if its velocity is too high
[[nodiscard]] auto plan_voice(const Player& player, const Voice& voice,
                              short midi_number, bool is_pitched)
    -> std::optional<PlannedNote>;

// previews voices [first_voice_number, first_voice_number + number_of_voices)
// together; plays none of them (after warning) if any can't play
template <VoiceInterface SubVoice>
[[nodiscard]] auto play_voices(Player& player, const QList<SubVoice>& voices,
                               const int first_voice_number,
                               const int number_of_voices) -> bool {
  QList<PlannedNote> planned_notes;
  for (auto voice_number = first_voice_number;
       voice_number < first_voice_number + number_of_voices; ++voice_number) {
    const auto& voice = voices.at(voice_number);
    const auto maybe_planned_note =
        plan_voice(player, voice, voice.get_preview_midi_number(),
                   SubVoice::is_pitched());
    if (!maybe_planned_note.has_value()) {
      return false;
    }
    planned_notes.push_back(*maybe_planned_note);
  }
  return play_planned_notes(player, planned_notes);
}

// checks every event can play before playing any of them; plays none (after
// warning about the first problem) if a frequency is out of MIDI range, a
// velocity is too high, or there aren't enough free channels
[[nodiscard]] auto play_note_events(Player& player, const Song& song,
                                    const QList<NoteEvent>& events) -> bool;

void update_final_time(Player& player, double new_final_time);

// plays timeline rows [first_row_number, first_row_number + number_of_rows)
// from the play state, after wait_frames, moving it past them; plays none
// (see play_note_events) if any note can't play
[[nodiscard]] auto play_timeline_rows(Player& player, const Song& song,
                                      int first_row_number, int number_of_rows,
                                      int wait_frames = 0) -> bool;

void export_to_file(Player& player, const Song& song,
                    const QString& output_file);
