// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Pakkanen.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** Overdrive that leaves the lows alone: only what lies over a corner is driven, and the untouched sound is added
    back underneath. In front of an amp that means less mud, more middle and a tighter low string.
    "Tight" is that. "Bite" is a treble booster: a higher corner, no untouched sound, and soft clipping that is
    uneven, so that the two halves of the wave differ and even harmonics come in. */
class Pakkanen final : public DrivePedal<4, 2>
{
    enum { Drive, Tone, Tight, Level };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Pakkanen&> (other); return true; }

    Pakkanen() noexcept : DrivePedal (PedalType::Pakkanen, Level, 15) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        loud_.prepare (rate_);
        match_.prepare (rate_);
        fine_.prepare (rate_);
        air_.set (12000, fine_.rate());
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        loud_.reset();
        match_.reset();
        fine_.clear();
        corner_.clear(); top_.clear(); air_.clear(); clip_.clear(); cut_.clear();
        tune (0);
    }
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            loud_ (x);
            corner_.k = cornerK_.next();
            top_.k = topK_.next();
            const D2 gain (gain_.next()), bias (bias_.next()), rest (rest_.next()), clean (clean_.next()), out (out_.next());
            D2 y = fine_ (x, [&] (D2 s)
            {
                const D2 c = clip_ (corner_.high (s) * gain + bias) - rest;
                return air_.low (top_.low (c * out + s * clean));
            });
            y = cut_ (y);
            if (! loud_.resting()) match_ (x, y);
            y = y * D2 (level() * even_.next());
            give (y, l[i], r[i]);
        }
    }

private:
    void tune (int samples) noexcept
    {
        const double loud = loud_.level(), bite = knob (kMode);
        if (samples == 0 || turned (Drive, Tone, Tight, kMode))
        {
            const double fs = fine_.rate(), drive = knob (Drive), tight = knob (Tight);
            const auto pole = [fs] (double hz) { return 1.0 - std::exp (-2.0 * kPi * hz / fs); };
            const auto mix = [bite] (double a, double b) { return a + (b - a) * bite; };
            gain_.go (fromDb (mix (38 + 22 * drive, 44 + 20 * drive)), samples);
            cornerK_.go (pole (between (between (400, 1060, tight), between (900, 5300, tight), bite)), samples); // 720 Hz and 2.6 kHz at the default
            topK_.go (pole (between (mix (1500, 2500), mix (8000, 14000), knob (Tone))), samples);
            cut_.go (highPass (between (60, 360, tight), 0.7, rate_), samples);
            const double bias = 0.5 * bite;
            bias_.go (bias, samples);
            rest_.go (bias / std::sqrt (1 + bias * bias), samples);
            mark();
        }
        // Clipping has one loudness. It gets the loudness of the playing, and the untouched sound has that already.
        out_.go (loud * between (1.4, 1.4, bite), samples);
        clean_.go (1 - bite, samples);
        even_.go (match_.gain(), samples);
    }

    DriveLoudness loud_;
    DriveMatch match_;
    DriveFine fine_;
    Pole corner_, top_, air_;
    Clip clip_;
    Biquad cut_;
    Ramp gain_, cornerK_, topK_, bias_, rest_, clean_, out_, even_;
    double rate_ = 48000;
};

} // namespace

std::unique_ptr<Processor> makePakkanen() { return std::make_unique<Pakkanen>(); }

} // namespace tkt
