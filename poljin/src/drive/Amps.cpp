#include "Amps.h"
#include "AmpRig.h"
#include "AmericanClean.h"
#include "BritishCrunch.h"
#include <tkt/Models.h>
#include <utility>

namespace poljin {

const std::array<AmpInfo, kNumAmps>& ampTable() noexcept
{
    static constexpr std::array<AmpInfo, kNumAmps> table { {
        { "American Clean", true }, { "British Chime", false }, { "British Crunch", true }, { "British Lead", false },
        { "Modern", true }, { "Industrial", true }, { "Bass", false },
    } };
    return table;
}

namespace {

/** One of Takatalvi's, with Poljin's knobs. Its Tight stays in the middle. Presence and Sag do nothing in it yet. */
class FromTakatalvi final : public tkt::Processor
{
public:
    explicit FromTakatalvi (tkt::AmpKind k) : amp_ (tkt::makeGuitarAmp (k)) { amp_->setParam (4, 0.5f); }

    void prepare (double rate, int maxBlock) override { amp_->prepare (rate, maxBlock); }
    void reset() noexcept override { amp_->reset(); }
    void setParam (int index, float v) noexcept override
    {
        if (index <= AmpTreble)      amp_->setParam (index, v);
        else if (index == AmpMaster) amp_->setParam (5, v);
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override { amp_->process (l, r, n, c); }
    int latencySamples() const noexcept override { return amp_->latencySamples(); }
    void hurry (bool on) noexcept override { amp_->hurry (on); }

private:
    std::unique_ptr<tkt::Processor> amp_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeAmp (AmpKind k)
{
    using Old = tkt::AmpKind;
    switch (k)
    {
        case AmpKind::AmericanClean: return std::make_unique<drive::AmpRig<drive::AmericanClean>>();
        case AmpKind::BritishChime:
        case AmpKind::Bass:          return std::make_unique<FromTakatalvi> (Old::Clean);
        case AmpKind::BritishCrunch: return std::make_unique<drive::AmpRig<drive::BritishCrunch>>();
        case AmpKind::BritishLead:   return std::make_unique<FromTakatalvi> (Old::Crunch);
        case AmpKind::Modern:        return std::make_unique<FromTakatalvi> (Old::Modern);
        case AmpKind::Industrial:
        case AmpKind::Count:         break;
    }
    return std::make_unique<FromTakatalvi> (Old::Industrial);
}

} // namespace poljin
