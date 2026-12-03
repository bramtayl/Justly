#pragma once

#include <QtCore/QCoreApplication>
#include <optional>

#include "rows/Chord.hpp"

struct VoiceFilter;

// The timeline as the filter's voices see it. Modulations stay as they are.
// Between modulations, the first chord stays, as does every chord with notes
// from the voices; any other chord merges into the one before it. Chords only
// keep the voices' notes
[[nodiscard]] auto make_voice_timeline(const QList<Chord>& full_timeline,
                                       const VoiceFilter& voice_filter)
    -> QList<Chord>;

// Puts an edited voice timeline (see make_voice_timeline) back into the full
// timeline. The filter's voices' notes start where the edited timeline says,
// and other voices' notes stay where they were. A chord where they start a
// note, and no chord did, splits the chord it starts in, and a chord left with
// no notes merges into the chord before it, unless it was already empty, or
// starts after a modulation.
//
// Between modulations, the time stays the same, so the voices' last chord
// lasts until the next modulation. After the last modulation, the song ends
// when the voices' last chord ends, or when other voices' last chord does, if
// that's later.
//
// Returns nullopt, and sets error_message, if the modulations changed, the
// voices would start a note at or past the next modulation, or a chord's beats
// can't be written as a ratio
[[nodiscard]] auto merge_voice_timeline(const QList<Chord>& full_timeline,
                                        const QList<Chord>& voice_timeline,
                                        const VoiceFilter& voice_filter,
                                        QString& error_message)
    -> std::optional<QList<Chord>>;

struct VoiceTimeline {
  Q_DECLARE_TR_FUNCTIONS(VoiceTimeline)
};
