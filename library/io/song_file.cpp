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
#include "widgets/SwitchTable.hpp"
#include "widgets/TableWithHeading.hpp"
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

  auto& sections_node = get_new_child(song_node, "sections");
  for (const auto& section : get_full_sections(song)) {
    section.to_xml(sections_node);
  }
  if (!song.arrangement.empty()) {
    auto& arrangement_node = get_new_child(song_node, "arrangement");
    for (const auto& arrangement_row : song.arrangement) {
      arrangement_row.to_xml(arrangement_node);
    }
  }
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
  xmlSaveFormatFile(get_recovery_file_path().toStdString().c_str(),
                    document.get(), 1);
}

void save_as_file(WindowBody& window_body, const QString& filename) {
  Q_ASSERT(filename.isValidUtf16());

  XMLDocument document;
  populate_song_document(window_body, document);

  if (xmlSaveFormatFile(filename.toStdString().c_str(), document.get(), 1) <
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
  if (document.get() == nullptr) {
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

void replace_song(MainWindow& main_window, QList<Section> sections,
                  QList<ArrangementRow> arrangement,
                  QList<PitchedVoice> pitched_voices,
                  QList<UnpitchedVoice> unpitched_voices,
                  const std::optional<double> gain = {},
                  const std::optional<double> starting_key = {},
                  const std::optional<double> starting_velocity = {},
                  const std::optional<double> starting_tempo = {}) {
  auto& window_body = main_window.window_body;
  auto& switch_table = window_body.table_with_heading.switch_table;
  get_selection_model(switch_table).clear();
  switch_table.pitched_notes_model.set_rows_pointer();
  switch_table.unpitched_notes_model.set_rows_pointer();
  // a new song shows every voice
  set_sections(window_body.song, std::move(sections), std::move(arrangement));
  switch_table.timeline_model.replace_all_rows(window_body.song.timeline);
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
  // go back to timeline view if not already
  replace_table(main_window.song_menu_bar, window_body, RowType::timeline_type,
                -1, main_window.piano_roll_widget);
  rebuild_piano_roll_scene(main_window.piano_roll_widget);
}

auto xml_to_double(const xmlNode& element) -> double {
  // QString::toDouble is locale-independent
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

// section_name is empty if the song only has one section
template <NoteInterface SubNote, VoiceInterface SubVoice>
[[nodiscard]] auto check_note_voices(QWidget& parent,
                                     const QList<SubNote>& notes,
                                     const QList<SubVoice>& voices,
                                     const QString& section_name,
                                     const int chord_number) -> bool {
  for (auto note_number = 0; note_number < notes.size(); ++note_number) {
    if (!has_voice(voices, notes.at(note_number).voice_name)) {
      const auto is_pitched = SubNote::is_pitched();
      const auto message =
          section_name.isEmpty()
              ? (is_pitched
                     ? WindowBody::tr("Voice for chord %1, pitched note %2 "
                                      "has no corresponding voice")
                     : WindowBody::tr("Voice for chord %1, unpitched note "
                                      "%2 has no corresponding voice"))
                    .arg(chord_number + 1)
                    .arg(note_number + 1)
              : (is_pitched
                     ? WindowBody::tr("Voice for section \"%1\", chord %2, "
                                      "pitched note %3 has no corresponding "
                                      "voice")
                     : WindowBody::tr("Voice for section \"%1\", chord %2, "
                                      "unpitched note %3 has no "
                                      "corresponding voice"))
                    .arg(section_name)
                    .arg(chord_number + 1)
                    .arg(note_number + 1);
      warn_voice_name(parent, message);
      return false;
    }
  }
  return true;
}

void warn_section_name(QWidget& parent, const QString& message) {
  QMessageBox::warning(&parent, WindowBody::tr("Section name error"), message);
}

// every section is uniquely and non-emptily named, and every arrangement row
// plays one of them
[[nodiscard]] auto check_section_names(QWidget& parent,
                                       const QList<Section>& sections,
                                       const QList<ArrangementRow>& arrangement)
    -> bool {
  QSet<QString> seen_names;
  for (const auto& section : sections) {
    if (section.name.isEmpty()) {
      warn_section_name(parent, WindowBody::tr("Section name is empty!"));
      return false;
    }
    if (seen_names.contains(section.name)) {
      warn_section_name(
          parent,
          WindowBody::tr("Duplicate section name \"%1\"!").arg(section.name));
      return false;
    }
    seen_names.insert(section.name);
  }
  for (auto row_number = 0; row_number < arrangement.size(); ++row_number) {
    const auto& section_name = arrangement.at(row_number).section_name;
    if (!seen_names.contains(section_name)) {
      warn_section_name(parent,
                        WindowBody::tr("Arrangement row %1 plays section "
                                       "\"%2\", which doesn't exist")
                            .arg(row_number + 1)
                            .arg(section_name));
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

  // only in songs saved before sections
  std::optional<QList<Chord>> maybe_old_timeline;
  QList<Section> new_sections;
  QList<ArrangementRow> new_arrangement;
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
    } else if (name == "timeline") {
      QList<Chord> old_timeline;
      xml_to_rows(old_timeline, field_node);
      maybe_old_timeline = std::move(old_timeline);
    } else if (name == "sections") {
      for (auto& section_node : get_xml_children(field_node)) {
        Section section;
        section.from_xml(section_node);
        new_sections.push_back(std::move(section));
      }
    } else if (name == "arrangement") {
      for (auto& row_node : get_xml_children(field_node)) {
        ArrangementRow arrangement_row;
        arrangement_row.from_xml(row_node);
        new_arrangement.push_back(std::move(arrangement_row));
      }
    } else if (name == "pitched_voices") {
      xml_to_rows(new_pitched_voices, field_node);
    } else if (name == "unpitched_voices") {
      xml_to_rows(new_unpitched_voices, field_node);
    }
  }

  if (maybe_old_timeline.has_value()) {
    // a song saved before sections can't have them too
    if (!new_sections.empty() || !new_arrangement.empty()) {
      QMessageBox::warning(&window_body, WindowBody::tr("Validation Error"),
                           WindowBody::tr("Invalid song file"));
      return false;
    }
    new_sections = make_single_section(std::move(*maybe_old_timeline));
    new_arrangement = make_single_section_arrangement();
  } else if (new_sections.empty()) {
    new_sections = make_single_section({});
    new_arrangement = make_single_section_arrangement();
  }

  if (!check_duplicate_or_empty_voice_names(window_body, new_pitched_voices) ||
      !check_duplicate_or_empty_voice_names(window_body,
                                            new_unpitched_voices) ||
      !check_section_names(window_body, new_sections, new_arrangement)) {
    return false;
  }
  for (const auto& section : new_sections) {
    // only name the section when there's more than one
    const auto section_name =
        new_sections.size() > 1 ? section.name : QString();
    const auto& timeline = section.timeline;
    for (auto chord_number = 0; chord_number < timeline.size();
         ++chord_number) {
      const auto& chord = timeline.at(chord_number);
      if (!check_note_voices(window_body, chord.pitched_notes,
                             new_pitched_voices, section_name, chord_number) ||
          !check_note_voices(window_body, chord.unpitched_notes,
                             new_unpitched_voices, section_name,
                             chord_number)) {
        return false;
      }
    }
  }

  // before replace_song, which updates the save action
  window_body.current_file = filename;

  replace_song(main_window, std::move(new_sections), std::move(new_arrangement),
               std::move(new_pitched_voices), std::move(new_unpitched_voices),
               gain, starting_key, starting_velocity, starting_tempo);
  return true;
}

auto load_file(MainWindow& main_window, const QString& filename) -> bool {
  const QFileInfo file_info(filename);
  const auto absolute_path = file_info.absoluteFilePath();
  const auto suffix = file_info.suffix().toLower();
  if (suffix == "musicxml" || suffix == "mxl") {
    return import_musicxml(main_window, absolute_path);
  }
  Q_ASSERT(suffix == "justly");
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

  if (!open_file(main_window, recovery_file)) {
    // delete a broken recovery file
    remove_recovery_file();
    return false;
  }
  window_body.current_file.clear();
  window_body.undo_stack.resetClean();
  return true;
}

void connect_save_backup_timer(WindowBody& window_body) {
  static const auto RECOVERY_DEBOUNCE_MILLISECONDS = 5000;

  auto& save_backup_timer = window_body.save_backup_timer;
  auto& undo_stack = window_body.undo_stack;

  save_backup_timer.setSingleShot(true);

  QObject::connect(&undo_stack, &QUndoStack::indexChanged, &save_backup_timer,
                   [&save_backup_timer]() -> auto {
                     save_backup_timer.start(RECOVERY_DEBOUNCE_MILLISECONDS);
                   });
  QObject::connect(&save_backup_timer, &QTimer::timeout, &window_body,
                   [&window_body]() -> auto {
                     if (window_body.undo_stack.isClean()) {
                       remove_recovery_file();
                     } else {
                       write_recovery_file(window_body);
                     }
                   });
}

namespace {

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
      matching_program = find_midi_program(programs, is_pitched,
                                           imported_voice.midi_program.value());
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

  replace_song(main_window, make_single_section(std::move(score.timeline)),
               make_single_section_arrangement(),
               make_imported_voices<PitchedVoice>(score.voices.pitched),
               make_imported_voices<UnpitchedVoice>(score.voices.unpitched), {},
               midi_number_to_frequency(score.starting_midi_key), {},
               score.starting_tempo);
  return true;
}
