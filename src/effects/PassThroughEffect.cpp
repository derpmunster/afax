#include "PassThroughEffect.h"

namespace afax
{

std::vector<std::unique_ptr<Effect>> createAllEffects()
{
    std::vector<std::unique_ptr<Effect>> result;
    result.reserve (numEffects);

    // Replace each placeholder with its real class as the effect is built.
    for (const auto& info : getAllEffects())
        result.push_back (std::make_unique<PassThroughEffect> (info.id));

    return result;
}

} // namespace afax
