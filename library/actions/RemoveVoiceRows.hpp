#pragma once

#include <QtGui/QUndoStack>

#include "actions/NoteLocation.hpp"
#include "actions/OrphanedVoiceNameLocation.hpp"
#include "song/Song.hpp"

template <VoiceInterface SubVoice, NoteInterface SubNote>
struct VoicesModel;

template <VoiceInterface SubVoice, NoteInterface SubNote>
struct RemoveVoiceRows : public QUndoCommand {
  VoicesModel<SubVoice, SubNote>& voices_model;
  const int first_deleted_row_number;
  const QList<SubVoice> old_voice_rows;
  QList<OrphanedVoiceNameLocation> orphaned_locations;
  const QString first_remaining_voice_name;

  RemoveVoiceRows(VoicesModel<SubVoice, SubNote>& voices_model_input,
                  const int first_deleted_row_number_input,
                  const int number_of_deleted_rows)
      : voices_model(voices_model_input),
        first_deleted_row_number(first_deleted_row_number_input),
        old_voice_rows(copy_items(voices_model_input.get_rows(),
                                  first_deleted_row_number_input,
                                  number_of_deleted_rows)),
        first_remaining_voice_name(
            voices_model.get_rows()
                .at(first_deleted_row_number == 0
                        ? first_deleted_row_number + number_of_deleted_rows
                        : 0)
                .name) {
    for_each_note<SubNote>(get_full_timeline(voices_model.song),
                           [&](const int chord_number, const int note_number,
                               const QString& voice_name) -> void {
                             if (has_voice(old_voice_rows, voice_name)) {
                               orphaned_locations.push_back(
                                   {.location = {.chord_number = chord_number,
                                                 .note_number = note_number},
                                    .old_voice_name = voice_name});
                             }
                           });
  }

  void undo() override {
    emit voices_model.open_table_for_chord_number(-1);
    voices_model.insert_rows(first_deleted_row_number, old_voice_rows, 0,
                             SubVoice::get_number_of_columns() - 1);
    auto& song = voices_model.song;
    auto& full_timeline = get_full_timeline(song);
    for (const auto& orphaned_location : orphaned_locations) {
      set_voice_name<SubNote>(full_timeline, orphaned_location.location,
                              orphaned_location.old_voice_name);
    }
    update_shown_timeline(song);
  }

  void redo() override {
    emit voices_model.open_table_for_chord_number(-1);
    auto& song = voices_model.song;
    auto& full_timeline = get_full_timeline(song);

    for (const auto& orphaned_location : orphaned_locations) {
      set_voice_name<SubNote>(full_timeline, orphaned_location.location,
                              first_remaining_voice_name);
    }
    // stop viewing a removed voice
    const auto& voice_filter = song.voice_filter;
    if (voice_filter.has_value() &&
        voice_filter->is_pitched == SubVoice::is_pitched() &&
        has_voice(old_voice_rows, voice_filter->voice_name)) {
      set_full_timeline(song, full_timeline, std::nullopt);
    } else {
      update_shown_timeline(song);
    }
    voices_model.remove_rows(first_deleted_row_number,
                             static_cast<int>(old_voice_rows.size()));

    if (!orphaned_locations.empty()) {
      warn_reassigned_voices(voices_model.parent,
                             static_cast<int>(orphaned_locations.size()),
                             first_remaining_voice_name, SubNote::is_pitched());
    }
  }
};
