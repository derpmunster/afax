// Copied from github.com/derpmunster/takatalvi, core/src/tone/Kinds.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <tkt/Processor.h>
#include <memory>

namespace tkt::tone {

// One file each. Models.h names the ones that are for everyone, and Kinds.cpp picks.
std::unique_ptr<Processor> makeCleanAmp();
std::unique_ptr<Processor> makeCrunchAmp();
std::unique_ptr<Processor> makeModernAmp();
std::unique_ptr<Processor> makeCleanBassRig();

} // namespace tkt::tone
