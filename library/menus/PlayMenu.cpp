#include "menus/PlayMenu.hpp"

#include "common/helpers.hpp"
#include "rows/Chord.hpp"
#include "sound/playback.hpp"
#include "widgets/SwitchColumn.hpp"
#include "widgets/WindowBody.hpp"

namespace {

void skip_to_chord(const Song& song, PlayState& play_state,
                   const int chord_number) {
  const auto current_time = play_state.current_time;
  play_state = get_play_state_before_chord(song, chord_number);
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

void play_selection(WindowBody& window_body, const bool to_end) {
  const auto& song = window_body.song;
  auto& player = window_body.player;
  auto& play_state = player.play_state;
  const auto number_of_chords = static_cast<int>(song.chords.size());

  const auto selection = get_play_selection(window_body);
  const auto row_type = selection.row_type;
  const auto first_row_number = selection.first_row_number;
  const auto number_of_rows = selection.number_of_rows;

  stop_playing(player);
  initialize_play(player, song);

  switch (row_type) {
    case RowType::chord_type:
      skip_to_chord(song, play_state, first_row_number);
      static_cast<void>(play_chords(
          player, song, first_row_number,
          to_end ? number_of_chords - first_row_number : number_of_rows));
      break;
    case RowType::pitched_note_type:
    case RowType::unpitched_note_type: {
      const auto chord_number = selection.chord_number;
      skip_to_chord(song, play_state, chord_number);
      const auto& chord = song.chords.at(chord_number);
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
        append_chord_events(events, song, play_state, chord_number + 1,
                            number_of_chords);
      }
      if (play_note_events(player, song, events) && to_end) {
        update_final_time(player, play_state.current_time);
      }
      break;
    }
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

}  // namespace

auto get_play_selection(const WindowBody& window_body) -> TableSelection {
  auto selection = get_table_selection(window_body.switch_column.switch_table);
  Q_ASSERT(selection.number_of_rows > 0);
  return selection;
}

PlayMenu::PlayMenu(WindowBody& window_body)
    : QMenu(PlayMenu::tr("&Play")),
      play_action(PlayMenu::tr("&Play selection")),
      play_to_end_action(PlayMenu::tr("Play to &end")),
      stop_playing_action(PlayMenu::tr("&Stop playing")) {
  add_menu_action(*this, play_action, QKeySequence::UnknownKey, false);
  play_action.setShortcut(Qt::Key_Space);
  add_menu_action(*this, play_to_end_action, QKeySequence::UnknownKey, false);
  play_to_end_action.setShortcut(Qt::ShiftModifier | Qt::Key_Space);
  add_menu_action(*this, stop_playing_action, QKeySequence::Cancel);

  const auto& player = window_body.player;
  QObject::connect(
      &play_action, &QAction::triggered, this,
      [&window_body]() -> auto { play_selection(window_body, false); });

  QObject::connect(
      &play_to_end_action, &QAction::triggered, this,
      [&window_body]() -> auto { play_selection(window_body, true); });

  QObject::connect(&stop_playing_action, &QAction::triggered, this,
                   [&player]() -> auto { stop_playing(player); });
}
