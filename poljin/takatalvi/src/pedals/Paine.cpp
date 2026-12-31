// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Paine.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** Compressor. It measures how far the playing swings around its own loudness, not around a fixed level, so it
    squeezes as much before the amp as after it. The squeezed sound is brought back to the loudness of the
    untouched one and the two are blended. Nothing delays or filters either, so they add without holes. */
class Paine final : public DrivePedal<5>
{
    enum { Squeeze, Attack, Release, Blend, Level };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Paine&> (other); return true; }

    Paine() noexcept : DrivePedal (PedalType::Paine, Level) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        loud_.prepare (rate_);
        ceiling_.prepare (rate_);
        fall_ = std::exp (-1.0 / (0.030 * rate_));
        match_.prepare (rate_);
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        loud_.reset();
        ceiling_.reset();
        peak_ = down_ = 0;
        match_.reset();
        tune (0);
    }
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), size = abs (x);
            loud_ (x);

            // The peak falls so slowly that the swing of the lowest string does not show in the gain.
            peak_ = std::max (std::max (size.left(), size.right()), peak_ * fall_);
            const double over = kDb * std::log (peak_ + 1.0e-9) - floor_.next();
            const double bent = over <= -kKnee ? 0 : over >= kKnee ? over : (over + kKnee) * (over + kKnee) / (4 * kKnee);
            const double want = slope_.next() * bent, makeup = makeup_.next();
            down_ += (want - down_) * (want > down_ ? attack_ : release_);
            const double gain = std::exp ((guess_.next() - down_) / kDb);
            const D2 squeezed = x * D2 (ceiling_ (std::max (size.left(), size.right()), gain * makeup, 1.4));

            // Both have to be equally loud before they are blended.
            if (! loud_.resting()) match_ (x, squeezed * D2 (1 / makeup));
            const D2 y = (x + (squeezed - x) * D2 (knob (Blend))) * D2 (level());
            give (y, l[i], r[i]);
        }
    }

private:
    static constexpr double kDb = 8.685889638065035, kKnee = 5; ///< dB per natural logarithm, and half the knee's width

    void tune (int samples) noexcept
    {
        const double s = knob (Squeeze);
        slope_.go (0.95 * (1 - std::pow (1 - s, 2.5)), samples); // 1:1 to 20:1, 4.6:1 in the middle
        floor_.go (kDb * std::log (loud_.level()) + 4 - 40 * s, samples);
        guess_.go (30 * s * s, samples); // dB, about what the squeezing takes away
        attack_ = perSample (0.0008 * std::pow (100.0, knob (Attack)), rate_); // 0.8 to 80 ms, 5 at the default
        release_ = perSample (0.020 * std::pow (30.0, knob (Release)), rate_); // 20 to 600 ms, 78 at the default
        makeup_.go (match_.gain(), samples);
    }

    DriveLoudness loud_;
    DriveCeiling ceiling_;
    DriveMatch match_;
    Ramp slope_, floor_, guess_, makeup_;
    double rate_ = 48000, fall_ = 1, attack_ = 1, release_ = 1;
    double peak_ = 0, down_ = 0;
};

} // namespace

std::unique_ptr<Processor> makePaine() { return std::make_unique<Paine>(); }

} // namespace tkt
