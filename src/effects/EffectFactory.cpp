#include "Bittikrassari.h"
#include "Chorus.h"
#include "Diiassari.h"
#include "Diilei.h"
#include "Dissari.h"
#include "Flainsari.h"
#include "Iikuu.h"
#include "Limitteri.h"
#include "Loyly.h"
#include "Masteri.h"
#include "Moltibandi.h"
#include "Nakkimuki.h"
#include "Peikko.h"
#include "Presoori.h"
#include "Riiverbi.h"
#include "Suodatin.h"

namespace afax
{

std::vector<std::unique_ptr<Effect>> createAllEffects()
{
    std::vector<std::unique_ptr<Effect>> result;
    result.reserve (numEffects);

    // Must match EffectId order.
    result.push_back (std::make_unique<Iikuu>());
    result.push_back (std::make_unique<Moltibandi>());
    result.push_back (std::make_unique<Masteri>());
    result.push_back (std::make_unique<Presoori>());
    result.push_back (std::make_unique<Diilei>());
    result.push_back (std::make_unique<Riiverbi>());
    result.push_back (std::make_unique<Flainsari>());
    result.push_back (std::make_unique<Feisseri>());
    result.push_back (std::make_unique<Dissari>());
    result.push_back (std::make_unique<Bittikrassari>());
    result.push_back (std::make_unique<Nakkimuki>());
    result.push_back (std::make_unique<Limitteri>());
    result.push_back (std::make_unique<Diiassari>());
    result.push_back (std::make_unique<Chorus>());
    result.push_back (std::make_unique<Loyly>());
    result.push_back (std::make_unique<Suodatin>());
    result.push_back (std::make_unique<Peikko>());

    for (size_t i = 0; i < result.size(); ++i)
        jassert ((size_t) result[i]->getId() == i);

    return result;
}

} // namespace afax
