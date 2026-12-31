#include "Amps.h"
#include "AmpRig.h"
#include "AmericanClean.h"
#include "BritishCrunch.h"
#include "GainLaw.h"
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
    FromTakatalvi (tkt::AmpKind k, double trim, double half, const drive::GainLaw& law) : amp_ (tkt::makeGuitarAmp (k)), after_ (half), law_ (law), trim_ (static_cast<float> (trim)) { amp_->setParam (4, 0.5f); gain_.aim (0.5); }

    void prepare (double rate, int maxBlock) override { rest_.prepare (rate); after_.prepare (rate); gain_.prepare (rate); amp_->prepare (rate, maxBlock); reset(); }
    void reset() noexcept override { rest_.wake(); after_.clear(); gain_.snap(); grid_ = {}; turned_ = -1; turn (0); amp_->reset(); }
    void setParam (int index, float v) noexcept override
    {
        rest_.turned (index, v);
        if (index == AmpGain && v >= 0 && v <= 1) gain_.aim (v);
        if (index <= AmpTreble)      amp_->setParam (index, v);
        else if (index == AmpMaster) amp_->setParam (5, v);
        else if (index == AmpPresence || index == AmpSag) after_.set (index, v);
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context& part)
        {
            // What goes in and what comes out are turned together, in steps that don't depend on the blocks.
            for (int at = 0; at < m; )
            {
                std::array<float, tkt::tone::Grid::kStep> behind;
                const int n = std::min (m - at, static_cast<int> (behind.size()));
                for (int i = 0; i < n; ++i)
                {
                    gain_.next();
                    if (grid_()) turn (tkt::tone::Grid::kStep);
                    const auto by = static_cast<float> (into_.next());
                    left[at + i] *= by;
                    right[at + i] *= by;
                    behind[static_cast<std::size_t> (i)] = static_cast<float> (behind_.next());
                }
                tkt::Context here = part;
                if (part.clean != nullptr) here.clean = part.clean + at;
                here.beat += at * part.bpm / (60 * part.sampleRate);
                amp_->process (left + at, right + at, n, here);
                for (int i = 0; i < n; ++i)
                {
                    left[at + i] *= trim_;
                    right[at + i] *= trim_;
                    after_ (left[at + i], right[at + i]);
                    left[at + i] *= behind[static_cast<std::size_t> (i)];
                    right[at + i] *= behind[static_cast<std::size_t> (i)];
                }
                at += n;
            }
        });
    }
    int latencySamples() const noexcept override { return amp_->latencySamples(); }
    void hurry (bool on) noexcept override { amp_->hurry (on); }

private:
    void turn (int samples) noexcept
    {
        if (gain_.now() == turned_) return;
        turned_ = gain_.now();
        into_.go (drive::GainLaw::at (law_.into, turned_), samples);
        behind_.go (drive::GainLaw::at (law_.behind, turned_), samples);
    }

    std::unique_ptr<tkt::Processor> amp_;
    drive::Rest rest_;
    After after_;
    drive::GainLaw law_;
    tkt::drive::DriveGlide gain_;
    tkt::tone::Grid grid_;
    tkt::tone::Ramp into_, behind_;
    double turned_ = -1;
    float trim_;
};

/** For each amp, at Gain 0, 1/8, 2/8 ... 1. Clean and Bass were nothing but a volume of 36 dB and more; Chime was clean only under a
    hundredth of its range; Industrial was driven so hard already that its Gain did nothing. Now each goes from clean, or as good as that, to all it has,
    and on recorded guitar of -18 dBFS rms it comes 7 LU softer at 0 than in the middle, and 5 LU louder at 1 (Clean, Bass) or 2 LU (the others).
    Chime's control has little left to give above the middle, and there its grids begin to click at the jack as a low note dies, so it stops at
    three quarters, where it has 98 % of its distortion.
    `into` was chosen by the distortion of single notes and `behind` measured by tools/reference/AmpGains.cpp. PERMANENT from the first release. */
const drive::GainLaw& lawOf (AmpKind k) noexcept
{
    static constexpr std::array<drive::GainLaw, kNumAmps> laws { {
        /* American Clean */ { { -10.5, -6.6, -4.0, -1.8, 0, 1.94, 3.52, 4.86, 6.03 }, { 10.1, 6.5, 4, 1.8, 0, -3.1, -5.9, -8.4, -10.1 } },
        /* British Chime  */ { { -38.4, -30.5, -23.1, -14.9, 0, 0.35, 0.7, 2.0, 3.5 }, { 5, 0.8, -1.1, -1, 0, 0.5, 0.9, 1.4, 1.7 } },
        /* British Crunch */ { { -22.0, -16.5, -11.0, -5.5, 0, 1.94, 3.52, 4.86, 6.03 }, { 6.5, 3.5, 1.4, 0.2, 0, 0, 0.1, 0.2, 0.4 } },
        /* British Lead   */ { {}, {} },
        /* Modern         */ { { -14.0, -9.5, -5.5, -2.5, 0, 0, 0, 0, 0 }, { -2.6, -3.2, -2.8, -1.5, 0, 0.7, 1.4, 2, 2.4 } },
        /* Industrial     */ { { -32.0, -25.0, -17.5, -8.5, 0, 0, 0, 0, 0 }, { 5, 1.5, 0.1, -0.2, 0, 0.5, 1, 1.5, 2 } },
        /* Bass           */ { { -10.5, -6.6, -4.0, -1.8, 0, 1.94, 3.52, 4.86, 6.03 }, { 10.2, 6.5, 4.1, 1.8, 0, -3, -4.7, -5.3, -5.3 } },
    } };
    return laws[static_cast<std::size_t> (k < AmpKind::Count ? k : AmpKind::Industrial)];
}

} // namespace

std::unique_ptr<tkt::Processor> makeAmp (AmpKind k)
{
    using Old = tkt::AmpKind;
    const double trim = std::pow (10, (kDown + kTrims[static_cast<std::size_t> (k < AmpKind::Count ? k : AmpKind::Industrial)]) / 20);
    switch (k)
    {
        case AmpKind::AmericanClean: return std::make_unique<drive::AmpRig<drive::AmericanClean>> (trim, lawOf (k));
        case AmpKind::BritishChime:  return std::make_unique<drive::AmpRig<drive::BritishChime>> (trim, lawOf (k));
        case AmpKind::Bass:          return std::make_unique<drive::AmpRig<drive::Bass>> (trim, lawOf (k));
        case AmpKind::BritishCrunch: return std::make_unique<drive::AmpRig<drive::BritishCrunch>> (trim, lawOf (k));
        // Its circuit is in BritishCrunch.h and follows ngspice. There too each wave has a corner that the search for clicks
        // finds, some hundred times in the first second of a loud note. With the softer grids of British Chime some hundred are left:
        // the cathode follower lets go, and the hot gain behind it makes that steep. It folds down -38 dB of false tones besides. Until that is better Takatalvi's stands in.
        // Tried without gain, clicks on a dying 110 Hz at Gain 0.5, 126 as it is: a transformer that cuts at 11 kHz 133, the softer grids 105,
        // those and 0.22 to 1 nF across the clipper's plate 100 to 111. The edge is made in the second triode and its follower.
        case AmpKind::BritishLead:   return std::make_unique<FromTakatalvi> (Old::Crunch, trim, 0.023, lawOf (k));
        case AmpKind::Modern:        return std::make_unique<FromTakatalvi> (Old::Modern, trim, 0.029, lawOf (k));
        case AmpKind::Industrial:
        case AmpKind::Count:         break;
    }
    return std::make_unique<FromTakatalvi> (Old::Industrial, trim, 0.0296, lawOf (k));
}

} // namespace poljin
