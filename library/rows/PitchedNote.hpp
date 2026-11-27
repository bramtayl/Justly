#pragma once

#include "cell_types/Interval.hpp"
#include "rows/Note.hpp"

static const auto HALFSTEPS_PER_OCTAVE = 12;

[[nodiscard]] auto frequency_to_midi_number(double key) -> double;

[[nodiscard]] auto midi_number_to_frequency(double midi_number) -> double;

struct PitchedNote : Note {
  Interval interval;

  void from_xml(xmlNode& node);

  [[nodiscard]] static auto get_clipboard_schema() -> const char*;

  [[nodiscard]] static auto get_xml_field_name() -> const char*;

  [[nodiscard]] static auto get_number_of_columns() -> int;

  [[nodiscard]] static auto get_column_name(int column_number) -> const char*;

  [[nodiscard]] static auto get_cells_name() -> const char*;

  [[nodiscard]] static constexpr auto is_pitched() -> bool { return true; }

  [[nodiscard]] auto get_data(int column_number) const -> QVariant;

  void set_data(int column_number, const QVariant& new_value);

  void column_to_xml(xmlNode& node, int column_number) const;

  [[nodiscard]] auto operator==(const PitchedNote& other) const
      -> bool = default;
};
