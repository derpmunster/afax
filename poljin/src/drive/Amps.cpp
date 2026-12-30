#include "Amps.h"
#include "AmpRig.h"
#include "AmericanClean.h"
#include "BritishCrunch.h"
#include "Rest.h"
#include <tkt/Models.h>
#include <cmath>
#include <utility>

namespace poljin {

const std::array<AmpInfo, kNumAmps>& ampTable() noexcept
{
    static constexpr std::array<AmpInfo, kNumAmps> table { {
        { "American Clean", true }, { "British Chime", false }, { "British Crunch", true }, { "British Lead", false },
        { "Modern", true }, { "Industrial", true }, { "Bass", true },
    } };
    return table;
}

namespace {

/** And all of them down by this much: a guitar at -18 dBFS rms comes out near -16 LUFS, with room for its peaks. */
constexpr double kDown = -6;
/** In dB, for each amp: what makes all of them equally loud with every knob in the middle, into the 2x12 open, as the mean
    of twelve recorded guitar parts. British Crunch is the measure. The test is in DriveTests.cpp. */
constexpr std::array<double, kNumAmps> kTrims { 1.9, 1.4, 0, 0.4, -3.5, 2.8, -5.9 };

/** One of Takatalvi's, with Poljin's knobs. Its Tight stays in the middle. Presence and Sag do nothing in it yet. */
class FromTakatalvi final : public tkt::Processor
{
public:
    FromTakatalvi (tkt::AmpKind k, double trim) : amp_ (tkt::makeGuitarAmp (k)), trim_ (static_cast<float> (trim)) { amp_->setParam (4, 0.5f); }

    void prepare (double rate, int maxBlock) override { rest_.prepare (rate); amp_->prepare (rate, maxBlock); }
    void reset() noexcept override { rest_.wake(); amp_->reset(); }
    void setParam (int index, float v) noexcept override
    {
        rest_.turned (index, v);
        if (index <= AmpTreble)      amp_->setParam (index, v);
        else if (index == AmpMaster) amp_->setParam (5, v);
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context& part)
        {
            amp_->process (left, right, m, part);
            for (int i = 0; i < m; ++i) { left[i] *= trim_; right[i] *= trim_; }
        });
    }
    int latencySamples() const noexcept override { return amp_->latencySamples(); }
    void hurry (bool on) noexcept override { amp_->hurry (on); }

private:
    std::unique_ptr<tkt::Processor> amp_;
    drive::Rest rest_;
    float trim_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeAmp (AmpKind k)
{
    using Old = tkt::AmpKind;
    const double trim = std::pow (10, (kDown + kTrims[static_cast<std::size_t> (k < AmpKind::Count ? k : AmpKind::Industrial)]) / 20);
    switch (k)
    {
        case AmpKind::AmericanClean: return std::make_unique<drive::AmpRig<drive::AmericanClean>> (trim);
        // Their circuits are in BritishCrunch.h and follow ngspice, but cost too much and click as a note dies. Until that is
        // solved Takatalvi's stand in for them.
        case AmpKind::BritishChime:  return std::make_unique<FromTakatalvi> (Old::Clean, trim);
        case AmpKind::Bass:          return std::make_unique<drive::AmpRig<drive::Bass>> (trim);
        case AmpKind::BritishCrunch: return std::make_unique<drive::AmpRig<drive::BritishCrunch>> (trim);
        case AmpKind::BritishLead:   return std::make_unique<FromTakatalvi> (Old::Crunch, trim);
        case AmpKind::Modern:        return std::make_unique<FromTakatalvi> (Old::Modern, trim);
        case AmpKind::Industrial:
        case AmpKind::Count:         break;
    }
    return std::make_unique<FromTakatalvi> (Old::Industrial, trim);
}

} // namespace poljin
