// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Tuisku.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

/** Cuts the sound into steps that are locked to the song.

    Tremolo: loudest on every step. Shape goes from a soft wave to a hard square one.
    Stutter: plays the first step of a group and then repeats it. Shape is the size of the group: 2, 4 or 8.
    Gate: open from the start of every step. Shape is how much of it.
    Swing makes the first of two steps longer, up to three to one. Tremolo and gate give back the loudness
    that they take. */
class Tuisku final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Tuisku&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        clock_.prepare (sampleRate);
        tape_.prepare (static_cast<int> (2.05 * kLongest * sampleRate)); // the slice that sounds and the one that is being caught
        longest_ = static_cast<std::int64_t> (kLongest * sampleRate);
        fade_ = 1 / (0.0025 * sampleRate);
        open_ = 1 / (0.001 * sampleRate);
        shut_ = 1 / (0.003 * sampleRate);
        share_.prepare (sampleRate);
        for (std::size_t k = 0; k < turn_.size(); ++k) turn_[k] = std::cos (kPi * (static_cast<double> (k) + 0.5) / static_cast<double> (turn_.size()));
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        tape_.clear();
        grid_ = {};
        share_.snap (knobs_.mode());
        place_ = closing_ = 1;
        gap_ = 0;
        last_ = { 0, 0, 1 };
        forget();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        if (n <= 0) return;
        clock_.begin (context);
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            share_.next (knobs_.mode());
            D2 y (0.0);
            if (share_[Tremolo] + share_[Gate] > 0)
            {
                const auto place = where (1.0e9);
                y = x * D2 (share_[Tremolo] * tremolo (place) + share_[Gate] * gate (place.into));
            }
            if (share_[Stutter] > 0) y = y + stutter (x) * D2 (share_[Stutter]);
            else if (step_ != kNoStep) forget();
            clock_.next();

            y = x + (y - x) * D2 (knobs_[Blend]);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Depth, Speed, Shape, Swing, Blend };
    enum { Tremolo, Stutter, Gate };
    static constexpr std::array<double, 13> kDivisions { 2, 1, 0.75, 0.5, 0.375, 1.0 / 3, 0.25, 0.1875, 1.0 / 6, 0.125, 1.0 / 12, 0.09375, 0.0625 };
    static constexpr double kLongest = 1.3, kShortest = 0.012; // seconds of a step
    static constexpr auto kNoStep = std::numeric_limits<std::int64_t>::min();

    struct Place { std::int64_t step; double into, beats; }; // which step, how far into it from 0 to 1, and how long it is

    Place where (double longest) const noexcept
    {
        double beats = division (kDivisions, knobs_.target (Speed));
        // A step that is too long is halved, and one too short to hear as a step is doubled.
        while (beats * 60 > longest * clock_.bpm()) beats *= 0.5;
        while (beats * 60 < kShortest * clock_.bpm()) beats *= 2;
        const double pairs = clock_.now() / (2 * beats), pair = std::floor (pairs + 1.0e-9), into = std::max (0.0, 2 * (pairs - pair));
        const double first = 1 + 0.5 * knobs_[Swing];
        const auto step = 2 * static_cast<std::int64_t> (pair);
        if (into < first) return { step, into / first, beats * first };
        return { step + 1, (into - first) / (2 - first), beats * (2 - first) };
    }

    double tremolo (const Place& at) noexcept
    {
        const double hard = hard_.next(), depth = knobs_[Depth];
        const auto wave = [&] (double into) { return 1 - depth * (0.5 - 0.5 * squared (std::cos (2 * kPi * into), hard)); };
        const double to = wave (at.into);
        // Where the last sample was leading. If the song or the speed has jumped, the difference dies away in a few milliseconds.
        double lead = last_.into + clock_.step() / last_.beats;
        if (lead >= 1) lead = (lead - 1) * last_.beats / at.beats;
        if (std::abs (lead - at.into) > 1.0e-6)
        {
            gap_ = wave (lead) + gap_ * (1 - eased (closing_)) - to;
            closing_ = 0;
        }
        last_ = at;
        closing_ = std::min (1.0, closing_ + shut_);
        return (to + gap_ * (1 - eased (closing_))) * tremoloLoss_.next();
    }
    /** From a sine to nearly a square. */
    static double squared (double c, double hard) noexcept { return c * hard / std::sqrt (1 + (hard * hard - 1) * c * c); }

    double gate (double into) noexcept
    {
        place_ = std::clamp (place_ + (into < length() ? open_ : -shut_), 0.0, 1.0);
        return (1 - knobs_[Depth] * (1 - eased (place_))) * gateLoss_.next();
    }
    double length() const noexcept { return 0.1 + 0.8 * knobs_[Shape]; }

    //==========================================================================
    /** What sounds: the playing itself, or the slice from a place on. */
    struct Head { bool live = true; std::int64_t at = 0; };

    void forget() noexcept
    {
        step_ = kNoStep;
        into_ = 0;
        now_ = was_ = {};
        fading_ = 1;
        catching_ = changed_ = isCaught_ = false;
        late_ = missing_ = length_ = 0;
    }

    D2 stutter (D2 x) noexcept
    {
        const auto [step, into, beats] = where (kLongest / 1.5); // room for the longer step of a swing
        // Another step starts here, or the song has jumped. A change waits until the last one has faded.
        if (step != step_ || into < into_ - 0.25)
        {
            jumped_ = step != step_ + 1;
            changed_ = true;
            late_ = 0;
        }
        else if (changed_) ++late_;
        step_ = step;
        into_ = into;
        if (changed_ && fading_ >= 1)
        {
            changed_ = false;
            const std::int64_t group = knobs_.target (Shape) < 0.25 ? 2 : knobs_.target (Shape) < 0.75 ? 4 : 8;
            const bool first = (step % group + group) % group == 0;
            const double seconds = beats * 60 / clock_.bpm();
            Head next;
            if (first && into * seconds < 0.004)
            {
                missing_ = late_;
                caught_ = tape_.written() - missing_;
                length_ = std::min (longest_, static_cast<std::int64_t> (1.2 * seconds * rate_));
                catching_ = isCaught_ = true;
            }
            else if (first || jumped_) isCaught_ = false; // the start was missed: wait for the next group
            else if (isCaught_) next = { false, late_ };
            if (! (next.live && now_.live))
            {
                was_ = now_;
                wasCaught_ = nowCaught_;
                nowCaught_ = caught_;
                now_ = next;
                fading_ = 0;
            }
        }

        if (catching_)
        {
            tape_.push (x);
            catching_ = tape_.written() - caught_ < length_;
        }
        D2 y = play (now_, nowCaught_, x);
        if (fading_ < 1)
        {
            // The two have nothing to do with each other, so their powers add up.
            fading_ = std::min (1.0, fading_ + fade_);
            const double turn = 0.5 * kPi * eased (fading_);
            y = y * D2 (std::sin (turn)) + play (was_, wasCaught_, x) * D2 (std::cos (turn));
        }
        return x + (y - x) * D2 (knobs_[Depth]);
    }
    D2 play (Head& h, std::int64_t from, D2 x) const noexcept
    {
        if (h.live) return x;
        const auto place = h.at++;
        const bool there = place >= missing_ && from + place < tape_.written() && place < length_;
        return there ? tape_.at (from + place) * D2 (std::min (1.0, static_cast<double> (length_ - place) * fade_)) : D2 (0.0);
    }

    //==========================================================================
    void tune (int samples) noexcept
    {
        const double depth = knobs_[Depth], shape = knobs_[Shape];
        hard_.go (1 + 14 * shape * shape * shape, samples);
        double power = 0;
        for (const double c : turn_) { const double g = 1 - depth * (0.5 - 0.5 * squared (c, hard_.to)); power += g * g / static_cast<double> (turn_.size()); }
        // Strokes tend to fall on the steps, where the sound is open, so a little less than all of the loss is given back.
        tremoloLoss_.go (std::pow (power, -0.4), samples);
        const double open = length(), shut = 1 - depth;
        gateLoss_.go (std::min (2.0, std::pow (open + (1 - open) * shut * shut, -0.4)), samples);
    }

    Knobs knobs_ { PedalType::Tuisku };
    SongClock clock_;
    double rate_ = 48000, fade_ = 1, open_ = 1, shut_ = 1, gap_ = 0, closing_ = 1, place_ = 1, fading_ = 1;
    Grid grid_;
    std::array<double, 16> turn_ {};
    Shares<3> share_;
    Ramp hard_, tremoloLoss_, gateLoss_;
    Tape tape_;
    double into_ = 0;
    std::int64_t longest_ = 1, step_ = kNoStep, length_ = 0;
    std::int64_t caught_ = 0, nowCaught_ = 0, wasCaught_ = 0; // where the slice starts on the tape, and the ones that sound
    std::int64_t late_ = 0, missing_ = 0;                     // how much later than its step a change comes, and the slice's start
    bool catching_ = false, changed_ = false, jumped_ = false, isCaught_ = false;
    Head now_, was_;
    Place last_ { 0, 0, 1 };
};

} // namespace

std::unique_ptr<Processor> makeTuisku() { return std::make_unique<Tuisku>(); }

} // namespace tkt
