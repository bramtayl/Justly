#pragma once

#include <fluidsynth.h>

#include <memory>

#include "common/helpers.hpp"

using FluidDriver =
    std::unique_ptr<fluid_audio_driver_t, CDeleter<delete_fluid_audio_driver>>;
