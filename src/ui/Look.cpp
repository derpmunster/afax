#include "Look.h"

namespace afax
{

void drawPlainPlate (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
{
    g.setColour (inks.plate);
    g.fillRect (a.window);
    g.setColour (inks.header);
    g.fillRect (a.header);
    g.setColour (inks.line);
    g.fillRect (a.body.withHeight (1.0f));
    g.fillRect (a.footer.withHeight (1.0f));
    g.setColour (inks.field);
    g.fillRect (a.graph);
}

const Look& getLook (EffectId id)
{
    switch (id)
    {
        case EffectId::iikuu:         return examLook;
        case EffectId::moltibandi:    return recyclingLook;
        case EffectId::masteri:       return bookLook;
        case EffectId::presoori:      return tankLook;
        case EffectId::diilei:        return sonarLook;
        case EffectId::riiverbi:      return wellLook;
        case EffectId::flainsari:     return toyLook;
        case EffectId::feisseri:      return rayGunLook;
        case EffectId::dissari:       return denimLook;
        case EffectId::bittikrassari: return siteLook;
        case EffectId::nakkimuki:     return cupLook;
        case EffectId::limitteri:     return ledgerLook;
        case EffectId::diiassari:     return quietLook;
        case EffectId::chorus:        return officeLook;
        case EffectId::loyly:         return saunaLook;
        case EffectId::suodatin:      return garageLook;
        case EffectId::peikko:        return forestLook;
        case EffectId::takakontti:    return bootLook;
        case EffectId::viritys:       return mopedLook;
        case EffectId::tuiske:        return blizzardLook;
        case EffectId::portsari:      return doorLook;
        case EffectId::hanuri:        return pavilionLook;
        case EffectId::majakka:       return lighthouseLook;
        case EffectId::hella:         return stoveLook;
        case EffectId::count:         break;
    }
    return examLook;
}

juce::String mainControlOf (EffectId id)
{
    switch (id)
    {
        case EffectId::presoori:      return "presoori.threshold";
        case EffectId::diilei:        return "diilei.feedback";
        case EffectId::riiverbi:      return "riiverbi.decay";
        case EffectId::flainsari:     return "flainsari.depth";
        case EffectId::feisseri:      return "feisseri.depth";
        case EffectId::dissari:       return "dissari.drive";
        case EffectId::bittikrassari: return "bittikrassari.bits";
        case EffectId::nakkimuki:     return "nakkimuki.fat";
        case EffectId::limitteri:     return "limitteri.gain";
        case EffectId::diiassari:     return "diiassari.threshold";
        case EffectId::chorus:        return "chorus.depth";
        case EffectId::loyly:         return "loyly.warmth";
        case EffectId::suodatin:      return "suodatin.cutoff";
        case EffectId::peikko:        return "peikko.pitch";
        case EffectId::takakontti:    return "takakontti.boost";
        case EffectId::viritys:       return "viritys.speed";
        case EffectId::tuiske:        return "tuiske.air";
        case EffectId::portsari:      return "portsari.threshold";
        case EffectId::hanuri:        return "hanuri.detune";
        case EffectId::majakka:       return "majakka.depth";
        case EffectId::hella:         return "hella.low";
        case EffectId::iikuu:
        case EffectId::moltibandi:
        case EffectId::masteri:
        case EffectId::count:         break;
    }
    return {};
}

} // namespace afax
