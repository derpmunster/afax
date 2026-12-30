// Steps, Shape, Swing and the way over a jump of the song are Takatalvi's (pedals/Tuisku.cpp).
#include "Space.h"
#include "pedals/SpaceKit.h"

namespace poljin {
using namespace tkt::space;

namespace {

/** A tremolo that never lets the sound go: when the lows step back the highs come forward, and the other way round, in time
    with the song. The two ways are a low-pass and a high-pass of one resistor and one capacitor each, meeting at 700 Hz. Alone,
    the one is up to a quarter of a turn late and the other as much early; so while the weight goes from one to the
    other, the phase of what lies between swings with it, and the pitch seems to sway a little.

    Loudest on every step are the lows. At Depth 0 the two add up to the sound itself. */
class Harmonic final : public tkt::Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Harmonic&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        clock_.prepare (sampleRate);
        const double g = std::tan (kPi * kMeet / sampleRate);
        place_ = g / (1 + g);
        shut_ = 1 / (0.006 * sampleRate);
        for (std::size_t k = 0; k < turn_.size(); ++k) turn_[k] = std::cos (kPi * (static_cast<double> (k) + 0.5) / static_cast<double> (turn_.size()));
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        state_ = D2 (0.0);
        grid_ = {};
        quiet_ = 0;
        resting_ = true; // the first sample wakes it, when the song's tempo is known
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const tkt::Context& context) noexcept override
    {
        if (n <= 0) return;
        clock_.begin (context);
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            const bool due = grid_();
            const D2 x (tame (l[i]), tame (r[i]));
            quiet_ = std::max (std::abs (x.left()), std::abs (x.right())) < 1.0e-7 ? quiet_ + 1 : 0;
            if (quiet_ > 0.1 * rate_) // the capacitor is long empty, and only the song goes on
            {
                resting_ = true;
                clock_.next();
                l[i] = static_cast<float> (x.left());
                r[i] = static_cast<float> (x.right());
                continue;
            }
            if (resting_) wake();
            else if (due) tune (Grid::kStep);
            // The trapezoidal rule, so that what is left over from the lows is the high-pass
            const D2 by = (x - state_) * D2 (place_), low = state_ + by;
            state_ = low + by;
            const double at = wave(), depth = knobs_[Depth], back = loss_.next();
            clock_.next();
            const D2 moved = low * D2 (back * (1 - depth * (0.5 - 0.5 * at))) + (x - low) * D2 (back * (1 - depth * (0.5 + 0.5 * at)));
            const D2 y = x + (moved - x) * D2 (knobs_[Blend]);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Depth, Speed, Shape, Swing, Blend };
    static constexpr std::array<double, 13> kDivisions { 2, 1, 0.75, 0.5, 0.375, 1.0 / 3, 0.25, 0.1875, 1.0 / 6, 0.125, 1.0 / 12, 0.09375, 0.0625 }; // as in Tremolo
    static constexpr double kShortest = 0.012, kMeet = 700; // seconds of a step, and Hz

    /** As if it had listened all the time. */
    void wake() noexcept
    {
        resting_ = false;
        state_ = D2 (0.0);
        gap_ = 0;
        closing_ = 1;
        last_ = where();
        last_.into -= clock_.step() / last_.beats; // the sample before this one
        tune (0);
    }

    struct Place { double into, beats; }; // how far into a step from 0 to 1, and how long it is

    Place where() const noexcept
    {
        double beats = division (kDivisions, knobs_.target (Speed));
        while (beats * 60 < kShortest * clock_.bpm()) beats *= 2; // too short to be heard as a step
        const double pairs = clock_.now() / (2 * beats), into = std::max (0.0, 2 * (pairs - std::floor (pairs + 1.0e-9)));
        const double first = 1 + 0.5 * knobs_[Swing];
        if (into < first) return { into / first, beats * first };
        return { (into - first) / (2 - first), beats * (2 - first) };
    }
    /** 1 where the lows are open, -1 where the highs are. If the song or the speed has jumped, the difference dies away. */
    double wave() noexcept
    {
        const auto at = where();
        const double hard = hard_.next();
        const auto shape = [hard] (double into) { return squared (std::cos (2 * kPi * into), hard); };
        const double to = shape (at.into);
        double lead = last_.into + clock_.step() / last_.beats;
        if (lead >= 1) lead = (lead - 1) * last_.beats / at.beats;
        if (std::abs (lead - at.into) > 1.0e-6)
        {
            gap_ = shape (lead) + gap_ * (1 - eased (closing_)) - to;
            closing_ = 0;
        }
        last_ = at;
        closing_ = std::min (1.0, closing_ + shut_);
        return std::clamp (to + gap_ * (1 - eased (closing_)), -1.0, 1.0); // jump upon jump would add up
    }
    /** From a sine to nearly a square. */
    static double squared (double c, double hard) noexcept { return c * hard / std::sqrt (1 + (hard * hard - 1) * c * c); }

    void tune (int samples) noexcept
    {
        const double shape = knobs_[Shape], depth = knobs_[Depth];
        hard_.go (1 + 9 * shape * shape * shape, samples); // the two ways overlap even at its hardest
        double power = 0;
        for (const double c : turn_) { const double g = 1 - depth * (0.5 - 0.5 * squared (c, hard_.to)); power += g * g / static_cast<double> (turn_.size()); }
        loss_.go (std::pow (power, -0.5), samples);
    }

    Knobs knobs_ { tkt::PedalType::Tuisku };
    SongClock clock_;
    double rate_ = 48000, place_ = 0, shut_ = 1, gap_ = 0, closing_ = 1, quiet_ = 0;
    bool resting_ = false;
    Grid grid_;
    std::array<double, 16> turn_ {};
    Ramp hard_, loss_;
    D2 state_;
    Place last_ { 0, 1 };
};

} // namespace

std::unique_ptr<tkt::Processor> makeHarmonic() { return std::make_unique<Harmonic>(); }

} // namespace poljin
