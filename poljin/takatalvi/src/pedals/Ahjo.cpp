// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Ahjo.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** High-gain distortion in two uneven stages. The lows are thinned out ahead of the clipping, where they would only
    chop up everything over them, and the lowest octave goes round it, a little warm. Every stroke keeps its
    front, and dies away by a quarter of what the string does.
    "Forge" ends like a loudspeaker, so that it also works without an amp. "Saw" is flat until it has clipped and
    has its strong equaliser after that: the same peaks ahead of the clipping would hardly be heard. */
class Ahjo final : public DrivePedal<5, 2>
{
    enum { Gain, Low, Mid, High, Level };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Ahjo&> (other); return true; }

    Ahjo() noexcept : DrivePedal (PedalType::Ahjo, Level) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        loud_.prepare (rate_);
        match_.prepare (rate_);
        fine_.prepare (rate_);
        front_.prepare (rate_);
        touch_.set (0.0010, 0.070, rate_);
        bottomLevel_.set (0.010, 0.120, rate_);
        bottomA_.c = bottomB_.c = lowPass (95, 0.7, rate_);
        steady_.set (300, rate_); // a gain that trembled with a high note would make false tones
        const double fs = fine_.rate();
        smooth_.set (6000, fs);
        couple_.set (100, fs);
        top_.set (4500, fs);
        dull_.set (9000, fs);
        sink_.set (0.0020, 0.040, fs);
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        loud_.reset(); match_.reset(); fine_.clear(); front_.clear(); touch_.clear(); bottomLevel_.clear(); sink_.clear();
        for (auto* b : { &bottomA_, &bottomB_, &tight_, &push_, &one_, &two_, &three_, &four_, &end1_, &end2_ }) b->clear();
        for (auto* p : { &smooth_, &couple_, &top_, &dull_, &steady_ }) p->clear();
        clip1_.clear(); clip2_.clear();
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

            const D2 loud (loudness_.next());
            const D2 t = min (touch_ (size) / loud, D2 (4));
            const D2 front = max (front_ (size, 1.45), D2 (1)), swing = steady_.low (root (root (t)) * front * front);

            D2 bottom = bottomB_ (bottomA_ (x));
            const D2 over = bottomLevel_ (abs (bottom)) / loud;
            bottom = bottom / root (root (D2 (1.0) + over * over * D2 (9)));

            const D2 gain1 (gain1_.next()), gain2 (gain2_.next());
            D2 y = fine_ (push_ (tight_ (x)), [&] (D2 s)
            {
                s = smooth_.low (s) * gain1;
                // Uneven, because the louder the note, the further the working point is pushed off the middle.
                const D2 off = D2 (0.25) * sink_ (abs (s));
                s = clip1_ (s + off);
                return dull_.low (clip2_ (top_.low (couple_.high (s)) * gain2));
            });
            y = four_ (three_ (two_ (one_ (y)))) * swing * loud * D2 (trim_.next()) + bottom * D2 (bottom_.next());
            y = end2_ (end1_ (y));
            if (! loud_.resting()) match_ (x, y);
            give (y * D2 (even_.next() * level()), l[i], r[i]);
        }
    }

private:
    static Coefs mix (const Coefs& a, const Coefs& b, double k) noexcept
    {
        return { a.b0 + (b.b0 - a.b0) * k, a.b1 + (b.b1 - a.b1) * k, a.b2 + (b.b2 - a.b2) * k, a.a1 + (b.a1 - a.a1) * k, a.a2 + (b.a2 - a.a2) * k };
    }
    void tune (int samples) noexcept
    {
        const bool all = samples == 0;
        const double saw = knob (kMode), fs = rate_;
        if (all || turned (Gain, kMode))
        {
            const double g = knob (Gain);
            gain1_.go (fromDb (22 + 28 * g * (2 - g) + 4 * saw), samples);
            gain2_.go (fromDb (9 + 2 * g), samples);
        }
        if (all || turned (kMode))
        {
            tight_.go (highPass (110 + 40 * saw, 0.7, fs), samples);
            push_.go (highShelf (700, 15 - 3 * saw, fs), samples);
            trim_.go (fromDb (-2.5 - 7 * saw), samples); // about what the equaliser adds
            end1_.go (matchedLowPass (6200 + 1200 * saw, 1.0, fs), samples);
            end2_.go (matchedLowPass (7000 + 1300 * saw, 0.6, fs), samples);
        }
        if (all || turned (Low, kMode))
        {
            one_.go (mix (lowShelf (170, 1 + around (Low, 10), fs), bell (87, 15 + around (Low, 10), 1.1, fs), saw), samples);
            bottom_.go (fromDb (around (Low, 10)) * (0.45 - 0.05 * saw), samples);
        }
        if (all || turned (Mid, kMode))
        {
            two_.go (mix (bell (480, around (Mid, 10), 0.7, fs), bell (960, 9 + around (Mid, 7), 1.6, fs), saw), samples);
            three_.go (mix (matchedBell (2600, 4, 1.0, fs), matchedBell (1300, 9 + around (Mid, 7), 1.6, fs), saw), samples);
        }
        if (all || turned (High, kMode)) four_.go (highShelf (1800, 4 + around (High, 10), fs), samples);
        if (all || turned (Gain, Low, Mid, High, kMode)) mark();
        loudness_.go (loud_.level(), samples);
        even_.go (match_.gain(), samples);
    }

    DriveLoudness loud_;
    DriveMatch match_;
    DriveFine fine_;
    Front front_;
    Follower touch_, bottomLevel_, sink_;
    Biquad bottomA_, bottomB_, tight_, push_, one_, two_, three_, four_, end1_, end2_;
    Pole smooth_, couple_, top_, dull_, steady_;
    Clip clip1_, clip2_;
    Ramp gain1_, gain2_, bottom_, trim_, loudness_, even_;
    double rate_ = 48000;
};

} // namespace

std::unique_ptr<Processor> makeAhjo() { return std::make_unique<Ahjo>(); }

} // namespace tkt
