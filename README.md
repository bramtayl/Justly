# Justly

[![codecov](https://codecov.io/github/bramtayl/Justly/branch/master/graph/badge.svg?token=MUNbRKjHpZ)](https://codecov.io/github/bramtayl/Justly/tree/master)
[![build](https://github.com/bramtayl/Justly/actions/workflows/workflow.yaml/badge.svg)](https://github.com/bramtayl/Justly/actions/workflows/workflow.yaml)
[![license](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE.md)

## Table of contents

- [Installation](#installation)
- [Motivation](#motivation)
- [Notation](#notation)
- [Interface](#interface)
  - [Interval buttons](#interval-buttons)
  - [Piano roll](#piano-roll)
  - [Keyboard shortcuts](#keyboard-shortcuts)
- [Import](#import)
- [Example](#example)
- [License](#license)

## Installation

You can download binaries for MacOS and Windows [here](https://github.com/bramtayl/Justly/releases/latest).
On Windows, the installer adds Justly to the start menu and opens songs and MusicXML scores with it.
On Linux, build the [Flatpak](BUILDING.md#flatpak), or build from source.
For build instructions, see [BUILDING.md](BUILDING.md).

## Motivation

You can use Justly to both compose and play music using any pitches you want.
Using staff notation, you can only write the pitched notes of the 12-tone scale.
Some intervals in any 12-tone scale are close to harmonic, but other intervals are not.
Johnston [expanded staff notation](http://marsbat.space/pdfs/EJItext.pdf), but relying on staff notation limited him.

New to Justly? The [Example](#example) walks through a worked song with screenshots before you dig into the notation rules below.

## Notation

### Ratios

In Justly, you write ratios as a rational fraction (integer / integer).
Justly will omit the numerator if it is 1, and omit the denominator if it is 1.
Therefore:

- "" represents the ratio 1
- "/2" represents the ratio 1/2

### Intervals

In Justly, you write intervals as a rational fraction (integer / integer) times a power of 2.
An "o" suffix is a short hand for "\*2^", similar to how the "e" suffix is shorthand for "*10^".

Justly will omit the numerator if it is 1, the denominator if it is 1, and the octave if it is 0.
Therefore:

- "" represents the interval 1
- "/3" represents the interval 1/3
- "o1" represents the interval 2^1
- "/3o1" represents the interval (1/3)*2^1

You will likely only need to know 4 "prime" intervals.

- Octave: 2 = o1
- Perfect fifth: 3/2
- Major third: 5/4
- Harmonic seventh: 7/4

Note that the numerators of these intervals are the first 4 prime numbers.

To go up by an interval, multiply by the interval.
So to go up by a fifth, multiply by 3/2.

To go down instead of up, divide by the interval.
So to go down by a fifth, divide by 3/2 = multiply by 2/3.

You can create new intervals by multiplying and dividing intervals.
For example, a minor third is up a perfect fifth and down a major third: 3/2 * 4/5 = 6/5.

Here are some useful composite intervals:

- Minor second: 16/15 (/15o4) = octave / perfect fifth / major third
- Major second: 9/8 (9o-3) = perfect fifth * perfect fifth / octave
- Minor third: 6/5 (3/5o1) = perfect fifth / major third
- Perfect fourth: 4/3 (/3o2) = octave / perfect fifth
- Tritone: 45/32 (45o-5) = perfect fifth * perfect fifth * major third / octave
- Minor sixth: 8/5 (/5o3) = octave / major third
- Major sixth: 5/3 = octave / perfect fifth * major third
- Minor seventh: 9/5 = perfect fifth * perfect fifth / major third
- Major seventh: 15/8 (15o-3) = perfect fifth * major third

### Gain vs. velocity

In Justly, there are two kinds of volume: "gain", which is the speaker volume, and "velocity", the force with which Justly plays a note. You can adjust the gain of the whole song, or the velocity of different notes.

### Starting values

- "Gain" is the linear output gain multiplier (not decibels) applied by the FluidSynth synthesizer, between 0 and 10.
- "Starting key" is the starting key, in Hz. For reference, see the [piano key frequencies on Wikipedia](https://en.wikipedia.org/wiki/Piano_key_frequencies).
- "Starting velocity" is the starting velocity, between 0 and 127.
- "Starting tempo" is the starting tempo, in beats per minute (bpm).

### Instruments

You can use any of the instruments included with [MuseScore's MS Basic soundfont](https://github.com/musescore/MuseScore/tree/master/share/sound).

Percussion instruments are nested into "percussion sets". Each percussion set has a name and a set of sounds associated with the MIDI numbers 0-127. Some of these MIDI numbers will have no sounds associated with them, and the sound associated with a particular number will vary. The sounds roughly correspond to the [Roland MIDI standard](https://www.voidaudio.net/percussion.html).

### Voices

Each pitched/unpitched note is played with a pitched/unpitched voice, respectively.

Pitched voices have the following fields:

- "Instrument": The MIDI instrument
- "Velocity ratio": The volume of the instrument
- "Name": the name of the voice

Unpitched voices have the following fields:

- "Percussion set": the percussion set
- "MIDI number": the MIDI number for the percussion instrument in the set
- "Velocity ratio": the velocity ratio of the instrument
- "Name": the name of the voice

### Timeline: chords and modulations

The timeline is a list of chords, in the order they play.

A chord is a set of pitched and unpitched notes that begin playing simultaneously. A chord can also modulate, changing the key, velocity, and tempo from its start on. A chord modulates if any of its modulation fields, including words, isn't blank.

Chords have the following fields, each corresponding to a column. The modulation's columns come first, grouped under "Modulation".

- "Interval": Justly multiplies the current key by this ratio.
- "Velocity ratio": Justly multiplies the current velocity by this ratio.
- "Tempo ratio": Justly multiplies the current tempo by this ratio.
- "Words": text associated with the modulation
- "Beats": The number of beats until the next chord starts
- "Pitched notes": the number of pitched notes in the chord.
- "Unpitched notes": the number of unpitched notes in the chord.

A chord that modulates never merges into the chord before it while viewing some voices (see below), even if it only has words.

Both pitched and unpitched notes both have the following fields:

- "Voice": the name of the pitched/unpitched voice.
- "Beats": When Justly starts the chord, Justly will play the note for this number of beats.
- "Velocity ratio": Justly sets the note velocity to the current velocity times this ratio.
- "Words": text associated with the note.

Pitched notes have the following additional fields.

- "Interval": Justly sets the note's pitch to this interval times the current key.

### Sections and the arrangement

A song is made of sections, each with its own timeline, and an arrangement, which plays the sections in order. The arrangement can play a section any number of times, e.g. a chorus between each verse.

To edit the sections, select "Sections" from the "View" menu. Sections have the following fields:

- "Name": the section's name, which the arrangement uses to play it.
- "Chords": the number of chords in the section.

When you select a section, the status bar shows how it changes the key, velocity, and tempo, and how long it lasts, in beats of the tempo it starts with. For example, a section that's twice as fast for one beat, then back to the starting tempo for another, lasts 3/2 beats. Ratios too big to write exactly are approximate, and the interval is also shown in cents.

Renaming a section renames it in the arrangement too. A new section is named with the next free letter. You can't remove a section the arrangement plays, or remove every section.

To edit the arrangement, select "Arrangement" from the "View" menu. Each row of the arrangement plays a section, and can also modulate, like a chord, before the section starts. The modulation's columns come first, grouped under "Modulation", then:

- "Section": the section to play.
- "Chords": the number of chords in the section.

Modulations last after the section ends, just like a chord's. So if a section ends in a different key than it started, the next time it plays, it starts from that key. For example, a section that goes up a fifth, down a fourth, up a fifth, down a fourth, and down a major third ends a syntonic comma (81/80) higher than it started, so each time it plays, it plays a comma higher. To play it in the same key each time, modulate back by the opposite ratio, e.g. 80/81, in the arrangement row that plays it again.

To edit a section's timeline, double click its "Chords" cell, in either the sections or the arrangement. The timeline starts when, and with the key, velocity, and tempo, the arrangement row plays it, so times in the status bar are from the start of the song. Opening a section from the sections table uses the first arrangement row that plays it, or, if the arrangement doesn't play it, the starting key, velocity, and tempo. The timeline's heading names the section, e.g. "Section A".

Undoing or redoing an edit to a timeline goes back to the section it was made in.

### Viewing some voices

Select "Shown voices" in the "View" menu to open a panel with a checkbox for each voice, in the same color as in the piano roll.
Uncheck voices to hide their notes, and view and edit only the checked voices' notes.
Double click a voice to view only that voice.
Click "Show all voices", or check every voice, to go back.
At least one voice stays checked.

While viewing some voices:

- A chord with none of the voices' notes merges into the chord before it, unless it modulates, or is the section's first chord. So a chord's "Beats" is the time until the voices' next chord.
- Changing a chord's "Beats", or inserting or removing chords, moves the voices' later chords, but not other voices'. The voices' chords can't start at or after the next chord that modulates. After the last one, the section gets longer or shorter instead.
- If the voices start a note when no chord starts, Justly splits the song's chord there. If a chord is left with no notes from any voice, Justly merges it into the chord before it.
- A new chord starts with a note for the first checked voice, pitched voices first. New notes are for the first checked voice of their kind.
- The pitched or unpitched notes of a chord only open if a voice of that kind is checked.
- Modulations are shown, but can't be changed, added, or removed, since they change every voice.
- Playing and the piano roll only include the checked voices. Saving and exporting include every voice.
- Renaming a voice keeps it checked. Removing every checked voice shows every voice again.

Undoing or redoing an edit goes back to the view it was made in.

### Keeping later timing

Normally, changing how long chords last moves every chord after them. To keep the chords after an edit where they are, check "Keep later timing" in the "Edit" menu. Then:

- Changing a chord's "Beats" takes the difference from the next chord.
- Inserted chords take their time from the chord before them.
- Removed chords give their time to the chord before them, or, if there isn't one, the chord after.

While viewing some voices, this only changes their chords, and never takes time from a chord that modulates.

### Keeping later modulation

Normally, changing a chord's modulation changes the key, velocity, and tempo of every chord after it. To only change the edited chords, check "Keep later modulation" in the "Edit" menu. Then the chord after an edit changes its modulation the opposite way:

- Changing a chord's interval, velocity ratio, or tempo ratio changes the next chord's by the inverse ratio. For example, changing an interval from 3/2 to 5/4 multiplies the next chord's interval by 6/5.
- Inserted chords' modulations are taken back out of the chord after them.
- Removed chords' modulations move to the chord after them.

Words don't carry over, so they aren't changed. If the next chord's modulation would be too large or too fine to write as a ratio, Justly warns and doesn't make the edit. "Keep later timing" and "Keep later modulation" can be used together.

Both only keep the timing or modulation of later chords in the same section. Editing a section's last chord changes when, or in what key, velocity, and tempo, every section after it in the arrangement plays, just like editing the song's last chord.

## Interface

### Controls

You can edit the gain, starting key, starting velocity, and starting tempo using the controls on the left. There are also buttons for raising or lowering the interval of selected chords (see [Interval buttons](#interval-buttons) below).

### Interval buttons

There are buttons on the left for raising (+) or lowering (-) the pitch ratio of selected chords or pitched notes by:

- A major third (5/4)
- A perfect fifth (3/2)
- A harmonic seventh (7/4)
- An octave (2)

Below these, there is one more row for raising or lowering by any interval you choose.
You can type the interval in directly, or pick one from the dropdown underneath: a minor second (/15o4), major second (9o-3), minor third (3/5o1), perfect fourth (/3o2), tritone (45o-5), minor sixth (/5o3), major sixth (5/3), minor seventh (9/5), or major seventh (15o-3).
The dropdown shows "Custom" when the interval you typed isn't one of these.

### Table editor

Each row of the table represents a unit: a chord, pitched note, or unpitched note.

You can select a single cell by clicking on it.
Hold shift to select multiple cells.
When you select a chord or pitched note cell, Justly will show corresponding frequency and approximate piano key in the status bar at the bottom.

- To edit the unpitched voices, select "Unpitched voices" from the "View" menu.
- To edit the pitched voices, select "Pitched voices" from the "View" menu.
- To edit the pitched notes of a chord, double click its "Pitched notes" cell. 
- To edit the unpitched notes of a chord, double click its "Unpitched notes" cell.
- To edit the sections or the arrangement, select "Sections" or "Arrangement" from the "View" menu.
- To edit a section's timeline, double click its "Chords" cell in the sections or the arrangement.
- To go back to the timeline, select "Back to timeline" from the "View" menu (see [View Menu](#view-menu) below).

### Piano roll

Select "Piano roll" from the "View" menu to show or hide the piano roll, a graphical view of the song docked at the bottom of the window.

The piano roll plots pitched notes by pitch (vertical axis) against time (horizontal axis); unpitched notes are shown in lanes below the pitch axis. A legend on the right identifies each voice by color.

The piano roll shows the whole arrangement. The notes of the open section, where it was opened, are drawn normally, and the rest are faded, including other times the arrangement plays the same section. If the arrangement doesn't play the open section, the piano roll only shows that section. Selecting arrangement rows selects their notes.

While playing, a red playhead line marks the current playback position and scrolls to follow it. Click or drag anywhere in the piano roll to move the playhead to that time, which also selects the corresponding chord in the table, if it's in the open section. Double click a note to select it in the table; if it's faded, Justly first opens its section where the arrangement plays it.

Select "Zoom in" or "Zoom out" from the "View" menu, or hold Ctrl and scroll the mouse wheel over the piano roll, to zoom the time axis in or out under the cursor. Only the time axis zooms; the pitch axis does not.

### File Menu

In the "File" menu, you can choose among the following options:

- "Open" to open a previously saved song (a .justly file), or to import a MusicXML file, compressed (.mxl) or uncompressed (see [Import](#import) below). On Linux and MacOS, you can also open a song, or import a MusicXML file, from your file manager.
- "Save" to save the song in the previous location.
- "Save As" to save the song in a new location.
- "Export recording" to export a recording of the song, playing the whole arrangement, as a wav file.

### Edit Menu

In the "Edit" menu, you can choose among the following options:

- "Undo" to undo any action.
- "Redo" to redo any action.
- "Cut" to cut a selected group of cells.
- "Copy" to copy a selected group of cells.
- "Paste" to choose among the following:
  - "Over" to paste over the selected cells.
  - "Into start" to paste rows into the start of the table.
  - "After" to paste rows after the selected cells.

- "Insert" to choose among the following:
  - "After" to insert a row after the selected cells.
  - "Into start" to insert a row into the start of the table.
- "Delete cells" to delete cell contents.
- "Remove rows" to remove selected rows.
- "Keep later timing" to keep the chords after an edit where they are (see [Keeping later timing](#keeping-later-timing) above).
- "Keep later modulation" to keep the key, velocity, and tempo of the chords after an edit (see [Keeping later modulation](#keeping-later-modulation) above).

### View Menu

In the "View" menu, you can choose among the following options:

- "Back to timeline" to view the timeline.
- "Pitched voices" to view pitched voices.
- "Unpitched voices" to view unpitched voices.
- "Sections" to view the sections (see [Sections and the arrangement](#sections-and-the-arrangement) above).
- "Arrangement" to view the arrangement.
- "Shown voices" to show or hide the panel for viewing every voice, or only some (see [Viewing some voices](#viewing-some-voices) above).
- "Previous chord" to view the pitched or unpitched notes of the previous chord.
- "Next chord" to view the pitched or unpitched notes of the next chord.
- "Piano roll" to show or hide the piano roll (see [Piano roll](#piano-roll) above).
- "Zoom in" to zoom in the piano roll's time axis.
- "Zoom out" to zoom out the piano roll's time axis.

### Play Menu

In the play menu, you can choose among the following options:

- "Play selection" to play a selection of chords or notes. If you play a selection of chords, you will skip any previous chords, and only play the selected chords. If you play a selection of notes within a chord, you will skip any previous chords, and only play the selected notes within the current chord.
- "Play to end" like "Play selection", but instead of stopping after the selection, Justly continues playing through to the end of the song, including the rest of the arrangement.

Playing arrangement rows plays their sections, starting with the key, velocity, and tempo the arrangement reaches there.
- "Stop Playing" to stop playing.

### Keyboard shortcuts

| Action | Shortcut | Menu |
| --- | --- | --- |
| Open | Ctrl+O | File |
| Save | Ctrl+S | File |
| Save As | Ctrl+Shift+S | File |
| Undo | Ctrl+Z | Edit |
| Redo | Ctrl+Shift+Z | Edit |
| Cut | Ctrl+X | Edit |
| Copy | Ctrl+C | Edit |
| Paste "Over" | Ctrl+V | Edit |
| Paste "After" | Ctrl+Shift+V | Edit |
| Insert "After" | Shift+Enter | Edit |
| Insert "Into start" | Ctrl+T | Edit |
| Delete cells | Delete | Edit |
| Remove rows | Ctrl+Backspace | Edit |
| Back to timeline | Alt+Left | View |
| Previous chord | Ctrl+Shift+Tab | View |
| Next chord | Ctrl+Tab | View |
| Zoom in | Ctrl++ | View |
| Zoom out | Ctrl+- | View |
| Play selection | Space | Play |
| Play to end | Shift+Space | Play |
| Stop playing | Escape | Play |

"Export recording", Paste "Into start", "Pitched voices", "Unpitched voices", "Sections", "Arrangement", and "Piano roll" have no keyboard shortcut; use the menus above instead.

On macOS, Ctrl in the table above is usually Cmd; a few navigation shortcuts (Back to chords, Previous chord, Next chord) use different key combinations on macOS, shown in the menu itself.

## Import

Justly can import sheet music written in MusicXML.
To do so, Justly uses a few heuristics.

Justly uses the current key signature to find the tonic. Justly then uses the following scale relative to the tonic:

- Minor second: 16/15
- Major second: 9/8
- Minor third: 6/5
- Major third: 5/4
- Perfect fourth: 4/3
- Tritone: 45/32
- Perfect fifth: 3/2
- Minor sixth: 8/5
- Major sixth: 5/3
- Minor seventh: 9/5
- Major seventh: 15/8
- Perfect octave: 2

For example, in the key of A, the frequency of any E (a perfect fifth away from the tonic) will be 3/2 of the frequency of the tonic below it.

This scale guarantees that the major/minor triads based on the tonic (I), dominant (V), and subdominant (IV) will be in tune. For example, in the key of C, the C major/minor, F major/minor, and G major/minor triads will all be in tune.

When the key signature changes, Justly modulates by the interval of the new key in the old key signature. So, if you modulate from the key of A to the key of E, Justly will modulate by an interval of 3/2 (plus or minus an octave).

A chord modulates wherever the key signature or the tempo changes, with the measure number in its words. Each imported note's words also start with its measure number, e.g. "m. 12: C4+" for a pitched note, or "m. 12" for an unpitched note.

If the score repeats or jumps, e.g. with repeat barlines, endings, D.C., D.S., codas, or fine, Justly keeps the repeats, using sections (see [Sections and the arrangement](#sections-and-the-arrangement) above). Justly cuts the score wherever it jumps from or to, and each part between cuts becomes a section, named after its measures, e.g. "m. 1–8". The arrangement then plays the sections in the order the score does. For example, a repeat with first and second endings becomes three sections: the repeated measures, the first ending, and the second ending. Every time a section plays, it starts in the key and tempo it's written in, so the arrangement row that plays it modulates there from wherever the section before it ended. A score without repeats or jumps becomes one section. A note tied across a jump is only combined where the section first plays.

Justly reads each note's pitch from its accidentals the way a musician would: a note without an accidental takes the most recent accidental on the same staff, step, and octave earlier in the measure, or otherwise the key signature. A note tied across a barline keeps the pitch it was tied from.

Justly reads accidentals with arrows, which usually denote quartertone adjustments, as septimal quartertone adjustments instead.

- A down arrow lowers a note by a septimal quartertone, 36/35 (about 49 cents). For example, in the key of G, F natural with a down arrow is a harmonic seventh (7/4) above G, instead of a minor seventh (9/5).
- An up arrow raises a note by a septimal quartertone. For example, in the key of D major, B with an up arrow is a harmonic seventh (7/4) below the fifth A, instead of a minor seventh (9/5).

Arrows work on naturals, sharps, flats, double sharps, and double flats. You can write them with the arrow accidentals in MuseScore and similar notation programs. Justly doesn't support other microtonal accidentals, such as quartertone sharps and flats.

Here are some tips for importing music written in standard notation:

- Change key signatures every time the underlying chord in the music changes, as follows:
  - For major chords, e.g. C major, use the major key of the root, e.g. C major.
  - For minor chords, e.g. A minor, use the *major* key of the root, e.g. A major.
  - For seventh chords, e.g. G-B-D-F, use the major key of the root, e.g. G major, and use a down arrow to mark the harmonic seventh, e.g. F natural, so that all of the notes will be in the overtone series of G.
  - For half-diminished seventh chords, e.g. B-D-F-A, use the *major* key of the third, e.g. D major, and use an up arrow to mark the root (B), so that all the notes will be in the undertone series of A.

## Example

This example is the [simple.justly](examples/simple.justly) file in the examples folder.

Here is screenshot of the chords in the song:

![chords screenshot](examples/chords.png)

The song starts with a key of frequency 220Hz, that is, A3.

The key does not change in the first chord.

After 1 beat, the key changes: Justly divides the key by 3/2, so the key goes down by a fifth. Now, the key is close to D4.

After 1 more beat, Justly multiplies the key by 3/2, so the key goes up by a fifth. Now, the key is back to A3.

Here is a screenshot of the pitched notes in the first chord:

![chord 1 pitched notes screenshot](examples/chord_1_pitched_notes.png)

The pitched notes in the first chord are the tonic (≈A3), third (≈C#4), and fifth (≈E4).

Here is a screenshot of the pitched notes in the second chord:

![chord 2 pitched notes screenshot](examples/chord_2_pitched_notes.png)

The pitched notes in the second chord are the fifth (≈A3), up 1 octave (≈D4), and up 1 octave and a third (≈F#4). 

Here is a screenshot of the pitched notes in the third chord:

![chord 3 pitched notes screenshot](examples/chord_3_pitched_notes.png)

The pitched notes in the third chord are the tonic (≈A3), third (≈C#4), and fifth (≈E4).

## License

Justly is licensed under the [MIT License](LICENSE.md).

Justly is bundled with libraries that are licensed separately, listed in [share/licenses](share/licenses/README.md).
