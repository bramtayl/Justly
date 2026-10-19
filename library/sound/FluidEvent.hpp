#pragma once

#include <fluidsynth.h>

#include <memory>

#include "common/helpers.hpp"

struct FluidEvent
    : std::unique_ptr<fluid_event_t, CDeleter<delete_fluid_event>> {
  FluidEvent();
};
