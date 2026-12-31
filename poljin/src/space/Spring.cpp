// The reverb tank of a guitar amp, tuned by ear and from what textbooks say about how such a reverb sounds: every stroke drips, its
// lows come first and its highs up to 4 kHz last, the first echo is 30 to 45 ms late, and each one after it is a longer chirp.
//
// It stays outside of US 8,391,504 (P23 in docs/DECISIONS.md), whose claims ask for a spring with more than one identified propagation
// mode: several modes that are all modelled with a dispersive delay, or a waveguide with parts for a first and a second mode.
// - There is ONE dispersive path: one chain of all-pass filters that are all alike (class Chain), and one plain delay after it.
//   Nothing stands for a second mode: no other chain, no filter of another character over 4 kHz (there it is silent), no fast copy ahead.
// - Nothing is coupled with anything, and no wave runs the other way: it is a loop with one direction, not a waveguide of two.
// - Nothing was measured on a spring, identified in one or computed from its wire. The numbers are round ones, set by ear and by the tests.
// - The echoes are smeared by ordinary all-pass filters around a delay, as in any digital reverb since the 1960s. They bend no chirp.
// This is a careful reading and not legal advice.
//
// Knobs and tools are Takatalvi's (pedals/SpaceKit.h).
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"
#include "unique/Few.h"

namespace poljin {
using namespace tkt::space;

namespace {

/** One chain of second-order all-pass filters, all the same. Each holds back most what is near its corner over the end of the band, so
    lows pass first. */
class Chain
{
public:
    void prepare (double rate) noexcept
    {
        rate_ = rate;
        // Near its end the band is bent a little more at 11 kHz than at 12, and this takes it back.
        const double lower = (12000 - rate) / 975;
        corner_ = 4400 + 106 * lower;
        const double r = near_ = std::exp (-2 * kPi * (1300 + 40 * lower) / rate);
        one_ = static_cast<float> (-2 * r * std::cos (2 * kPi * corner_ / rate));
        two_ = static_cast<float> (r * r);
        clear();
    }
    void clear() noexcept { for (auto& z : a_) z.fill (0); for (auto& z : b_) z.fill (0); last_.fill (0); }

    /** Sixteen stretches of the chain work side by side, each on what the one before it gave a sample ago. */
    float operator() (float in) noexcept
    {
        alignas (16) Row x;
        x[0] = in;
        for (std::size_t j = 1; j < kLanes; ++j) x[j] = last_[j - 1];
        for (std::size_t i = 0; i < kSteps; ++i)
        {
            auto &a = a_[i], &b = b_[i];
            for (std::size_t j = 0; j < kLanes; ++j)
            {
                const float y = two_ * x[j] + a[j];
                a[j] = one_ * (x[j] - y) + b[j];
                b[j] = x[j] - two_ * y;
                x[j] = y;
            }
        }
        last_ = x;
        return x[kLanes - 1];
    }
    /** How long it takes for a tone. */
    double seconds (double hz) const noexcept
    {
        const double r = near_;
        const auto one = [&] (double off) { return (1 - r * r) / (1 - 2 * r * std::cos (2 * kPi * off / rate_) + r * r); };
        return (static_cast<double> (kLanes * kSteps) * (one (hz - corner_) + one (hz + corner_)) + static_cast<double> (kLanes) - 1) / rate_;
    }

private:
    static constexpr std::size_t kLanes = 16, kSteps = 10;
    using Row = std::array<float, kLanes>;
    alignas (16) std::array<Row, kSteps> a_ {}, b_ {};
    alignas (16) Row last_ {};
    double rate_ = 12000, corner_ = 4400, near_ = 0; ///< `near_`: how near to the unit circle
    float one_ = 0, two_ = 0;
};

/** All of it works at 11 to 12 kHz: over 4 kHz there is nothing. */
class Spring final : public tkt::Processor, public SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Spring&> (other); return true; }
    bool startCopyFrom (const Processor& other) noexcept override
    {
        input_.copySlowly();
        line_.copySlowly();
        smears_.copySlowly();
        return copyStateFrom (other);
    }
    void finishCopy() noexcept override
    {
        input_.finishCopy();
        line_.finishCopy();
        smears_.finishCopy();
    }

    void prepare (double sampleRate, int maxBlock) override
    {
        rate_ = sampleRate;
        every_ = few::samplesEach (sampleRate);
        low_ = sampleRate / every_;
        knobs_.prepare (sampleRate);
        down_.prepare (sampleRate, every_, 4600);
        up_.prepare (every_);
        chain_.prepare (low_);
        input_.prepare (static_cast<int> (kLongestWait * low_) + 4, maxBlock, low_);
        line_.prepare (static_cast<int> ((kFirst * kLargest * kRound + 0.002) * low_) + 8, maxBlock, low_);
        smears_.prepare (static_cast<int> (0.001 * *std::max_element (kSmearMs.begin(), kSmearMs.end()) * low_) + 4, maxBlock, low_);
        for (std::size_t k = 0; k < kSmears; ++k) smear_[k] = static_cast<int> (std::lround (0.001 * kSmearMs[k] * low_));
        thin_.c = highPass (140, 0.7, low_);
        band_[0].c = matchedLowPass (kBandHz, 0.541, low_);
        band_[1].c = matchedLowPass (kBandHz, 1.307, low_);
        fade_ = 1 / (0.060 * low_);
        longest_ = 0.5 * sampleRate;
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        grid_ = {};
        idle_ = 0;
        rest();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const tkt::Context&) noexcept override
    {
        if (n <= 0) return;
        input_.goOnCopying (n);
        line_.goOnCopying (n);
        smears_.goOnCopying (n);
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            const double dry = dry_.next();
            const double loud = std::max (std::abs (x.left()), std::abs (x.right()));
            if (idle_ > longest_)
            {
                if (loud < kNothing)
                {
                    l[i] = static_cast<float> (x.left() * dry);
                    r[i] = static_cast<float> (x.right() * dry);
                    continue;
                }
                idle_ = 0;
                tune (0);
            }
            peak_ = std::max (peak_, loud);
            if (down_ (D2 (0.5 * (x.left() + x.right())))) step(); // one transducer, so one side
            const D2 y = x * D2 (dry) + up_.next() * D2 (wet_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Size, Decay, Tone, Delay, Blend };
    static constexpr double kNothing = 1.0e-7, kLongestWait = 0.120, kBandHz = 4000, kHigh = 4000; ///< the last: where Tone says how much sooner it is over
    static constexpr double kFirst = 0.017, kLargest = 1.75, kRound = 1.7, kChain = 0.01165; ///< seconds of the plain delay, how much longer with Size, and how much longer for the way round. The chain takes kChain for 400 Hz at 12 kHz.
    static constexpr double kWet = -0.64; ///< turned round, so that a held note's echoes don't add up with it
    static constexpr std::size_t kSmears = 4; ///< two in the loop, two for the sides
    static constexpr std::array<double, kSmears> kSmearMs { 62 / 12.0, 111 / 12.0, 37 / 12.0, 86 / 12.0 }; ///< whole samples, or very nearly, at 12 kHz and at 11.025
    static constexpr float kLoopG = 0.45f, kSideG = 0.6f, kSide = 0.85f;

    void rest() noexcept
    {
        down_.clear();
        up_.clear();
        chain_.clear();
        input_.clear();
        line_.clear();
        smears_.clear();
        thin_.clear();
        for (auto& b : band_) b.clear();
        dull_.clear();
        damped_ = 0;
        fading_ = 1;
        now_ = was_ = shape();
        peak_ = 0;
    }

    /** One sample at the low rate. */
    void step() noexcept
    {
        const D2 in = band_[1] (band_[0] (thin_ (down_.now())));
        const auto first = static_cast<float> (in.left());
        input_.push (&first);
        fading_ = std::min (1.0, fading_ + fade_);
        const auto share = static_cast<float> (fading_);
        const auto faded = [&] (auto&& read) { const float to = read (now_); return share < 1 ? read (was_) + (to - read (was_)) * share : to; };
        const float a = faded ([&] (const Shape& s) { return input_.at<true> (0, s.wait + 1); }) * into_.next();

        const float y = faded ([&] (const Shape& s) { return line_.at<true> (0, s.line); }); // nothing sways: a tank stands still
        // Round it goes: smeared, a little softer and duller, and through the same chain again
        std::array<float, kSmears> kept {};
        const auto smear = [&] (std::size_t k, float x, float g)
        {
            const float d = smears_.at<true> (static_cast<int> (k), smear_[k]);
            kept[k] = x + g * d;
            return d - g * kept[k];
        };
        // What one side has more than the other is the same sound smeared. It is as strong at every frequency, so no color changes in mono.
        const float side = kSide * smear (3, smear (2, y, kSideG), -kSideG), left = y + side, right = y - side;
        const float back = faded ([&] (const Shape& s) { return line_.at<true> (0, s.back); }), round = smear (1, smear (0, back, kLoopG), kLoopG);
        smears_.push (kept.data());
        damped_ = round + (damped_ - round) * dark_.next();
        const float bent = chain_ (std::clamp (a - damped_ * keep_.next(), -8.0f, 8.0f)); // the sign turns every time round, so no lows pile up
        line_.push (&bent);
        peak_ = std::max ({ peak_, static_cast<double> (std::abs (bent)), static_cast<double> (std::abs (left)), static_cast<double> (std::abs (right)) });
        const D2 out = dull_ (D2 (static_cast<double> (left), static_cast<double> (right)));
        up_.push (static_cast<float> (out.left()), static_cast<float> (out.right()));
    }
    /** All that depends on Size and Pre-delay, in samples of the low rate. */
    struct Shape { double size = -1, delay = -1; int wait = 0, line = 1, back = 1; };
    bool changed() const noexcept { return now_.size != knobs_.target (Size) || now_.delay != knobs_.target (Delay); }
    Shape shape() const noexcept
    {
        Shape s;
        s.size = knobs_.target (Size);
        s.delay = knobs_.target (Delay);
        s.wait = static_cast<int> (std::lround (kLongestWait * std::pow (s.delay, 1.2) * low_));
        // The chain is a little faster or slower at another rate, and the lines make up for it, so that the tones stay where they are.
        const double first = kFirst * std::pow (kLargest, s.size), off = kChain - chain_.seconds (400);
        s.line = static_cast<int> (std::lround ((first + off) * low_));
        s.back = static_cast<int> (std::lround ((kRound * first + off) * low_));
        return s;
    }

    /** A value that goes straight to where it is wanted, at the low rate. */
    struct Way
    {
        float now = 0, to = 0, step = 0;
        int left = 0;
        void go (double target, int samples) noexcept
        {
            to = static_cast<float> (target);
            left = samples;
            if (samples > 0) step = (to - now) / static_cast<float> (samples); else now = to;
        }
        float next() noexcept { if (left > 0) { now += step; if (--left == 0) now = to; } return now; }
    };

    void tune (int samples) noexcept
    {
        if (samples > 0)
        {
            idle_ = peak_ < kNothing ? idle_ + samples : 0;
            peak_ = 0;
            if (idle_ > longest_)
            {
                if (idle_ <= longest_ + samples) rest();
                if (changed()) now_ = was_ = shape();
                dry_.go (addedDry (knobs_[Blend]), samples);
                return;
            }
            if (fading_ >= 1 && changed()) { was_ = now_; now_ = shape(); fading_ = 0; }
        }
        const int few = samples / every_; // the grid's step has a whole number of them
        const std::array<double, 3> is { knobs_[Decay], knobs_[Tone], now_.size };
        if (samples == 0 || is != lossesFor_)
        {
            lossesFor_ = is;
            const double seconds = springSeconds (knobs_[Decay]), highShare = 0.45 + 0.35 * knobs_[Tone];
            const double plain = (now_.back + smear_[0] + smear_[1]) / low_, trip = plain + chain_.seconds (400), high = plain + chain_.seconds (kHigh);
            const double keep = std::pow (10.0, -3 * trip / seconds), h = std::min (0.98, std::pow (10.0, -6 * (high / highShare - trip) / seconds));
            const double b = (1 - h * std::cos (2 * kPi * kHigh / low_)) / (1 - h);
            keepTo_ = keep;
            darkTo_ = b - std::sqrt (std::max (0.0, b * b - 1));
            intoTo_ = std::pow (1 - keep * keep, 0.35);
        }
        keep_.go (keepTo_, few);
        dark_.go (darkTo_, few);
        into_.go (intoTo_, few);
        if (samples == 0 || knobs_[Tone] != dullFor_)
        {
            dullFor_ = knobs_[Tone];
            dull_.go (matchedLowPass (1400 * std::exp2 (1.6 * dullFor_), 0.6, low_), few);
        }
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (kWet * addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Usva };
    double rate_ = 48000, low_ = 12000, fade_ = 1, fading_ = 1, longest_ = 1, idle_ = 0, peak_ = 0, dullFor_ = 0, keepTo_ = 0, darkTo_ = 0, intoTo_ = 1;
    int every_ = 4;
    Grid grid_;
    Shape now_, was_;
    few::Down down_;
    few::Up up_;
    Chain chain_;
    Memory<float, 1> input_, line_;
    Memory<float, static_cast<int> (kSmears)> smears_;
    std::array<int, kSmears> smear_ {};
    std::array<double, 3> lossesFor_ { -1, -1, -1 };
    float damped_ = 0;
    Way keep_, dark_, into_;
    Ramp dry_, wet_;
    Biquad thin_, dull_;
    std::array<Biquad, 2> band_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeSpring() { return std::make_unique<Spring>(); }

} // namespace poljin
