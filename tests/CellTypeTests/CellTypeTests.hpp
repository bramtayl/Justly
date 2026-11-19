#pragma once

#include "TestFixture.hpp"

struct CellTypeTests : public TestFixture {
  Q_OBJECT
 private slots:
  static void test_editable_data();
  void test_editable();
  void test_frequency_bound_data();
  void test_frequency_bound();
  static void test_frequency_in_status_data();
  void test_frequency_in_status();
  void test_gain();
  void test_interval_button_data();
  void test_interval_button();
  void test_interval_presets();
  static void test_unreduced_ratio_from_xml_data();
  void test_unreduced_ratio_from_xml();
  static void test_string_to_maybe_int_data();
  static void test_string_to_maybe_int();
  void test_octave_bound();
  void test_octave_bound_chord();
  void test_ratio_bound_data();
  void test_ratio_bound();
};
