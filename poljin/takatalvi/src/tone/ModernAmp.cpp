// Copied from github.com/derpmunster/takatalvi, core/src/tone/ModernAmp.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Kinds.h"
#include "Rig.h"

namespace tkt::tone {

namespace {

/** Tight and saturated, and every note of a low chord still there. Two strings that are clipped together growl
    at each other, so the body and the bite of the sound are clipped apart, each with the gain it needs, and meet
    again in a power stage that does little. The lowest octave goes round all of it, as in the industrial amp. */
class ModernAmp
{
public:
    static constexpr std::array<double, 6> kDefaults { 0.6, 0.5, 0.5, 0.5, 0.5, 0.5 };

    void prepare (double, double fs)
    {
        fs_ = fs;
        lowSplit_.low (kSplitHz, fs);
        highSplit_.high (kSplitHz, fs);
        lowLevel_.set (0.010, 0.120, fs);
        bright_.c = highShelf (1700, 13, fs);
        const double body = 560;
        bodyBand_.c = lowPass (body, 0.5, fs);
        biteBand_.c = highPass (body, 0.5, fs);
        smooth_.c = lowPass (3000, 0.7, fs);
        couple_.set (600, fs); top_.set (5000, fs);
        front_.prepare (fs);
        touch_.set (0.0010, 0.070, fs);
        sag_.set (0.015, 0.100, fs);
        rest_.c = lowPass (9000, 0.6, fs);
        presence_.c = bell (3200, 5, 0.9, fs);
        transformer_.c = lowPass (11000, 0.65, fs);
        clear();
    }
    void clear() noexcept
    {
        lowSplit_.clear(); highSplit_.clear(); front_.clear();
        for (auto* b : { &tight_, &bright_, &smooth_, &bodyBand_, &biteBand_, &rest_, &bass_, &body_, &edge_, &presence_, &transformer_ }) b->clear();
        couple_.clear(); top_.clear();
        for (auto* c : { &lowWarm_, &bodyClip_, &bite1_, &bite2_, &power_ }) c->clear();
        for (auto* f : { &lowLevel_, &touch_, &sag_ }) f->clear();
    }
    void hurry (bool on) noexcept { front_.hurry (on); for (auto* f : { &lowLevel_, &touch_, &sag_ }) f->hurry (on); }
    void tune (Knobs<6>& k, int samples) noexcept
    {
        if (k.turned (Drive))
        {
            const double d = k.now (Drive);
            bodyGain_.go (fromDb (16 + 20 * d), samples);
            biteGain_.go (fromDb (25 + 12 * d), samples);
            keep_.go (fromDb (4 * (1 - d) * (1 - d) - 0.6), samples); // little drive is quieter
        }
        if (k.turned (Low))
        {
            bass_.go (lowShelf (240, -2 + k.around (Low, 9), fs_), samples);
            lowGain_.go (fromDb (k.around (Low, 9)), samples);
        }
        if (k.turned (Mid)) body_.go (bell (500, -5 + k.around (Mid, 9), 0.6, fs_), samples);
        if (k.turned (High)) edge_.go (highShelf (1800, 7 + k.around (High, 10), fs_), samples);
        if (k.turned (Tight)) tight_.go (highPass (85 * std::exp2 (2.4 * k.now (Tight)), 0.75, fs_), samples);
        if (k.turned (Level)) level_.go (kOut * fromDb (k.around (Level, 12)), samples);
    }
    static double open (float) noexcept { return 1; }
    D2 step (D2 in) noexcept
    {
        // The bottom: evened out, a little warm, otherwise left alone.
        D2 low = lowSplit_ (in);
        const D2 over = lowLevel_ (abs (low)) * D2 (1 / 0.03);
        low = lowWarm_ (low / root (root (D2 (1.0) + over * over)) * D2 (6));

        const D2 level = abs (in);
        const D2 swing = root (root (root (min (touch_ (level) * D2 (1 / 0.12), D2 (4))))) * front_ (level, 1.5);

        D2 x = smooth_ (bright_ (tight_ (in)));
        const D2 body = lopsided (bodyClip_ (bodyBand_ (x) * D2 (bodyGain_.next())), 0.1);
        const double gain = biteGain_.next();
        D2 bite = bite1_ (biteBand_ (x) * D2 (gain));
        bite = bite2_ (top_.low (couple_.high (bite)) * D2 (0.25 * gain));

        // One of the two bands is turned over by the split, so they add up when one is taken from the other.
        x = edge_ (body_ (bass_ (rest_ (body - bite * D2 (kBite)))));
        x = power_ (x * D2 (0.8) / (D2 (1.0) + D2 (0.12) * sag_ (abs (x))));
        x = highSplit_ (transformer_ (presence_ (x)));
        return (low * D2 (lowGain_.next()) - x) * swing * D2 (keep_.next() * level_.next());
    }

private:
    enum { Drive, Low, Mid, High, Tight, Level };
    static constexpr double kSplitHz = 105, kBite = 0.95, kOut = 0.212;

    double fs_ = 192000;
    Crossing lowSplit_, highSplit_;
    Biquad tight_, bright_, smooth_, bodyBand_, biteBand_, rest_, bass_, body_, edge_, presence_, transformer_;
    Pole couple_, top_;
    Clip lowWarm_, bodyClip_, bite1_, bite2_, power_;
    Front front_;
    Follower lowLevel_, touch_, sag_;
    Ramp bodyGain_, biteGain_, keep_, lowGain_, level_;
};

} // namespace

std::unique_ptr<Processor> makeModernAmp() { return std::make_unique<Rig<ModernAmp>>(); }

} // namespace tkt::tone
