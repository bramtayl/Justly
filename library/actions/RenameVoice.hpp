#pragma once

#include <QtGui/QUndoCommand>

#include "actions/NoteLocation.hpp"
#include "rows/Voice.hpp"
#include "song/Song.hpp"

template <VoiceInterface SubVoice, NoteInterface SubNote>
struct VoicesModel;

// renames the voice from old_name to name, along with its notes
template <VoiceInterface SubVoice, NoteInterface SubNote>
void set_notes_voice_name(VoicesModel<SubVoice, SubNote>& voices_model,
                          const int row_number,
                          const QList<NoteLocation>& note_locations,
                          const QString& old_name, const QString& name) {
  emit voices_model.open_table_for_chord_number(-1);
  auto& song = voices_model.song;
  auto& full_timeline = get_full_timeline(song);
  for (const auto& note_location : note_locations) {
    set_voice_name<SubNote>(full_timeline, note_location, name);
  }
  // viewing the voice keeps viewing it under its new name
  auto& voice_filter = song.voice_filter;
  if (voice_filter.has_value() &&
      voice_filter->is_pitched == SubVoice::is_pitched() &&
      voice_filter->voice_name == old_name) {
    voice_filter->voice_name = name;
  }
  update_shown_timeline(song);
  voices_model.set_cell(row_number, SubVoice::get_name_column(), name);
}

template <VoiceInterface SubVoice, NoteInterface SubNote>
struct RenameVoice : public QUndoCommand {
  VoicesModel<SubVoice, SubNote>& voices_model;
  const int row_number;
  const QString old_name;
  const QString new_name;
  QList<NoteLocation> note_locations;

  RenameVoice(VoicesModel<SubVoice, SubNote>& voices_model_input,
              const int row_number_input, QString new_name_input)
      : voices_model(voices_model_input),
        row_number(row_number_input),
        old_name(voices_model.get_rows().at(row_number).name),
        new_name(std::move(new_name_input)) {
    for_each_note<SubNote>(
        get_full_timeline(voices_model.song),
        [&](const int chord_number, const int note_number,
            const QString& voice_name) -> void {
          if (voice_name == old_name) {
            note_locations.push_back(
                {.chord_number = chord_number, .note_number = note_number});
          }
        });
  }

  void undo() override {
    set_notes_voice_name(voices_model, row_number, note_locations, new_name,
                         old_name);
  }

  void redo() override {
    set_notes_voice_name(voices_model, row_number, note_locations, old_name,
                         new_name);
  }
};
