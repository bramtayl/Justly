#pragma once

#include <QtCore/QList>
#include <QtCore/QMetaType>

struct FluidSynth;

[[nodiscard]] auto get_soundfont_id(FluidSynth& synth) -> int;

struct Program {
  QString name;
  short bank_number;
  short preset_number;
  double release_milliseconds;

  Program(const char* name_input, short bank_number_input,
          short preset_number_input, double release_milliseconds_input);
};

Q_DECLARE_METATYPE(const Program*);

[[nodiscard]] auto is_pitched_bank_number(short bank_number) -> bool;

[[nodiscard]] auto get_some_programs(bool is_pitched) -> const QList<Program>&;

[[nodiscard]] auto get_some_program_names(bool is_pitched)
    -> const QList<QString>&;
