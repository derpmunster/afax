// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Halla.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** Fuzz with a starving battery. A loud stroke drags the first transistor's working point after it, so that only
    the tips of the wave get through and its two halves differ; the working point comes back more slowly than
    the string dies, and the note tears. Under a level that depends on how loud the playing is, the transistors
    shut altogether: a dying note chokes instead of fading, and rests are silent. */
class Halla final : public DrivePedal<5>
{
    enum { Fuzz, Tear, Body, Tone, Level };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Halla&> (other); return true; }

    Halla() noexcept : DrivePedal (PedalType::Halla, Level) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        loud_.prepare (rate_);
        match_.prepare (rate_);
        fine_.prepare (rate_);
        front_.prepare (rate_);
        steady_.set (300, rate_);
        forget_ = std::exp (-Grid::kStep / (6.0 * rate_));
        const double fs = fine_.rate();
        smooth_.set (5000, fs);
        sink_.set (0.0015, 0.110, fs);
        couple_.set (60, fs);
        top_.set (4000, fs);
        dull_.set (9000, fs);
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        loud_.reset(); match_.reset(); fine_.clear(); front_.clear(); sink_.clear();
        for (auto* b : { &cut_, &fat_, &scoop_, &tilt_, &end_ }) b->clear();
        for (auto* p : { &steady_, &smooth_, &couple_, &top_, &dull_ }) p->clear();
        clip1_.clear(); clip2_.clear();
        loudest_ = 0;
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
            const D2 front = steady_.low (max (front_ (size, 1.35), D2 (1)));

            const D2 gain (gain_.next()), shut (shut_.next()), starve (starve_.next());
            D2 y = fine_ (cut_ (x), [&] (D2 s)
            {
                s = smooth_.low (s) * gain;
                const D2 square = s * s, open = square / (square + shut);
                s = s * open * open;
                const D2 sink = sink_ (abs (s)) * starve;
                s = top_.low (couple_.high (clip1_ (s - sink) + settled (sink)));
                return dull_.low (clip2_ (s * D2 (3.5)));
            });
            y = end_ (tilt_ (scoop_ (fat_ (y)))) * front * D2 (loudness_.next());
            if (! loud_.resting()) match_ (x, y);
            give (y * D2 (even_.next() * level()), l[i], r[i]);
        }
    }

private:
    void tune (int samples) noexcept
    {
        const bool all = samples == 0;
        const double loud = loud_.level(), tear = knob (Tear);
        if (all || turned (Fuzz)) drive_ = fromDb (24 + 26 * knob (Fuzz));
        gain_.go (drive_, samples);
        // Shut at 34 dB under the playing without a tear, and at 10 dB with all of it.
        // That level comes down over seconds, slower than any string, so that long notes choke too.
        loudest_ = std::max (loud, loudest_ * forget_);
        const double shut = drive_ * loudest_ * fromDb (-34 + 24 * tear);
        shut_.go (shut * shut + 1.0e-12, samples);
        starve_.go (0.9 * tear, samples);
        if (all || turned (Body))
        {
            cut_.go (highPass (between (220, 50, knob (Body)), 0.7, rate_), samples);
            fat_.go (lowShelf (180, around (Body, 8), rate_), samples);
            scoop_.go (bell (750, -4 - around (Body, 3), 0.8, rate_), samples);
        }
        if (all || turned (Tone))
        {
            tilt_.go (highShelf (1200, 6 + around (Tone, 9), rate_), samples);
            end_.go (matchedLowPass (between (3200, 9500, knob (Tone)), 0.8, rate_), samples);
        }
        if (all || turned (Fuzz, Body, Tone)) mark();
        loudness_.go (1.2 * loud, samples);
        even_.go (match_.gain(), samples);
    }

    DriveLoudness loud_;
    DriveMatch match_;
    DriveFine fine_;
    Front front_;
    Follower sink_;
    Biquad cut_, fat_, scoop_, tilt_, end_;
    Pole steady_, smooth_, couple_, top_, dull_;
    Clip clip1_, clip2_;
    Ramp gain_, shut_, starve_, loudness_, even_;
    double rate_ = 48000, drive_ = 1, loudest_ = 0, forget_ = 1;
};

} // namespace

std::unique_ptr<Processor> makeHalla() { return std::make_unique<Halla>(); }

} // namespace tkt
