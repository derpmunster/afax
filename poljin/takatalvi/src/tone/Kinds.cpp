// Copied from github.com/derpmunster/takatalvi, core/src/tone/Kinds.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Kinds.h"
#include <tkt/Models.h>

namespace tkt {

std::unique_ptr<Processor> makeGuitarAmp (AmpKind kind)
{
    switch (kind)
    {
        case AmpKind::Clean: return tone::makeCleanAmp();
        case AmpKind::Crunch: return tone::makeCrunchAmp();
        case AmpKind::Modern: return tone::makeModernAmp();
        case AmpKind::Industrial: break;
    }
    return makeIndustrialAmp();
}
std::unique_ptr<Processor> makeBassRig (BassRigKind kind) { return kind == BassRigKind::Clean ? tone::makeCleanBassRig() : makeDrivenBassRig(); }

} // namespace tkt
