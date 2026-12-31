#include "Amps.h"
#include "AmpRig.h"
#include "AmericanClean.h"
#include "BritishCrunch.h"
#include "Rest.h"
#include <pedals/DriveTools.h>
#include <tkt/Models.h>
#include <cmath>
#include <utility>

namespace poljin {

const std::array<AmpInfo, kNumAmps>& ampTable() noexcept
{
    static constexpr std::array<AmpInfo, kNumAmps> table { {
        { "American Clean", true }, { "British Chime", true }, { "British Crunch", true }, { "British Lead", false },
        { "Modern", true }, { "Industrial", true }, { "Bass", true },
    } };
    return table;
}

namespace {

/** And all of them down by this much: a guitar at -18 dBFS rms, which the input step aims for, comes out near -13 LUFS. */
constexpr double kDown = -6;
/** In dB, for each amp: what makes all of them equally loud with every knob in the middle, into the 2x12 open, as the mean
    of twelve recorded guitar parts of -18 dBFS rms each. The clean ones leave the peaks as they are, so they gain on the others
    where a part has high ones, and stand up to half a dB lower for that. The test is in DriveTests.cpp. */
constexpr std::array<double, kNumAmps> kTrims { -1.1, -0.3, -0.4, 1.0, -1.9, 4.5, -8.4 };

/** Presence and Sag behind an amp that has none of its own. In the middle both change nothing, to the last bit: what they add
    is then 0 times something. Presence is a shelf from 2 kHz up, 6 dB either way. Sag takes up to 5 dB away from what is
    loud, in about a tenth of a second, and gives it back in a fifth of a second; under the middle it gives a little more instead, against the
    giving way that is in the amp. */
class After
{
public:
    /** `half`: the power at which half of the giving way is there, about the loudness that the amp comes with. */
    explicit After (double half) noexcept : half_ (half) {}
    void prepare (double rate) noexcept
    {
        for (auto* k : { &presence_, &sag_ }) k->prepare (rate);
        corner_ = tkt::tone::perSample (1 / (2 * tkt::tone::kPi * 2000), rate);
        down_ = tkt::tone::perSample (0.08, rate);
        back_ = tkt::tone::perSample (0.2, rate);
        clear();
    }
    void clear() noexcept { for (auto* k : { &presence_, &sag_ }) k->snap(); low_ = {}; load_ = 0; }
    void set (int index, float v) noexcept
    {
        if (! (v >= 0 && v <= 1)) return;
        (index == AmpPresence ? presence_ : sag_).aim (2.0 * v - 1);
    }
    void operator() (float& l, float& r) noexcept
    {
        const double bright = presence_.next(), gives = sag_.next();
        const double lift = bright == 0 ? 0 : std::pow (2.0, bright) - 1;
        const std::array<double, 2> x { l, r };
        std::array<double, 2> y {};
        double loudest = 0;
        for (std::size_t i = 0; i < 2; ++i)
        {
            low_[i] += (x[i] - low_[i]) * corner_;
            y[i] = x[i] + lift * (x[i] - low_[i]);
            loudest = std::max (loudest, x[i] * x[i]);
        }
        load_ += (loudest - load_) * (loudest > load_ ? down_ : back_);
        const double gain = 1 - gives * (gives > 0 ? 0.55 : 0.25) * load_ / (load_ + half_);
        l = static_cast<float> (y[0] * gain);
        r = static_cast<float> (y[1] * gain);
    }

private:
    tkt::drive::DriveGlide presence_, sag_;
    std::array<double, 2> low_ {};
    double half_, corner_ = 1, down_ = 1, back_ = 1, load_ = 0;
};

/** One of Takatalvi's, with Poljin's knobs. Its Tight stays in the middle. */
class FromTakatalvi final : public tkt::Processor
{
public:
    FromTakatalvi (tkt::AmpKind k, double trim, double half) : amp_ (tkt::makeGuitarAmp (k)), after_ (half), trim_ (static_cast<float> (trim)) { amp_->setParam (4, 0.5f); }

    void prepare (double rate, int maxBlock) override { rest_.prepare (rate); after_.prepare (rate); amp_->prepare (rate, maxBlock); }
    void reset() noexcept override { rest_.wake(); after_.clear(); amp_->reset(); }
    void setParam (int index, float v) noexcept override
    {
        rest_.turned (index, v);
        if (index <= AmpTreble)      amp_->setParam (index, v);
        else if (index == AmpMaster) amp_->setParam (5, v);
        else if (index == AmpPresence || index == AmpSag) after_.set (index, v);
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context& part)
        {
            amp_->process (left, right, m, part);
            for (int i = 0; i < m; ++i) { left[i] *= trim_; right[i] *= trim_; after_ (left[i], right[i]); }
        });
    }
    int latencySamples() const noexcept override { return amp_->latencySamples(); }
    void hurry (bool on) noexcept override { amp_->hurry (on); }

private:
    std::unique_ptr<tkt::Processor> amp_;
    drive::Rest rest_;
    After after_;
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
        case AmpKind::BritishChime:  return std::make_unique<drive::AmpRig<drive::BritishChime>> (trim);
        case AmpKind::Bass:          return std::make_unique<drive::AmpRig<drive::Bass>> (trim);
        case AmpKind::BritishCrunch: return std::make_unique<drive::AmpRig<drive::BritishCrunch>> (trim);
        // Its circuit is in BritishCrunch.h and follows ngspice. There too each wave has a corner that the search for clicks
        // finds, some hundred times in the first second of a loud note. With the softer grids of British Chime some hundred are left:
        // the cathode follower lets go, and the hot gain behind it makes that steep. It folds down -38 dB of false tones besides. Until that is better Takatalvi's stands in.
        case AmpKind::BritishLead:   return std::make_unique<FromTakatalvi> (Old::Crunch, trim, 0.023);
        case AmpKind::Modern:        return std::make_unique<FromTakatalvi> (Old::Modern, trim, 0.029);
        case AmpKind::Industrial:
        case AmpKind::Count:         break;
    }
    return std::make_unique<FromTakatalvi> (Old::Industrial, trim, 0.0296);
}

} // namespace poljin
