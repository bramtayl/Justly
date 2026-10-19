"""Reads a score with music21 for Justly to import.

usage: python import_score.py SCORE_FILE

Prints a json object to stdout. On success, it has every staff's notes at
sounding pitch, with repeats unrolled and ties combined, all timed in quarter
notes, as [numerator, denominator] fractions:

    staves: [{"part_number": int, "part_name": str}], where staves of the
        same part share a part number
    notes: [{"time": time, "duration": time, "staff": int, "is_pitched": bool,
             "instrument_name": str, "midi_program": int | null,
             "midi_number": int, "septimal_quartertones": int}], in staff
        order, where staff indexes staves, and midi_number and
        septimal_quartertones are only for pitched notes
    key_signatures, measure_numbers, tempos: [[time, value]], each value
        starting at its time. Key signatures are in sharps, which every
        pitched staff shares, and tempos are in quarter notes per minute

On failure, it has a single "error" with a message to show. Justly checks
the rest.
"""

import contextlib
import copy
import io
import json
import sys
from fractions import Fraction

# keeps any warnings music21 prints at import out of the json
with contextlib.redirect_stdout(io.StringIO()):
    from music21 import bar, converter, note, percussion, repeat, stream, tempo
    from music21 import chord as music21_chord
    from music21 import key as music21_key
    from music21 import pitch as music21_pitch

MAX_TIME = 2**31 - 1
# unrolling a repeat copies its measures this many times
MAX_REPEAT_TIMES = 100


class ImportError_(Exception):
    pass


def is_unpitched(element):
    return isinstance(element, (note.Unpitched, percussion.PercussionChord))


def get_sub_notes(element):
    if isinstance(element, music21_chord.ChordBase):
        return element.notes
    return [element]


# the chromatic alteration of each accidental an arrow can be added to
ARROW_ALTERS = {
    "flat-flat": -2,
    "flat": -1,
    "natural": 0,
    "sharp": 1,
    "sharp-sharp": 2,
    "double-sharp": 2,
}


def get_arrow_spelling(accidental_name):
    """The chromatic alteration and the septimal quartertones that an arrow
    accidental marks, or None if it isn't an arrow. Arrows mark Johnston's 7
    (down) and el (up)"""
    for suffix, septimal_quartertones in (("-down", -1), ("-up", 1)):
        if accidental_name.endswith(suffix):
            base = accidental_name.removesuffix(suffix)
            if base in ARROW_ALTERS:
                return ARROW_ALTERS[base], septimal_quartertones
    return None


def spell_arrows(score):
    """Spells each pitched note with an arrow from its accidental, and stores
    its 7 or el in its editorial, while the score is still written, not
    sounding, so they survive transposition. music21 takes pitches from the
    file's alters, which can't hold a 7 or el, so files leave them out or get
    them wrong. An accidental lasts until the end of its measure, for notes on
    the same staff, step, and octave, and a tied note keeps the spelling it's
    tied from. music21 reads a staff as its own part"""
    for part in score.parts:
        # the arrow spelling of each tie in progress
        tied_spellings = {}
        for measure in part.getElementsByClass(stream.Measure):
            in_effect = {}
            for element in measure.recurse().notes:
                if is_unpitched(element):
                    continue
                for sub_note in get_sub_notes(element):
                    pitch = sub_note.pitch
                    written = (pitch.step, pitch.octave)
                    accidental = pitch.accidental
                    tie_type = None if sub_note.tie is None else sub_note.tie.type
                    # only an accidental written in the file, not one music21
                    # infers from the note's alter
                    if accidental is not None and accidental.displayStatus is True:
                        spelling = get_arrow_spelling(accidental.name)
                        in_effect[written] = spelling
                        # only an arrow can make the pitch microtonal
                        if spelling is None and pitch.ps != round(pitch.ps):
                            raise ImportError_(
                                f"Accidental {accidental.name} in measure "
                                f"{measure.number} is not supported"
                            )
                    elif tie_type in ("stop", "continue") and written in tied_spellings:
                        in_effect[written] = tied_spellings[written]
                    spelling = in_effect.get(written)
                    if spelling is None:
                        sub_note.editorial.septimal_quartertones = 0
                    else:
                        alter, septimal_quartertones = spelling
                        pitch.accidental = music21_pitch.Accidental(alter)
                        pitch.accidental.displayStatus = False
                        sub_note.editorial.septimal_quartertones = (
                            septimal_quartertones
                        )
                    if tie_type in ("start", "continue"):
                        tied_spellings[written] = spelling
                    else:
                        tied_spellings.pop(written, None)


def get_part_numbers(score):
    """Numbers the parts in order. music21 splits a part's staves into
    PartStaffs, with ids like P1-Staff2, which belong to the part before"""
    part_numbers = []
    for part in score.parts:
        is_later_staff = isinstance(part, stream.PartStaff) and not str(
            part.id
        ).endswith("-Staff1")
        if is_later_staff and part_numbers:
            part_numbers.append(part_numbers[-1])
        else:
            part_numbers.append(len(set(part_numbers)))
    return part_numbers


def share_jumps(score):
    """Jumps, and the segnos, codas, and fines they go to, are often only
    written in one part, but every part follows them"""
    measure_lists = [
        list(part.getElementsByClass(stream.Measure)) for part in score.parts
    ]
    for measures in measure_lists:
        for index, measure in enumerate(measures):
            for mark in list(measure.getElementsByClass(repeat.RepeatExpression)):
                for other_measures in measure_lists:
                    if other_measures is measures or index >= len(other_measures):
                        continue
                    other_measure = other_measures[index]
                    if not any(
                        type(other_mark) is type(mark)
                        for other_mark in other_measure.getElementsByClass(
                            repeat.RepeatExpression
                        )
                    ):
                        other_measure.insert(mark.offset, copy.deepcopy(mark))


def get_instrument(part, element):
    # unpitched notes can each name their own instrument
    stored = getattr(element, "storedInstrument", None)
    if stored is not None:
        return stored
    return part.getInstrument(returnDefault=False)


def read_score(filename):
    score = converter.parseFile(filename, format="musicxml", forceSource=True)
    if not isinstance(score, stream.Score):
        raise ImportError_("The file doesn't have a score")
    for repeat_barline in score.recurse().getElementsByClass(bar.Repeat):
        if repeat_barline.times is not None and repeat_barline.times > MAX_REPEAT_TIMES:
            measure = repeat_barline.getContextByClass(stream.Measure)
            raise ImportError_(
                f"The repeat in measure {measure.number} plays more than "
                f"{MAX_REPEAT_TIMES} times"
            )
    spell_arrows(score)
    share_jumps(score)
    # music21 renumbers measures when it unrolls jumps
    for measure in score.recurse().getElementsByClass(stream.Measure):
        measure.editorial.written_number = measure.number
    score = score.toSoundingPitch()
    try:
        score = score.expandRepeats()
    except repeat.ExpanderException:
        raise ImportError_(
            "The score's repeats, endings, or jumps can't be followed"
        ) from None
    return score


def tag_notes(score):
    """Stores each note's staff and instrument, which flattening the score
    loses"""
    for staff_number, part in enumerate(score.parts):
        for element in part.recurse().notes:
            element.editorial.staff_number = staff_number
            element.editorial.instrument = get_instrument(part, element)


def get_tied_notes(score):
    """The score's notes, with each tied note combined into the note it's
    tied from. Ties are followed after unrolling, so e.g. a tie into both
    endings stops in each. music21 combines ties separately in each staff,
    but can combine the wrong notes when a measure has more than one voice,
    so each voice is split into its own part first"""
    voice_score = stream.Score(
        [
            voice_part
            for part in score.parts
            for voice_part in part.voicesToParts().parts
        ]
    )
    voice_score.stripTies(inPlace=True, matchByPitch=True)
    return voice_score.flatten().notes


def to_time(quarter_length):
    fraction = Fraction(quarter_length).limit_denominator(MAX_TIME)
    return [fraction.numerator, fraction.denominator]


def get_most_recent(changes, time):
    """The value of the last change at or before time, or None if there
    isn't one. changes are sorted [time, value] pairs"""
    value = None
    for change_time, change_value in changes:
        if change_time > time:
            break
        value = change_value
    return value


def get_measure_numbers(score):
    """Every staff's measures start at the same times, so the first staff's
    are enough"""
    first_part = score.parts.first()
    if first_part is None:
        return []
    return [
        [measure.offset, measure.editorial.get("written_number", measure.number)]
        for measure in first_part.getElementsByClass(stream.Measure)
    ]


def get_key_signatures(score, measure_numbers):
    """Justly has one key at a time, so every pitched staff has to change
    keys together. Unpitched staves' keys don't matter"""
    staff_keys = []
    for part in score.parts:
        flat_part = part.flatten()
        # e.g. grace notes don't count
        if not any(
            element.quarterLength > 0 and not is_unpitched(element)
            for element in flat_part.notes
        ):
            continue
        staff_keys.append(
            [
                [key_signature.offset, key_signature.sharps]
                for key_signature in flat_part.getElementsByClass(
                    music21_key.KeySignature
                )
            ]
        )
    key_signatures = []
    for time in sorted({time for keys in staff_keys for time, _ in keys}):
        sharps = {get_most_recent(keys, time) for keys in staff_keys}
        if len(sharps) > 1:
            measure_number = get_most_recent(measure_numbers, time)
            raise ImportError_(
                f"The key signatures in measure "
                f"{1 if measure_number is None else measure_number} don't match"
            )
        key_signatures.append([to_time(time), sharps.pop()])
    return key_signatures


def get_tempos(score):
    tempos = []
    for metronome_mark in score.flatten().getElementsByClass(tempo.MetronomeMark):
        quarters_per_minute = metronome_mark.getQuarterBPM()
        if quarters_per_minute is not None:
            tempos.append([to_time(metronome_mark.offset), quarters_per_minute])
    return tempos


def convert(filename):
    score = read_score(filename)
    tag_notes(score)
    measure_numbers = get_measure_numbers(score)

    notes = []
    # sorted by staff, so voices are numbered in staff order
    for element in sorted(
        get_tied_notes(score), key=lambda element: element.editorial.staff_number
    ):
        # e.g. grace notes
        if element.quarterLength == 0:
            continue
        is_pitched = not is_unpitched(element)
        instrument = element.editorial.instrument
        for sub_note in get_sub_notes(element):
            new_note = {
                "time": to_time(element.offset),
                "duration": to_time(element.quarterLength),
                "staff": element.editorial.staff_number,
                "is_pitched": is_pitched,
                "instrument_name": ""
                if instrument is None
                else instrument.instrumentName or "",
                "midi_program": None if instrument is None else instrument.midiProgram,
            }
            if is_pitched:
                new_note["midi_number"] = round(sub_note.pitch.ps)
                new_note["septimal_quartertones"] = sub_note.editorial.get(
                    "septimal_quartertones", 0
                )
            notes.append(new_note)

    return {
        "staves": [
            {"part_number": part_number, "part_name": part.partName or ""}
            for part, part_number in zip(score.parts, get_part_numbers(score))
        ],
        "notes": notes,
        "key_signatures": get_key_signatures(score, measure_numbers),
        "measure_numbers": [
            [to_time(time), measure_number]
            for time, measure_number in measure_numbers
        ],
        "tempos": get_tempos(score),
    }


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    # music21 can print warnings, which would corrupt the json
    with contextlib.redirect_stdout(io.StringIO()):
        try:
            result = convert(sys.argv[1])
        except ImportError_ as error:
            result = {"error": str(error)}
        except Exception as error:  # pylint: disable=broad-exception-caught
            result = {"error": f"music21 can't read the score: {error}"}
    json.dump(result, sys.stdout)


if __name__ == "__main__":
    main()
