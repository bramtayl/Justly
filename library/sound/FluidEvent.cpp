#include "sound/FluidEvent.hpp"

FluidEvent::FluidEvent() : unique_ptr(new_fluid_event()) {
  Q_ASSERT(get() != nullptr);
}
