#include "Bittikrassari.h"
#include "Chorus.h"
#include "Diiassari.h"
#include "Diilei.h"
#include "Dissari.h"
#include "Flainsari.h"
#include "Hanuri.h"
#include "Hella.h"
#include "Iikuu.h"
#include "Limitteri.h"
#include "Loyly.h"
#include "Majakka.h"
#include "Masteri.h"
#include "Moltibandi.h"
#include "Nakkimuki.h"
#include "Peikko.h"
#include "Portsari.h"
#include "Presoori.h"
#include "Riiverbi.h"
#include "Suodatin.h"
#include "Takakontti.h"
#include "Tuiske.h"
#include "Viritys.h"

namespace afax
{

namespace
{
    template <typename Fx>
    void add (std::vector<std::unique_ptr<Effect>>& list, int only)
    {
        const bool wanted = only < 0 || only == (int) list.size();
        list.push_back (wanted ? std::unique_ptr<Effect> (std::make_unique<Fx>()) : nullptr);
    }

    std::vector<std::unique_ptr<Effect>> create (int only)
    {
        std::vector<std::unique_ptr<Effect>> result;
        result.reserve (numEffects);

        // Must match EffectId order.
        add<Iikuu> (result, only);
        add<Moltibandi> (result, only);
        add<Masteri> (result, only);
        add<Presoori> (result, only);
        add<Diilei> (result, only);
        add<Riiverbi> (result, only);
        add<Flainsari> (result, only);
        add<Feisseri> (result, only);
        add<Dissari> (result, only);
        add<Bittikrassari> (result, only);
        add<Nakkimuki> (result, only);
        add<Limitteri> (result, only);
        add<Diiassari> (result, only);
        add<Chorus> (result, only);
        add<Loyly> (result, only);
        add<Suodatin> (result, only);
        add<Peikko> (result, only);
        add<Takakontti> (result, only);
        add<Viritys> (result, only);
        add<Tuiske> (result, only);
        add<Portsari> (result, only);
        add<Hanuri> (result, only);
        add<Majakka> (result, only);
        add<Hella> (result, only);

        for (size_t i = 0; i < result.size(); ++i)
            jassert (result[i] == nullptr || (size_t) result[i]->getId() == i);

        return result;
    }
} // namespace

std::vector<std::unique_ptr<Effect>> createAllEffects() { return create (-1); }
std::vector<std::unique_ptr<Effect>> createOneEffect (EffectId id) { return create ((int) id); }

} // namespace afax
