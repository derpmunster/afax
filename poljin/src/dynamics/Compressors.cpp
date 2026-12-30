// Two stores of reduction that leak at their own speeds, their memory and the late bite are ideas from ÄfÄX's
// src/dsp/ClassicCompressors.h. Knobs and level matching are Takatalvi's (pedals/DriveTools.h).
#include "Dynamics.h"
#include "pedals/DriveTools.h"

namespace poljin {
using namespace tkt::drive;

namespace {

/** One class of compressor. Levels are in dB, of the peaks. */
struct Kind
{
    double top, reach;                 ///< Squeeze moves the threshold down from `top` by up to `reach`
    double ratio, knee;                ///< and half the knee's width
    double attack, attackSpan;         ///< seconds with the knob at 0, and how many times longer at 1
    double release, releaseSpan;
    double fall;                       ///< seconds for which the detector holds a peak
    double slowShare, slowMost, slow;  ///< the second store: its part of each attack, of the whole, and its seconds
    double bite, settle;               ///< the first bite goes too far by this part, and lets go in so many seconds
    double bend, bendMore, uneven;     ///< odd harmonics, how they grow with each dB of reduction, and even ones
    double dark;                       ///< Hz where the highs fall off, 0 for nowhere
    double trust;                      ///< dB that a stroke may be ahead of the reduction before the makeup waits for it, 0 for any
    double usual, share;               ///< the peaks of a guitar at the usual level, and how much of their loss is given back
};

// Published figures of each class, as far as they are remembered here, are in the tests.
constexpr Kind country { -8, 25, 12, 4,  0.002, 20,  0.150, 20,  0.012,  0, 0, 1,        0.24, 0.140,  0.5, 0, 0,         7500, 0, -11.85, 1 };
constexpr Kind opto    { -8, 30, 4, 7,   0.003, 20,  0.028, 6,   0.008,  0.06, 0.5, 0.6, 0, 0.1,       0.25, 0, 0.012,    0, 10, -13.7, 1 };
constexpr Kind fet     { -8, 22, 12, 2,  0.00002, 40, 0.050, 22, 0.002,  0.08, 0.15, 0.6, 0, 0.1,       0.35, 0.03, 0.03,  0, 0, -11.36, 1 };

/** A compressor with a fixed threshold. The sound has nothing in its way but a gain and a soft bend, so the untouched one
    can be blended in without holes. */
class Classic final : public DrivePedal<5>
{
    enum { Squeeze, Attack, Release, Blend, Level };

public:
    explicit Classic (const Kind& k) noexcept : DrivePedal (tkt::PedalType::Paine, Level), k_ (&k) {}
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Classic&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        fall_ = std::exp (-1 / (k_->fall * rate_));
        settle_ = perSample (k_->settle, rate_);
        lately_ = perSample (4.0 / Grid::kStep, rate_);
        long_ = perSample (10.0 / Grid::kStep, rate_);
        block_ = perSample (0.030, rate_);
        ease_ = perSample (0.000025, rate_);
        wait_ = perSample (0.000012, rate_);
        dark_ = k_->dark > 0 ? 1 - std::exp (-2 * kPi * k_->dark / rate_) : 1;
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        peak_ = late_ = steady_ = quick_ = slow_ = down_ = memory_ = held_ = 0;
        dull_ = offset_ = D2 (0.0);
        tune (0);
        gain_ = makeup_.now;
    }
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), size = abs (x);
            const double floor = floor_.next(), least = least_.next();
            double makeup = makeup_.next();
            peak_ = std::max (std::max (size.left(), size.right()), peak_ * fall_);

            double want = 0;
            if (peak_ > least)
            {
                const double over = kDb * std::log (peak_) - floor, knee = k_->knee;
                want = slope() * (over <= -knee ? 0 : over >= knee ? over : (over + knee) * (over + knee) / (4 * knee));
            }
            if (k_->bite > 0) // the first bite is too deep, and then the note swells
            {
                late_ += (want - late_) * attack_;
                steady_ += (late_ - steady_) * settle_;
                want += k_->bite * std::max (0.0, late_ - steady_);
            }
            quick_ -= quick_ * release_;
            slow_ -= slow_ * slowRelease_;
            const double left = quick_ + slow_;
            const double now = want > down_ ? down_ + (want - down_) * attack_ : std::max (want, left);
            if (const double fill = now - left; fill > 0)
            {
                const double into = std::min (fill, std::max (0.0, std::min (k_->slowShare * fill, k_->slowMost * now - slow_)));
                slow_ += into;
                quick_ += fill - into;
            }
            down_ = now > 1.0e-4 ? now : 0; // a hundred-thousandth: nobody hears it end
            if (down_ == 0) quick_ = slow_ = 0;

            if (k_->trust > 0)
            {
                // Makeup is for what the cell has taken away. A loud stroke after a rest meets a cell that is still dark, and with all
                // the makeup on top it would jump out. So that waits, as much of it as the cell is behind, and comes as the cell grips.
                double behind = want - down_ - k_->trust;
                behind = behind > 0 ? std::min (behind, kDb * std::log (std::max (1.0, makeup))) : 0;
                held_ += (behind - held_) * (behind > held_ ? wait_ : attack_);
                if (held_ > 1.0e-5) makeup *= std::exp (-held_ / kDb); else held_ = 0;
            }
            gain_ += (makeup * (down_ > 0 ? std::exp (-down_ / kDb) : 1) - gain_) * ease_; // a gain that jumps from one sample to the next is a tick
            const double gain = gain_;
            const D2 u = x * D2 (gain), b (k_->bend + k_->bendMore * down_), v = u * b;
            D2 y = u / root (D2 (1) + v * v);
            if (k_->uneven > 0)
            {
                const D2 uu = u * u, e = uu / (D2 (1) + uu) * D2 (k_->uneven);
                offset_ = offset_ + (e - offset_) * D2 (block_);
                y = y + e - offset_;
            }
            if (k_->dark > 0) y = dull_ = dull_ + (y - dull_) * D2 (dark_);
            give ((x + (y - x) * D2 (knob (Blend))) * D2 (level()), l[i], r[i]);
        }
    }

private:
    static constexpr double kDb = 8.685889638065035; ///< dB per natural logarithm

    double slope() const noexcept { return 1 - 1 / k_->ratio; }

    void tune (int samples) noexcept
    {
        // An opto cell that has worked hard for seconds takes longer to go dark.
        const double heavy = std::min (1.0, down_ / 10);
        memory_ += (heavy - memory_) * (heavy > memory_ ? lately_ : long_);
        if (memory_ < 1.0e-6) memory_ = 0;
        const double longer = std::pow (k_->releaseSpan, knob (Release));
        slowRelease_ = perSample (k_->slow * std::sqrt (longer) * std::pow (6.0, memory_), rate_);
        if (samples > 0 && ! turned (Squeeze, Attack, Release)) return;
        attack_ = perSample (k_->attack * std::pow (k_->attackSpan, knob (Attack)), rate_);
        release_ = perSample (k_->release * longer, rate_);
        const double floor = k_->top - k_->reach * knob (Squeeze), over = std::max (0.0, k_->usual - floor);
        floor_.go (floor, samples);
        least_.go (fromDb (floor - k_->knee), samples);
        makeup_.go (fromDb (k_->share * slope() * over), samples);
        mark();
    }

    const Kind* k_;
    double rate_ = 48000, fall_ = 0, settle_ = 1, lately_ = 1, long_ = 1, block_ = 1, dark_ = 1, ease_ = 1, wait_ = 1;
    double attack_ = 1, release_ = 1, slowRelease_ = 1;
    Ramp floor_, least_, makeup_;
    double peak_ = 0, late_ = 0, steady_ = 0, quick_ = 0, slow_ = 0, down_ = 0, memory_ = 0, held_ = 0, gain_ = 1;
    D2 dull_, offset_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeCountrySquash() { return std::make_unique<Classic> (country); }
std::unique_ptr<tkt::Processor> makeStudioOpto() { return std::make_unique<Classic> (opto); }
std::unique_ptr<tkt::Processor> makeStudioFet() { return std::make_unique<Classic> (fet); }

} // namespace poljin
