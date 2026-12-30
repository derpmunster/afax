// Copied from github.com/derpmunster/takatalvi, core/src/tone/CrunchAmp.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Kinds.h"
#include "Rig.h"

namespace tkt::tone {

namespace {

/** Answers the hand: a soft stroke stays nearly clean, a hard one bites, because the gain before the first stage
    follows the stroke. Two stages and a power stage work together, all with their middle pushed first. */
class CrunchAmp
{
public:
    static constexpr std::array<double, 6> kDefaults { 0.6, 0.5, 0.5, 0.5, 0.5, 0.5 };

    void prepare (double, double fs)
    {
        fs_ = fs;
        push_.c = bell (950, 8, 0.5, fs);
        bright_.c = highShelf (1700, 13, fs);
        smooth_.c = lowPass (3000, 0.65, fs);
        touch_.set (0.0010, 0.110, fs);
        bias_.set (0.002, 0.050, fs);
        couple1_.set (70, fs); top1_.set (9000, fs);
        couple2_.set (50, fs);
        top2_.c = lowPass (8500, 0.6, fs);
        sag_.set (0.008, 0.120, fs);
        presence_.c = bell (3000, 5.5, 0.8, fs);
        transformer_.c = lowPass (12000, 0.65, fs);
        clear();
    }
    void clear() noexcept
    {
        for (auto* b : { &tight_, &push_, &bright_, &smooth_, &top2_, &bass_, &body_, &edge_, &presence_, &transformer_ }) b->clear();
        for (auto* p : { &couple1_, &top1_, &couple2_ }) p->clear();
        for (auto* c : { &clip1_, &clip2_, &power_ }) c->clear();
        touch_.clear(); bias_.clear(); sag_.clear();
    }
    void hurry (bool on) noexcept { for (auto* f : { &touch_, &bias_, &sag_ }) f->hurry (on); }
    void tune (Knobs<6>& k, int samples) noexcept
    {
        if (k.turned (Drive))
        {
            const double d = k.now (Drive);
            gain1_.go (fromDb (-8 + 36 * d), samples);
            keep_.go (fromDb (12 * (1 - d) * (1 - d) * (1 - d) - 0.8), samples); // little drive is quieter
            gain2_.go (fromDb (12 + 10 * d), samples);
        }
        if (k.turned (Low)) bass_.go (lowShelf (200, -1 + k.around (Low, 9), fs_), samples);
        if (k.turned (Mid)) body_.go (bell (480, -7 + k.around (Mid, 9), 0.6, fs_), samples);
        if (k.turned (High)) edge_.go (highShelf (1800, 5 + k.around (High, 10), fs_), samples);
        if (k.turned (Tight)) tight_.go (highPass (55 * std::exp2 (2.4 * k.now (Tight)), 0.75, fs_), samples);
        if (k.turned (Level)) level_.go (kOut * fromDb (k.around (Level, 12)), samples);
    }
    static double open (float) noexcept { return 1; }
    D2 step (D2 in) noexcept
    {
        const D2 half = root (min (touch_ (abs (in)) * D2 (1 / 0.15), D2 (1.0))), hand = half * root (half);
        D2 x = smooth_ (bright_ (push_ (tight_ (in)))) * hand * D2 (gain1_.next());
        // A hard stroke shifts the first stage's working point, and with it the colour, until the note has settled.
        const D2 off = D2 (0.35) * bias_ (min (abs (x), D2 (2)));
        x = lopsided (clip1_ (x + off) - settled (off), 0.2);
        x = lopsided (clip2_ (top1_.low (couple1_.high (x)) * D2 (gain2_.next())), 0.08);
        x = edge_ (body_ (bass_ (top2_ (couple2_.high (x)))));
        const D2 load = sag_ (abs (x));
        x = power_ (x * D2 (1.3) / (D2 (1.0) + D2 (0.6) * load));
        return transformer_ (presence_ (x)) * D2 (keep_.next() * level_.next());
    }

private:
    enum { Drive, Low, Mid, High, Tight, Level };
    static constexpr double kOut = 0.268;

    double fs_ = 192000;
    Biquad tight_, push_, bright_, smooth_, top2_, bass_, body_, edge_, presence_, transformer_;
    Pole couple1_, top1_, couple2_;
    Clip clip1_, clip2_, power_;
    Follower touch_, bias_, sag_;
    Ramp gain1_, gain2_, keep_, level_;
};

} // namespace

std::unique_ptr<Processor> makeCrunchAmp() { return std::make_unique<Rig<CrunchAmp>>(); }

} // namespace tkt::tone
