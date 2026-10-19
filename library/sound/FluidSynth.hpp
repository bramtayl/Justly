#pragma once

#include <fluidsynth.h>

#include <memory>

#include "common/helpers.hpp"

struct FluidSettings;

struct FluidSynth
    : std::unique_ptr<fluid_synth_t, CDeleter<delete_fluid_synth>> {
  explicit FluidSynth(FluidSettings& settings);
};
