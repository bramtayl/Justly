#pragma once

#include <QtCore/QCoreApplication>

#include "actions/NoteLocation.hpp"
#include "rows/Voice.hpp"

struct OrphanedVoiceNameLocation {
  NoteLocation location;
  QString old_voice_name;

  Q_DECLARE_TR_FUNCTIONS(OrphanedVoiceNameLocation)
};

void warn_reassigned_voices(QWidget& parent, int reassigned_count,
                            const QString& first_remaining_voice_name,
                            bool is_pitched, bool is_clipboard = false);
