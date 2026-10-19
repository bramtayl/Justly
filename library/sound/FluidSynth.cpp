#include "sound/FluidSynth.hpp"

#include "sound/FluidSettings.hpp"

FluidSynth::FluidSynth(FluidSettings& settings)
    : unique_ptr(new_fluid_synth(settings.get())) {
  Q_ASSERT(get() != nullptr);
}
