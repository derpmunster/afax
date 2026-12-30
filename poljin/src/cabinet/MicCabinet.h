#pragma once
#include "CabinetData.h"
#include <memory>

namespace poljin::cab {

/** A speaker cabinet and two microphones, worked out from its shape. Latency 0. */
std::unique_ptr<tkt::Processor> makeMicCabinet (const CabinetModel&);

} // namespace poljin::cab
