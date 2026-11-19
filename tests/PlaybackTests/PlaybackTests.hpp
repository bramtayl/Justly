#pragma once

#include "TestFixture.hpp"

struct PlaybackTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_play_data();
  void test_play();
  void test_play_to_end_starts_playhead();
  static void test_play_to_end_data();
  void test_play_to_end();
  static void test_play_velocity_error_data();
  void test_play_velocity_error();
  void test_play_channel_exhausted();
  void test_play_shares_channels();
  static void test_play_chord_error_data();
  void test_play_chord_error();
};
