#pragma once

#include "TestFixture.hpp"

struct PianoRollTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_piano_roll_events_data();
  void test_piano_roll_events() const;
  void test_piano_roll_events_total_count() const;
  void test_piano_roll_time_bounds() const;
  void test_piano_roll_dock_toggle();
  void test_piano_roll_rebuilds_on_edit();
  static void test_piano_roll_double_click_selects_note_data();
  void test_piano_roll_double_click_selects_note();
  static void test_piano_roll_click_selects_note_data();
  void test_piano_roll_click_selects_note();
  void test_piano_roll_notes_mode_shows_only_chord_notes();
  void test_piano_roll_notes_mode_axis_starts_at_chord_start();
  void test_piano_roll_selection_highlights_chord();
  static void test_piano_roll_selection_highlights_note_data();
  void test_piano_roll_selection_highlights_note();
  void test_piano_roll_selection_ignores_voice_table();
  void test_piano_roll_selection_preserves_multi_row_range();
  void test_piano_roll_drag_selects_chord();
  void test_piano_roll_drag_selects_chord_range();
  void test_piano_roll_playback_selects_chord();
  void test_piano_roll_zoom();
  void test_piano_roll_zoom_actions();
  void test_piano_roll_playhead_starts_past_center();
  void test_piano_roll_playhead_transitions();
  void test_piano_roll_ctrl_wheel_zoom();
  void test_piano_roll_click_stops_playhead();
  void test_piano_roll_right_click_ignored();
  static void test_piano_roll_click_bar_in_chords_mode_data();
  void test_piano_roll_click_bar_in_chords_mode();
  void test_piano_roll_playhead_reaches_end();
  void test_piano_roll_short_clip_catch_up();
  void test_piano_roll_ignores_other_widgets();
  void test_piano_roll_double_click_empty_space();
  void test_piano_roll_drag_before_start();
  void test_piano_roll_click_without_selection();
  void test_piano_roll_click_replaces_note_row();
  void test_piano_roll_click_empty_song();
  void test_piano_roll_minimum_bar_width();
};
