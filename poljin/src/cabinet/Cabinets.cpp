#include "Cabinets.h"
#include "MicCabinet.h"

namespace poljin {

const std::array<CabinetInfo, kNumCabinets>& cabinetTable() noexcept
{
    static constexpr std::array<CabinetInfo, kNumCabinets> table { {
        { "1x12 open", true }, { "2x12 open", true }, { "2x12 closed", true }, { "4x12 vintage", true },
        { "4x12 modern", true }, { "4x10 open", true }, { "8x10 bass", true }, { "Small practice box", true }, { "Own cabinet", true },
    } };
    return table;
}

const std::array<std::string_view, kNumMics>& micNames() noexcept
{
    static constexpr std::array<std::string_view, kNumMics> names { "Dynamic", "Ribbon", "Condenser" };
    return names;
}

std::unique_ptr<tkt::Processor> makeCabinet (CabinetKind k)
{
    // The user's own needs a recording; until there is one, the 2x12 open stands there.
    const auto* model = cab::cabinetModel (k);
    return cab::makeMicCabinet (model != nullptr ? *model : *cab::cabinetModel (CabinetKind::TwoOpen));
}

std::unique_ptr<tkt::Processor> makeOwnCabinet (const tkt::Impulse& i) { return tkt::makeImpulseCabinet (i); }

} // namespace poljin
