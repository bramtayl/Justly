#include "io/song_file.hpp"

#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtWidgets/QDoubleSpinBox>

#include "actions/replace_table.hpp"
#include "io/XMLChildren.hpp"
#include "io/XMLDocument.hpp"
#include "io/XMLValidator.hpp"
#include "io/musicxml_import.hpp"
#include "piano_roll/PianoRollWidget.hpp"
#include "widgets/ControlsColumn.hpp"
#include "widgets/MainWindow.hpp"
#include "widgets/SpinBoxes.hpp"
#include "widgets/SwitchColumn.hpp"
#include "widgets/SwitchTable.hpp"
#include "widgets/WindowBody.hpp"

auto can_discard_changes(WindowBody& window_body) -> bool {
  return window_body.undo_stack.isClean() ||
         QMessageBox::question(&window_body, WindowBody::tr("Unsaved changes"),
                               WindowBody::tr("Discard unsaved changes?")) ==
             QMessageBox::Yes;
}

namespace {

void set_xml_double(xmlNode& node, const char* const field_name, double value) {
  // use QString::number which is locale independent
  static const auto double_digits = std::numeric_limits<double>::max_digits10;
  set_xml_string(node, field_name,
                 QString::number(value, 'g', double_digits).toStdString());
}

void populate_song_document(WindowBody& window_body, XMLDocument& document) {
  const auto& song = window_body.song;

  auto& song_node = make_root(document, "song");

  set_xml_double(song_node, "gain", get_gain(window_body.player));
  set_xml_double(song_node, "starting_key", song.starting_key);
  set_xml_double(song_node, "starting_tempo", song.starting_tempo);
  set_xml_double(song_node, "starting_velocity", song.starting_velocity);

  maybe_set_xml_rows(song_node, "chords", song.chords);
  maybe_set_xml_rows(song_node, "pitched_voices", song.pitched_voices);
  maybe_set_xml_rows(song_node, "unpitched_voices", song.unpitched_voices);
}

}  // namespace

auto get_recovery_file_path() -> QString {
  const auto directory =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  QDir().mkpath(directory);
  return QDir(directory).filePath("recovery.justly");
}

void remove_recovery_file() { QFile::remove(get_recovery_file_path()); }

void write_recovery_file(WindowBody& window_body) {
  XMLDocument document;
  populate_song_document(window_body, document);
  xmlSaveFile(get_recovery_file_path().toStdString().c_str(),
              document.internal_pointer);
}

void save_as_file(WindowBody& window_body, const QString& filename) {
  Q_ASSERT(filename.isValidUtf16());

  XMLDocument document;
  populate_song_document(window_body, document);

  if (xmlSaveFile(filename.toStdString().c_str(), document.internal_pointer) <
      0) {
    QMessageBox::warning(&window_body, WindowBody::tr("Save error"),
                         WindowBody::tr("Failed to save file"));
    return;
  }

  window_body.current_file = filename;

  window_body.undo_stack.setClean();
  remove_recovery_file();
}

namespace {

auto check_document(QWidget& parent, XMLDocument& document,
                    XMLValidator& validator, const QString& invalid_message)
    -> bool {
  if (document.internal_pointer == nullptr) {
    QMessageBox::warning(&parent, WindowBody::tr("XML error"),
                         WindowBody::tr("Invalid XML file"));
    return false;
  }
  if (validate_against_schema(validator, document) != 0) {
    QMessageBox::warning(&parent, WindowBody::tr("Validation Error"),
                         invalid_message);
    return false;
  }
  return true;
}

void maybe_set_value(QDoubleSpinBox& spin_box,
                     const std::optional<double> maybe_value) {
  if (maybe_value.has_value()) {
    spin_box.setValue(maybe_value.value());
  }
}

void replace_song(MainWindow& main_window, QList<Chord> chords,
                  QList<PitchedVoice> pitched_voices,
                  QList<UnpitchedVoice> unpitched_voices,
                  const std::optional<double> gain = {},
                  const std::optional<double> starting_key = {},
                  const std::optional<double> starting_velocity = {},
                  const std::optional<double> starting_tempo = {}) {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.switch_column.switch_table;
  get_selection_model(switch_table).clear();
  switch_table.pitched_notes_model.set_rows_pointer();
  switch_table.unpitched_notes_model.set_rows_pointer();
  switch_table.chords_model.replace_all_rows(std::move(chords));
  switch_table.pitched_voices_model.replace_all_rows(std::move(pitched_voices));
  switch_table.unpitched_voices_model.replace_all_rows(
      std::move(unpitched_voices));

  auto& spin_boxes = window_body.controls_column.spin_boxes;
  maybe_set_value(spin_boxes.gain_editor, gain);
  maybe_set_value(spin_boxes.starting_key_editor, starting_key);
  maybe_set_value(spin_boxes.starting_velocity_editor, starting_velocity);
  maybe_set_value(spin_boxes.starting_tempo_editor, starting_tempo);

  clear_and_clean(window_body.undo_stack);
  remove_recovery_file();
  // go back to chords view if not already
  replace_table(main_window.song_menu_bar, window_body, RowType::chord_type, -1,
                main_window.piano_roll_widget);
  rebuild_piano_roll_scene(main_window.piano_roll_widget);
}

auto xml_to_double(const xmlNode& element) -> double {
  // std::stod uses the current C locale; QString::toDouble is always
  // locale-independent, so this matches set_xml_double above
  bool was_ok = false;
  const auto value =
      QString::fromStdString(get_content(element)).toDouble(&was_ok);
  Q_ASSERT(was_ok);
  return value;
}

template <VoiceInterface SubVoice>
[[nodiscard]] auto check_duplicate_or_empty_voice_names(
    QWidget& parent, const QList<SubVoice>& voices) -> bool {
  if (!std::ranges::all_of(voices, [&parent](const SubVoice& voice) -> bool {
        return check_voice_name_not_empty(parent, voice.name);
      })) {
    return false;
  }
  QSet<QString> seen_names;
  for (const auto& voice : voices) {
    if (seen_names.contains(voice.name)) {
      warn_voice_name(
          parent,
          WindowBody::tr("Duplicate voice name \"%1\"!").arg(voice.name));
      return false;
    }
    seen_names.insert(voice.name);
  }
  return true;
}

template <NoteInterface SubNote, VoiceInterface SubVoice>
[[nodiscard]] auto check_note_voices(QWidget& parent,
                                     const QList<SubNote>& notes,
                                     const QList<SubVoice>& voices,
                                     const int chord_number) -> bool {
  for (auto note_number = 0; note_number < notes.size(); ++note_number) {
    if (!has_voice(voices, notes.at(note_number).voice_name)) {
      warn_voice_name(
          parent, (SubNote::is_pitched()
                       ? WindowBody::tr("Voice for chord %1, pitched note %2 "
                                        "has no corresponding voice")
                       : WindowBody::tr("Voice for chord %1, unpitched note "
                                        "%2 has no corresponding voice"))
                      .arg(chord_number + 1)
                      .arg(note_number + 1));
      return false;
    }
  }
  return true;
}

}  // namespace

auto open_file(MainWindow& main_window, const QString& filename) -> bool {
  Q_ASSERT(filename.isValidUtf16());
  auto& window_body = main_window.window_body;

  auto document = read_xml_file(filename);
  static XMLValidator song_validator("song.xsd");
  if (!check_document(window_body, document, song_validator,
                      WindowBody::tr("Invalid song file"))) {
    return false;
  }

  auto& song_node = get_root(document);

  // parse into scratch lists and validate voice names/references before
  // touching the current song, so a file that fails validation leaves
  // whatever was already open intact (loading clears the undo stack, so
  // there'd be no way to get it back)
  QList<Chord> new_chords;
  QList<PitchedVoice> new_pitched_voices;
  QList<UnpitchedVoice> new_unpitched_voices;
  std::optional<double> gain;
  std::optional<double> starting_key;
  std::optional<double> starting_velocity;
  std::optional<double> starting_tempo;
  for (auto& field_node : get_xml_children(song_node)) {
    const auto name = get_xml_name(field_node);
    if (name == "gain") {
      gain = xml_to_double(field_node);
    } else if (name == "starting_key") {
      starting_key = xml_to_double(field_node);
    } else if (name == "starting_velocity") {
      starting_velocity = xml_to_double(field_node);
    } else if (name == "starting_tempo") {
      starting_tempo = xml_to_double(field_node);
    } else if (name == "chords") {
      xml_to_rows(new_chords, field_node);
    } else if (name == "pitched_voices") {
      xml_to_rows(new_pitched_voices, field_node);
    } else if (name == "unpitched_voices") {
      xml_to_rows(new_unpitched_voices, field_node);
    }
  }

  auto names_and_voices_ok =
      check_duplicate_or_empty_voice_names(window_body, new_pitched_voices) &&
      check_duplicate_or_empty_voice_names(window_body, new_unpitched_voices);
  if (names_and_voices_ok) {
    for (auto chord_number = 0; chord_number < new_chords.size();
         ++chord_number) {
      const auto& chord = new_chords.at(chord_number);
      if (!check_note_voices(window_body, chord.pitched_notes,
                             new_pitched_voices, chord_number) ||
          !check_note_voices(window_body, chord.unpitched_notes,
                             new_unpitched_voices, chord_number)) {
        names_and_voices_ok = false;
        break;
      }
    }
  }

  if (!names_and_voices_ok) {
    return false;
  }

  // before replace_song, which updates the save action from it
  window_body.current_file = filename;

  replace_song(main_window, std::move(new_chords),
               std::move(new_pitched_voices), std::move(new_unpitched_voices),
               gain, starting_key, starting_velocity, starting_tempo);
  return true;
}

auto load_file(MainWindow& main_window, const QString& filename) -> bool {
  // relative to the working directory now, which might change
  const QFileInfo file_info(filename);
  const auto absolute_path = file_info.absoluteFilePath();
  const auto suffix = file_info.suffix().toLower();
  if (suffix == "musicxml" || suffix == "mxl") {
    return import_musicxml(main_window, absolute_path);
  }
  return open_file(main_window, absolute_path);
}

auto open_or_import(MainWindow& main_window, const QString& filename) -> bool {
  return can_discard_changes(main_window.window_body) &&
         load_file(main_window, filename);
}

auto maybe_restore_recovery(MainWindow& main_window) -> bool {
  auto& window_body = main_window.window_body;
  const auto recovery_file = get_recovery_file_path();
  if (!QFile::exists(recovery_file)) {
    return false;
  }

  if (QMessageBox::question(
          &window_body, WindowBody::tr("Recover unsaved work"),
          WindowBody::tr("Justly didn't close properly last time. Restore "
                         "the unsaved work from your last session?")) !=
      QMessageBox::Yes) {
    remove_recovery_file();
    return false;
  }

  // open_file removes recovery.justly as a side effect once loaded
  if (!open_file(main_window, recovery_file)) {
    // e.g. written by an older version of Justly. open_file has already
    // warned; delete it so the prompt doesn't come back every launch
    remove_recovery_file();
    return false;
  }
  // open_file points current_file at recovery.justly, which is gone now, so
  // the recovered work is untitled until the user saves it somewhere
  window_body.current_file.clear();

  // the recovered content was never saved, so mark it dirty even though
  // open_file's normal load path leaves the undo stack clean
  window_body.undo_stack.resetClean();
  return true;
}

void connect_recovery_timer(WindowBody& window_body) {
  static const auto RECOVERY_DEBOUNCE_MILLISECONDS = 5000;

  auto& recovery_timer = window_body.recovery_timer;
  auto& undo_stack = window_body.undo_stack;

  recovery_timer.setSingleShot(true);

  QObject::connect(&undo_stack, &QUndoStack::indexChanged, &recovery_timer,
                   [&recovery_timer]() -> auto {
                     recovery_timer.start(RECOVERY_DEBOUNCE_MILLISECONDS);
                   });
  QObject::connect(&recovery_timer, &QTimer::timeout, &window_body,
                   [&window_body]() -> auto {
                     if (window_body.undo_stack.isClean()) {
                       remove_recovery_file();
                     } else {
                       write_recovery_file(window_body);
                     }
                   });
}

namespace {

// the program with this preset number in general midi's melodic or
// percussion bank
auto find_midi_program(const QList<Program>& programs, const bool is_pitched,
                       const short preset_number) {
  static const short PITCHED_BANK_NUMBER = 0;
  static const short UNPITCHED_BANK_NUMBER = 128;

  const auto bank_number =
      is_pitched ? PITCHED_BANK_NUMBER : UNPITCHED_BANK_NUMBER;
  return std::ranges::find_if(
      programs, [bank_number, preset_number](const Program& program) -> auto {
        return program.bank_number == bank_number &&
               program.preset_number == preset_number;
      });
}

// a voice per imported voice, playing the general midi program its
// midi-program points to, or failing that, the one with its name, or failing
// that, general midi's first program
template <VoiceInterface SubVoice>
auto make_imported_voices(const QList<MusicXMLVoice>& imported_voices)
    -> QList<SubVoice> {
  const auto is_pitched = SubVoice::is_pitched();
  const auto& programs = get_some_programs(is_pitched);
  QList<SubVoice> voices;
  for (const auto& imported_voice : imported_voices) {
    auto matching_program = programs.cend();
    if (imported_voice.midi_program.has_value()) {
      matching_program = find_midi_program(
          programs, is_pitched, imported_voice.midi_program.value());
    }
    if (matching_program == programs.cend()) {
      matching_program = get_named_index(programs, imported_voice.program_name);
    }
    if (matching_program == programs.cend()) {
      matching_program = find_midi_program(programs, is_pitched, 0);
    }
    Q_ASSERT(matching_program != programs.cend());

    SubVoice new_voice;
    new_voice.name = imported_voice.name;
    new_voice.program = matching_program->name;
    voices.push_back(std::move(new_voice));
  }
  return voices;
}

}  // namespace

auto import_musicxml(MainWindow& main_window, const QString& filename) -> bool {
  auto& window_body = main_window.window_body;
  auto maybe_score = import_score(window_body, filename);
  if (!maybe_score.has_value()) {
    return false;
  }
  auto& score = maybe_score.value();

  replace_song(main_window, std::move(score.chords),
               make_imported_voices<PitchedVoice>(score.voices.pitched),
               make_imported_voices<UnpitchedVoice>(score.voices.unpitched),
               {}, midi_number_to_frequency(score.starting_midi_key), {},
               score.starting_tempo);
  return true;
}
