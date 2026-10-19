#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QList>
#include <QtCore/QString>
#include <optional>

#include "rows/Chord.hpp"

class QWidget;

struct MusicXMLVoice {
  QString name;
  // the instrument or part name alone, to match a program by name
  QString program_name;
  // a midi-instrument's general midi program, 0-based like a soundfont's
  // preset number
  std::optional<short> midi_program;
};

struct MusicXMLVoices {
  QList<MusicXMLVoice> pitched;
  QList<MusicXMLVoice> unpitched;
};

// a musicxml score converted to Justly's terms, ready to replace the song
struct ImportedScore {
  // uniquely and non-emptily named, with at least one of each kind
  MusicXMLVoices voices;
  int starting_midi_key = 0;
  int starting_tempo = 0;
  // notes name their voices from voices
  QList<Chord> chords;

  Q_DECLARE_TR_FUNCTIONS(ImportedScore)
};

// the python bundled with Justly, relative to the share folder, or nullptr
// if Justly uses the system's python instead
[[nodiscard]] auto get_bundled_python() -> const char*;

// reads a .musicxml file, or a compressed .mxl file, by running
// import_score.py, which reads it with music21, in the python bundled with
// Justly; warns and returns nullopt if the score can't be imported
[[nodiscard]] auto import_score(QWidget& parent, const QString& filename)
    -> std::optional<ImportedScore>;
