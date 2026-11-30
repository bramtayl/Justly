#include "song/VoiceTimeline.hpp"

#include <numeric>

#include "song/Fraction.hpp"
#include "song/Song.hpp"

namespace {

// the chords from each modulation to the next, and before the first; only a
// region's first chord can modulate
[[nodiscard]] auto get_regions(const QList<Chord>& timeline)
    -> QList<QList<const Chord*>> {
  QList<QList<const Chord*>> regions = {{}};
  for (const auto& chord : timeline) {
    if (chord.modulation.has_value() && !regions.last().empty()) {
      regions.push_back({});
    }
    regions.last().push_back(&chord);
  }
  return regions;
}

template <NoteInterface SubNote>
[[nodiscard]] auto is_voice_note(const SubNote& note,
                                 const VoiceFilter& voice_filter) -> bool {
  return voice_filter.is_pitched == SubNote::is_pitched() &&
         note.voice_name == voice_filter.voice_name;
}

template <NoteInterface SubNote>
[[nodiscard]] auto get_voice_notes(const QList<SubNote>& notes,
                                   const VoiceFilter& voice_filter)
    -> QList<SubNote> {
  QList<SubNote> voice_notes;
  for (const auto& note : notes) {
    if (is_voice_note(note, voice_filter)) {
      voice_notes.push_back(note);
    }
  }
  return voice_notes;
}

template <NoteInterface SubNote>
[[nodiscard]] auto count_voice_notes(const QList<SubNote>& notes,
                                     const VoiceFilter& voice_filter) -> int {
  return static_cast<int>(
      std::ranges::count_if(notes, [&voice_filter](const SubNote& note) {
        return is_voice_note(note, voice_filter);
      }));
}

[[nodiscard]] auto count_notes(const Chord& chord) -> int {
  return static_cast<int>(chord.pitched_notes.size() +
                          chord.unpitched_notes.size());
}

[[nodiscard]] auto count_voice_notes(const Chord& chord,
                                     const VoiceFilter& voice_filter) -> int {
  return count_voice_notes(chord.pitched_notes, voice_filter) +
         count_voice_notes(chord.unpitched_notes, voice_filter);
}

// whether merging an edited voice timeline back in keeps the chord, even if
// the voice no longer starts notes there
[[nodiscard]] auto keeps_chord(const Chord& chord,
                               const VoiceFilter& voice_filter) -> bool {
  const auto number_of_notes = count_notes(chord);
  // a chord that was already empty, e.g. for a rest, stays
  return number_of_notes == 0 ||
         number_of_notes > count_voice_notes(chord, voice_filter);
}

// the full chord's notes, with the voice's replaced by voice_notes, in the
// same places where possible
template <NoteInterface SubNote>
[[nodiscard]] auto merge_notes(const QList<SubNote>& full_notes,
                               const QList<SubNote>& voice_notes,
                               const VoiceFilter& voice_filter)
    -> QList<SubNote> {
  QList<SubNote> notes;
  auto next_voice_note_number = 0;
  const auto number_of_voice_notes = static_cast<int>(voice_notes.size());
  for (const auto& note : full_notes) {
    if (!is_voice_note(note, voice_filter)) {
      notes.push_back(note);
    } else if (next_voice_note_number < number_of_voice_notes) {
      notes.push_back(voice_notes.at(next_voice_note_number));
      next_voice_note_number++;
    }
  }
  for (; next_voice_note_number < number_of_voice_notes;
       next_voice_note_number++) {
    notes.push_back(voice_notes.at(next_voice_note_number));
  }
  return notes;
}

// where a merged chord starts, and what it's made from
struct MergedChord {
  Fraction onset;
  const Chord* full_chord_pointer = nullptr;
  const Chord* voice_chord_pointer = nullptr;
};

// adds the chords from merging one region, or returns false after setting
// error_message
[[nodiscard]] auto merge_region(QList<Chord>& timeline,
                                const QList<const Chord*>& full_chords,
                                const QList<const Chord*>& voice_chords,
                                const bool is_last_region,
                                const VoiceFilter& voice_filter,
                                QString& error_message) -> bool {
  QList<MergedChord> merged_chords;
  Fraction full_onset;
  // when other voices' notes stop starting, after the last modulation
  Fraction other_voices_end;
  for (const auto* const full_chord_pointer : full_chords) {
    const auto& full_chord = get_reference(full_chord_pointer);
    const auto full_end = full_onset + to_fraction(full_chord.beats);
    if (keeps_chord(full_chord, voice_filter)) {
      merged_chords.push_back(
          {.onset = full_onset, .full_chord_pointer = full_chord_pointer});
      other_voices_end = full_end;
    } else if (merged_chords.empty()) {
      // the first chord, which may modulate, stays
      merged_chords.push_back(
          {.onset = full_onset, .full_chord_pointer = full_chord_pointer});
    }
    full_onset = full_end;
  }
  const auto full_end = full_onset;

  Fraction voice_onset;
  for (const auto* const voice_chord_pointer : voice_chords) {
    const auto& voice_chord = get_reference(voice_chord_pointer);
    if (count_notes(voice_chord) > 0) {
      if (!is_last_region && !(voice_onset < full_end)) {
        error_message = VoiceTimeline::tr(
            "Chords can't start at or after the next modulation while "
            "viewing one voice");
        return false;
      }
      merged_chords.push_back(
          {.onset = voice_onset, .voice_chord_pointer = voice_chord_pointer});
    }
    voice_onset = voice_onset + to_fraction(voice_chord.beats);
  }
  const auto voice_end = voice_onset;

  // combines chords that start at the same time, in order
  std::ranges::stable_sort(
      merged_chords,
      [](const MergedChord& first, const MergedChord& second) -> bool {
        return first.onset < second.onset;
      });
  QList<MergedChord> combined_chords;
  for (const auto& merged_chord : merged_chords) {
    if (!combined_chords.empty() &&
        combined_chords.last().onset == merged_chord.onset) {
      auto& combined_chord = combined_chords.last();
      if (merged_chord.voice_chord_pointer != nullptr) {
        combined_chord.voice_chord_pointer = merged_chord.voice_chord_pointer;
      }
      if (merged_chord.full_chord_pointer != nullptr) {
        combined_chord.full_chord_pointer = merged_chord.full_chord_pointer;
      }
    } else {
      combined_chords.push_back(merged_chord);
    }
  }
  // the voice's notes keep their places in full chords that start at the same
  // time, even if the full chord would otherwise have merged
  for (auto& combined_chord : combined_chords) {
    if (combined_chord.full_chord_pointer == nullptr) {
      Fraction onset;
      for (const auto* const full_chord_pointer : full_chords) {
        if (onset == combined_chord.onset) {
          combined_chord.full_chord_pointer = full_chord_pointer;
          break;
        }
        onset = onset + to_fraction(get_reference(full_chord_pointer).beats);
      }
    }
  }

  if (combined_chords.empty()) {
    return true;
  }
  auto end = full_end;
  if (is_last_region) {
    end = other_voices_end < voice_end ? voice_end : other_voices_end;
    // e.g. if the voice's chords were all removed
    if (!(combined_chords.last().onset < end)) {
      end = full_end;
    }
  }

  const auto number_of_chords = static_cast<int>(combined_chords.size());
  for (auto chord_number = 0; chord_number < number_of_chords; chord_number++) {
    const auto& combined_chord = combined_chords.at(chord_number);
    const auto next_onset = chord_number + 1 < number_of_chords
                                ? combined_chords.at(chord_number + 1).onset
                                : end;
    const auto maybe_beats =
        to_writable_rational(next_onset - combined_chord.onset);
    if (!maybe_beats.has_value()) {
      error_message = VoiceTimeline::tr(
          "A chord's beats would be too long or too fine to write as a "
          "ratio");
      return false;
    }
    static const Chord empty_chord;
    const auto& full_chord = combined_chord.full_chord_pointer == nullptr
                                 ? empty_chord
                                 : *combined_chord.full_chord_pointer;
    const auto& voice_chord = combined_chord.voice_chord_pointer == nullptr
                                  ? empty_chord
                                  : *combined_chord.voice_chord_pointer;
    Chord chord;
    // only the first full chord can modulate
    chord.modulation = full_chord.modulation;
    chord.beats = *maybe_beats;
    chord.pitched_notes = merge_notes(full_chord.pitched_notes,
                                      voice_chord.pitched_notes, voice_filter);
    chord.unpitched_notes = merge_notes(
        full_chord.unpitched_notes, voice_chord.unpitched_notes, voice_filter);
    timeline.push_back(std::move(chord));
  }
  return true;
}

}  // namespace

auto make_voice_timeline(const QList<Chord>& full_timeline,
                         const VoiceFilter& voice_filter) -> QList<Chord> {
  QList<Chord> voice_timeline;
  for (const auto& chord_pointers : get_regions(full_timeline)) {
    const auto number_of_chords = static_cast<int>(chord_pointers.size());
    auto chord_number = 0;
    while (chord_number < number_of_chords) {
      const auto& first_chord = get_reference(chord_pointers.at(chord_number));
      auto beats = to_fraction(first_chord.beats);
      auto next_chord_number = chord_number + 1;
      // merge chords without the voice's notes into the one before
      while (
          next_chord_number < number_of_chords &&
          count_voice_notes(get_reference(chord_pointers.at(next_chord_number)),
                            voice_filter) == 0) {
        beats = beats +
                to_fraction(
                    get_reference(chord_pointers.at(next_chord_number)).beats);
        next_chord_number++;
      }
      Chord voice_chord;
      voice_chord.modulation = first_chord.modulation;
      voice_chord.beats = to_shown_rational(beats);
      voice_chord.pitched_notes =
          get_voice_notes(first_chord.pitched_notes, voice_filter);
      voice_chord.unpitched_notes =
          get_voice_notes(first_chord.unpitched_notes, voice_filter);
      voice_timeline.push_back(std::move(voice_chord));
      chord_number = next_chord_number;
    }
  }
  return voice_timeline;
}

auto merge_voice_timeline(const QList<Chord>& full_timeline,
                          const QList<Chord>& voice_timeline,
                          const VoiceFilter& voice_filter,
                          QString& error_message)
    -> std::optional<QList<Chord>> {
  const auto full_regions = get_regions(full_timeline);
  const auto voice_regions = get_regions(voice_timeline);
  const auto number_of_regions = static_cast<int>(full_regions.size());
  if (voice_regions.size() != number_of_regions) {
    error_message = VoiceTimeline::tr(
        "Modulations can't be added or removed while viewing one voice");
    return std::nullopt;
  }
  for (auto region_number = 0; region_number < number_of_regions;
       region_number++) {
    const auto& full_chords = full_regions.at(region_number);
    const auto& voice_chords = voice_regions.at(region_number);
    // e.g. after removing a chord that doesn't modulate, at the start
    const auto& full_modulation =
        full_chords.empty() ? std::nullopt
                            : get_reference(full_chords.first()).modulation;
    const auto& voice_modulation =
        voice_chords.empty() ? std::nullopt
                             : get_reference(voice_chords.first()).modulation;
    if (full_modulation != voice_modulation) {
      error_message = VoiceTimeline::tr(
          "Modulations can't be changed while viewing one voice");
      return std::nullopt;
    }
  }

  QList<Chord> merged_timeline;
  for (auto region_number = 0; region_number < number_of_regions;
       region_number++) {
    if (!merge_region(merged_timeline, full_regions.at(region_number),
                      voice_regions.at(region_number),
                      region_number == number_of_regions - 1, voice_filter,
                      error_message)) {
      return std::nullopt;
    }
  }
  return merged_timeline;
}
