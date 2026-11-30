#include "menus/PlayMenu.hpp"

#include "common/helpers.hpp"
#include "rows/Chord.hpp"
#include "sound/playback.hpp"
#include "widgets/TableWithHeading.hpp"
#include "widgets/WindowBody.hpp"

namespace {

void skip_to_row(const Song& song, PlayState& play_state,
                 const int row_number) {
  const auto current_time = play_state.current_time;
  play_state = get_play_state_before_row(song, row_number);
  play_state.current_time = current_time;
}

template <NoteInterface SubNote>
void append_selected_note_events(QList<NoteEvent>& events, const Song& song,
                                 const PlayState& play_state,
                                 const TableSelection& selection,
                                 const QList<SubNote>& notes,
                                 const bool to_end) {
  const auto first_row_number = selection.first_row_number;
  append_note_events(events, song, play_state, selection.chord_number, notes,
                     first_row_number,
                     to_end ? static_cast<int>(notes.size()) - first_row_number
                            : selection.number_of_rows);
}

}  // namespace

void play_selection(WindowBody& window_body, const bool to_end) {
  const auto& song = window_body.song;
  auto& player = window_body.player;
  auto& play_state = player.play_state;
  const auto number_of_timeline_rows = static_cast<int>(song.timeline.size());

  const auto selection = get_body_table_selection(window_body);
  const auto row_type = selection.row_type;
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;

  stop_playing(player);
  initialize_play(player, song);

  switch (row_type) {
    case RowType::timeline_type:
      skip_to_row(song, play_state, first_row_number);
      static_cast<void>(
          play_timeline_rows(player, song, first_row_number,
                             to_end ? number_of_timeline_rows - first_row_number
                                    : number_of_rows));
      break;
    case RowType::pitched_note_type:
    case RowType::unpitched_note_type: {
      const auto chord_number = selection.chord_number;
      skip_to_row(song, play_state, chord_number);
      const auto& chord = song.timeline.at(chord_number);
      modulate(play_state, chord);
      QList<NoteEvent> events;
      if (row_type == RowType::pitched_note_type) {
        append_selected_note_events(events, song, play_state, selection,
                                    chord.pitched_notes, to_end);
      } else {
        append_selected_note_events(events, song, play_state, selection,
                                    chord.unpitched_notes, to_end);
      }
      if (to_end) {
        move_time(play_state, chord);
        append_timeline_events(events, song, play_state, chord_number + 1,
                               number_of_timeline_rows);
      }
      if (play_note_events(player, song, events) && to_end) {
        update_final_time(player, play_state.current_time);
      }
      break;
    }
    case RowType::arrangement_type: {
      // plays the song itself, from the selected rows' first chord
      const auto arranged_song = get_arranged_song(song);
      initialize_play(player, arranged_song);
      const auto first_chord_number =
          get_arranged_chord_number(song, first_row_number);
      const auto end_chord_number =
          to_end ? static_cast<int>(arranged_song.timeline.size())
                 : get_arranged_chord_number(song,
                                             first_row_number + number_of_rows);
      skip_to_row(arranged_song, play_state, first_chord_number);
      static_cast<void>(
          play_timeline_rows(player, arranged_song, first_chord_number,
                             end_chord_number - first_chord_number));
      break;
    }
    case RowType::section_type:
      // play is disabled for sections
      Q_UNREACHABLE();
    case RowType::pitched_voice_type:
    case RowType::unpitched_voice_type:
      Q_ASSERT(!to_end);
      static_cast<void>(row_type == RowType::pitched_voice_type
                            ? play_voices(player, song.pitched_voices,
                                          first_row_number, number_of_rows)
                            : play_voices(player, song.unpitched_voices,
                                          first_row_number, number_of_rows));
      break;
  }
}

auto get_body_table_selection(const WindowBody& window_body) -> TableSelection {
  auto selection =
      get_table_selection(window_body.table_with_heading.switch_table);
  Q_ASSERT(selection.number_of_rows > 0);
  return selection;
}

PlayMenu::PlayMenu()
    : QMenu(PlayMenu::tr("&Play")),
      play_action(PlayMenu::tr("&Play selection")),
      play_to_end_action(PlayMenu::tr("Play to &end")),
      stop_playing_action(PlayMenu::tr("&Stop playing")) {
  add_menu_action(*this, play_action, QKeySequence::UnknownKey, false);
  play_action.setShortcut(Qt::Key_Space);
  add_menu_action(*this, play_to_end_action, QKeySequence::UnknownKey, false);
  play_to_end_action.setShortcut(Qt::ShiftModifier | Qt::Key_Space);
  add_menu_action(*this, stop_playing_action, QKeySequence::Cancel);
}
