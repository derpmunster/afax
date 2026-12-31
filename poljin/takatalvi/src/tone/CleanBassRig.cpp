// Copied from github.com/derpmunster/takatalvi, core/src/tone/CleanBassRig.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Kinds.h"
#include "Rig.h"
#include "StringGate.h"

namespace tkt::tone {

namespace {

/** The bottom as in the driven rig: split off at 130 Hz and held even. What lies over it stays open, with room
    above the hardest stroke, the string's own brightness and a wider speaker. Drive takes the room away. */
class CleanBassRig
{
public:
    static constexpr std::array<double, 4> kDefaults { 0.6, 0.5, 0.5, 0.5 };

    void prepare (double rate, double fs)
    {
        fs_ = fs;
        gate_.prepare (rate);
        low_.low (kSplitHz, fs);
        high_.high (kSplitHz, fs);
        level_.set (0.012, 0.110, fs);
        air_.c = highShelf (900, 20, fs);
        even_.set (0.004, 0.120, fs);
        couple_.set (40, fs);
        body_.c = bell (450, -5, 0.6, fs);
        string_.c = bell (2600, 6, 0.7, fs);
        clear();
    }
    void clear() noexcept
    {
        gate_.reset();
        low_.clear(); high_.clear(); level_.clear(); even_.clear(); couple_.clear(); warm_.clear();
        for (auto* b : { &air_, &body_, &string_, &end1_, &end2_ }) b->clear();
    }
    void hurry (bool on) noexcept { for (auto* f : { &level_, &even_ }) f->hurry (on); }
    void tune (Knobs<4>& k, int samples) noexcept
    {
        if (k.turned (Drive))
        {
            const double d = k.now (Drive), gain = fromDb (-6 + 34 * d * d);
            gain_.go (gain, samples);
            keep_.go (keepLevel (gain, 0.06), samples);
        }
        if (k.turned (LowLevel)) lowGain_.go (12.0 * fromDb (k.around (LowLevel, 12)), samples);
        if (k.turned (HighLevel)) highGain_.go (5.3 * fromDb (k.around (HighLevel, 12)), samples);
        if (k.turned (Tone))
        {
            const double end = 7000 * std::exp2 (k.around (Tone, 0.8));
            end1_.go (lowPass (end, 0.9, fs_), samples);
            end2_.go (lowPass (end * 1.2, 0.6, fs_), samples);
        }
    }
    double open (float clean) noexcept { return gate_ (clean); }
    D2 step (D2 in) noexcept
    {
        // The bottom. Its compressor is slow next to the string's swing, so that it doesn't bend the wave.
        const D2 deep = low_ (in);
        const D2 over = level_ (abs (deep)) * D2 (1 / 0.012);
        const D2 low = deep / root (D2 (1.0) + over * over);

        D2 x = air_ (high_ (in));
        const D2 loud = even_ (abs (x)) * D2 (1 / 0.03);
        x = x / root (root (D2 (1.0) + loud * loud));
        x = couple_.high (lopsided (warm_ (x * D2 (gain_.next())), 0.12)) * D2 (keep_.next());
        x = end2_ (end1_ (string_ (body_ (x))));

        return low * D2 (lowGain_.next()) + x * D2 (highGain_.next());
    }

private:
    enum { Drive, LowLevel, HighLevel, Tone };
    static constexpr double kSplitHz = 130;

    double fs_ = 192000;
    StringGate gate_;
    Crossing low_, high_;
    Biquad air_, body_, string_, end1_, end2_;
    Pole couple_;
    Clip warm_;
    Follower level_, even_;
    Ramp gain_, keep_, lowGain_, highGain_;
};

} // namespace

std::unique_ptr<Processor> makeCleanBassRig() { return std::make_unique<Rig<CleanBassRig>>(); }

} // namespace tkt::tone
