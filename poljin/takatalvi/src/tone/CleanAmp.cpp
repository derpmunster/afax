// Copied from github.com/derpmunster/takatalvi, core/src/tone/CleanAmp.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "Kinds.h"
#include "Rig.h"

namespace tkt::tone {

namespace {

/** Open and wide. One stage with room above the hardest stroke, a supply that gives way a little under it, and a
    power stage that rounds the highest peaks. The upper half of the drive knob takes the room away. */
class CleanAmp
{
public:
    static constexpr std::array<double, 6> kDefaults { 0.6, 0.5, 0.5, 0.5, 0.5, 0.5 };

    void prepare (double, double fs)
    {
        fs_ = fs;
        air_.c = highShelf (1700, 13, fs);
        scoop_.c = bell (620, -6, 0.5, fs);
        sag_.set (0.006, 0.160, fs);
        couple_.set (18, fs);
        top_.c = lowPass (13000, 0.7, fs);
        transformer_.c = lowPass (14000, 0.65, fs);
        clear();
    }
    void clear() noexcept
    {
        for (auto* b : { &tight_, &air_, &scoop_, &top_, &bass_, &body_, &edge_, &transformer_ }) b->clear();
        couple_.clear(); sag_.clear(); warm_.clear(); power_.clear();
    }
    void hurry (bool on) noexcept { sag_.hurry (on); }
    void tune (Knobs<6>& k, int samples) noexcept
    {
        if (k.turned (Drive))
        {
            const double d = k.now (Drive), gain = fromDb (-7 + 20 * d + 28 * std::max (0.0, d - 0.5)); // clean up to the middle
            gain_.go (gain, samples);
            keep_.go (keepLevel (gain, kUsual), samples);
        }
        if (k.turned (Low)) bass_.go (lowShelf (200, k.around (Low, 9), fs_), samples);
        if (k.turned (Mid)) body_.go (bell (600, k.around (Mid, 9), 0.6, fs_), samples);
        if (k.turned (High)) edge_.go (highShelf (2000, k.around (High, 10), fs_), samples);
        if (k.turned (Tight)) tight_.go (highPass (30 * std::exp2 (2.8 * k.now (Tight)), 0.7, fs_), samples);
        if (k.turned (Level)) level_.go (kOut * fromDb (k.around (Level, 12)), samples);
    }
    static double open (float) noexcept { return 1; }
    D2 step (D2 in) noexcept
    {
        D2 x = scoop_ (air_ (tight_ (in)));
        x = x / (D2 (1.0) + D2 (kSag) * sag_ (abs (x)));
        x = couple_.high (lopsided (warm_ (x * D2 (gain_.next())), 0.12)) * D2 (keep_.next());
        x = edge_ (body_ (bass_ (top_ (x))));
        return transformer_ (power_ (x * D2 (kPower))) * D2 (level_.next());
    }

private:
    enum { Drive, Low, Mid, High, Tight, Level };
    static constexpr double kUsual = 0.07, kSag = 6, kPower = 1.6, kOut = 2.28;

    double fs_ = 192000;
    Biquad tight_, air_, scoop_, top_, bass_, body_, edge_, transformer_;
    Pole couple_;
    Follower sag_;
    Clip warm_, power_;
    Ramp gain_, keep_, level_;
};

} // namespace

std::unique_ptr<Processor> makeCleanAmp() { return std::make_unique<Rig<CleanAmp>>(); }

} // namespace tkt::tone
