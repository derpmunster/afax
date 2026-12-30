// The ring of four parts, its lengths, where it is picked up and the converter that follows the level are ÄfÄX's
// src/dsp/OldHall.h. Knobs and tools are Takatalvi's (pedals/SpaceKit.h).
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"
#include <tkt/Rng.h>
#include <cstdint>

namespace poljin {
using namespace tkt::space;

namespace {

constexpr std::size_t kParts = 4;
using Four = std::array<float, kParts>;

/** A converter of twelve bits with a gain in front of it that moves in steps of 6 dB, so its noise follows the level, 74 to
    80 dB under the peaks, and silence stays silence. The noise is drawn and not made by rounding: a rounded value jumps a whole step
    for a difference in the last bit of what goes in, and then a render would hang on how the host cuts its blocks. */
class Converter
{
public:
    explicit Converter (std::uint64_t seed) noexcept : seed_ (seed), rng_ (seed) {}
    void prepare (double rate) noexcept { fall_ = std::exp (-1 / (0.060 * rate)); spread_ = std::sqrt (rate / 48000); }
    void clear() noexcept { peak_ = {}; rng_ = tkt::Rng (seed_); }
    D2 operator() (D2 x) noexcept
    {
        const double left = side (x.left(), peak_[0]), right = side (x.right(), peak_[1]);
        return D2 (left, right);
    }

private:
    double side (double x, double& peak) noexcept
    {
        peak = std::max (std::abs (x), fall_ * peak);
        const double drawn = rng_.bipolar();
        if (peak < 1.0e-9) return x;
        int range = 0;
        std::frexp (peak, &range);
        return x + std::ldexp (0.5 * spread_ * drawn, range - 11); // half a step either way, and as much under every tone at any rate
    }
    std::uint64_t seed_;
    tkt::Rng rng_;
    double fall_ = 1, spread_ = 1;
    std::array<double, 2> peak_ {};
};

/** A digital hall the way the late 1970s made them. Not many lines side by side as in Hall, but one long ring of four
    parts, half a second to over a second around. Each part is an all-pass whose length wanders, a delay, the losses, another
    wandering all-pass and another delay. Each side is picked up at eight places along the ring, so the first echoes stand
    apart, and every time round there are more.

    It moves far more than the others: every trip bends the pitch a little differently, and the tail turns into a soft choir.
    The converters of the time let nothing through above 10 kHz and leave a halo of noise around the sound. */
class OldHall final : public tkt::Processor, public SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const OldHall&> (other); return true; }
    bool startCopyFrom (const Processor& other) noexcept override
    {
        input_.copySlowly();
        for (auto* m : all()) m->copySlowly();
        return copyStateFrom (other);
    }
    void finishCopy() noexcept override
    {
        input_.finishCopy();
        for (auto* m : all()) m->finishCopy();
    }

    void prepare (double sampleRate, int maxBlock) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        const auto room = [=] (const std::array<double, kParts>& ms) { return static_cast<int> ((0.001 * *std::max_element (ms.begin(), ms.end()) * kLargest + 2 * kSway + 0.002) * sampleRate) + 8; };
        input_.prepare (static_cast<int> ((kLongestWait + 0.002) * sampleRate) + 8, maxBlock, sampleRate);
        first_.prepare (room (kFirstMs), maxBlock, sampleRate);
        early_.prepare (room (kEarlyMs), maxBlock, sampleRate);
        second_.prepare (room (kSecondMs), maxBlock, sampleRate);
        late_.prepare (room (kLateMs), maxBlock, sampleRate);
        thin_.c = highPass (90, 0.7, sampleRate);
        bandIn_[0].c = bandOut_.c = matchedLowPass (kBandHz, 0.541, sampleRate);
        bandIn_[1].c = matchedLowPass (kBandHz, 1.307, sampleRate);
        in_.prepare (sampleRate);
        out_.prepare (sampleRate);
        fade_ = 1 / (0.060 * sampleRate);
        split_ = static_cast<float> (perSample (1 / (2 * kPi * 200), sampleRate));
        longest_ = 0.5 * sampleRate;
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        input_.clear();
        for (auto* m : all()) m->clear();
        clearFilters();
        grid_ = {};
        quick_ = { 0.0, 0.31, 0.58, 0.83 };
        slow_ = { 0.12, 0.67, 0.41, 0.92 };
        fading_ = 1;
        now_ = was_ = shape();
        idle_ = 0;
        peak_ = 0;
        lossesFor_ = { -1, -1, -1 };
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const tkt::Context&) noexcept override
    {
        if (n <= 0) return;
        input_.goOnCopying (n);
        bool plain = input_.plain();
        for (auto* m : all()) { m->goOnCopying (n); plain = plain && m->plain(); }
        if (plain) play<false> (l, r, n);
        else       play<true> (l, r, n);
    }
    int latencySamples() const noexcept override { return 0; }

private:
    using Ring = Memory<float, static_cast<int> (kParts)>;
    std::array<Ring*, 4> all() noexcept { return { &first_, &early_, &second_, &late_ }; }

    template <bool Careful>
    void play (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            const double dry = dry_.next();
            const auto loud = static_cast<float> (std::max (std::abs (x.left()), std::abs (x.right())));
            if (idle_ > longest_)
            {
                if (loud < kNothing)
                {
                    l[i] = static_cast<float> (x.left() * dry);
                    r[i] = static_cast<float> (x.right() * dry);
                    continue;
                }
                idle_ = 0;
            }
            const D2 taken = in_ (bandIn_[1] (bandIn_[0] (thin_ (x))));
            const std::array<float, 2> both { static_cast<float> (taken.left()), static_cast<float> (taken.right()) };
            input_.push (both.data());

            fading_ = std::min (1.0, fading_ + fade_);
            const auto share = static_cast<float> (fading_);
            const bool fading = fading_ < 1;
            const auto from = [&] (int side)
            {
                const float to = input_.at<Careful> (side, now_.wait + 1);
                return fading ? mixed (input_.at<Careful> (side, was_.wait + 1), to, share) : to;
            };
            const float a = from (0) * static_cast<float> (into_.next()), b = from (1) * static_cast<float> (into_.now);

            // The end of each part goes into the next one, and once round the sign turns: no pile of lows.
            Four end = whole<Careful> (late_, &Shape::late, share);
            Four y { a - end[3], b + end[0], end[1] - a, end[2] + b };
            for (auto& v : y) v = std::clamp (v, -kHeadroom, kHeadroom);
            for (std::size_t k = 0; k < kParts; ++k) { swayFirst_[k] += swayFirstStep_[k]; swaySecond_[k] += swaySecondStep_[k]; }
            allPass<Careful> (first_, y, kFirstG, &Shape::first, swayFirst_, share);
            early_.push (y.data());
            y = whole<Careful> (early_, &Shape::early, share);
            for (std::size_t k = 0; k < kParts; ++k)
            {
                high_[k] += highStep_[k];
                lows_[k] += lowsStep_[k];
                dark_[k] += darkStep_[k];
                bass_[k] += (y[k] - bass_[k]) * split_;
                const float left = bass_[k] * lows_[k] + (y[k] - bass_[k]) * high_[k];
                damped_[k] = left + (damped_[k] - left) * dark_[k];
                y[k] = damped_[k];
            }
            allPass<Careful> (second_, y, kSecondG, &Shape::second, swaySecond_, share);
            late_.push (y.data());

            float heard[2];
            for (std::size_t side = 0; side < 2; ++side)
            {
                heard[side] = pickedUp<Careful> (side, now_);
                if (fading) heard[side] = mixed (pickedUp<Careful> (side, was_), heard[side], share);
            }
            float most = std::max ({ loud, std::abs (heard[0]), std::abs (heard[1]) });
            for (const float v : y) most = std::max (most, std::abs (v));
            peak_ = std::max (peak_, most);
            const D2 wide (heard[0] + 0.1f * heard[1], heard[1] + 0.1f * heard[0]);
            const D2 z = x * D2 (dry) + out_ (dull_ (bandOut_ (wide))) * D2 (wet_.next());
            l[i] = static_cast<float> (z.left());
            r[i] = static_cast<float> (z.right());
        }
    }

    enum { Size, Decay, Tone, Delay, Blend };
    static constexpr double kLongestWait = 0.120, kBandHz = 10000; // the first as in Room
    static constexpr double kLargest = 1.45, kSway = 0.00055;      // of the lengths, and seconds
    static constexpr float kNothing = 1.0e-7f, kHeadroom = 8, kFirstG = 0.55f, kSecondG = 0.48f;
    static constexpr double kWet = 0.335;
    static constexpr std::array<double, kParts> kFirstMs { 22.7, 29.3, 25.1, 33.7 }, kEarlyMs { 71.9, 58.7, 83.3, 64.1 },
                                                kSecondMs { 53.3, 67.9, 46.1, 59.9 }, kLateMs { 61.3, 79.1, 55.7, 73.3 };
    static constexpr std::array<double, kParts> kQuickHz { 0.71, 0.89, 0.79, 1.03 }, kSlowHz { 0.23, 0.31, 0.27, 0.37 };

    struct PickUp { bool fromLate; int part; double at; float gain; };
    static constexpr std::size_t kPickUps = 8;
    /** Each side hears its own parts first and those of the other side later. */
    static constexpr std::array<std::array<PickUp, kPickUps>, 2> kPicked { {
        { { { false, 0, 0.07, 1.0f }, { false, 2, 0.31, -1.0f }, { true, 0, 0.55, 1.0f }, { true, 2, 0.83, 1.0f },
            { false, 1, 0.68, -0.8f }, { true, 3, 0.42, 0.8f }, { false, 3, 0.93, 0.8f }, { true, 1, 0.21, -0.8f } } },
        { { { false, 1, 0.09, 1.0f }, { false, 3, 0.29, 1.0f }, { true, 1, 0.61, -1.0f }, { true, 3, 0.79, 1.0f },
            { false, 0, 0.73, 0.8f }, { true, 2, 0.38, -0.8f }, { false, 2, 0.89, 0.8f }, { true, 0, 0.17, -0.8f } } } } };

    /** All that depends on Size and Pre-delay, in samples. */
    struct Shape
    {
        double size = -1, delay = -1;
        int wait = 0;
        std::array<int, kParts> first {}, second {}, early {}, late {};
        std::array<std::array<int, kPickUps>, 2> picked {};
    };
    using Part = std::array<int, kParts> Shape::*;
    bool changed() const noexcept { return now_.size != knobs_.target (Size) || now_.delay != knobs_.target (Delay); }
    Shape shape() const noexcept
    {
        Shape s;
        s.size = knobs_.target (Size);
        s.delay = knobs_.target (Delay);
        s.wait = static_cast<int> (std::lround (kLongestWait * std::pow (s.delay, 1.2) * rate_));
        const double scale = 0.001 * rate_ * 0.62 * std::exp2 (1.2 * s.size);
        const auto samples = [scale] (double ms) { return static_cast<int> (std::lround (ms * scale)); };
        for (std::size_t k = 0; k < kParts; ++k)
        {
            s.first[k] = samples (kFirstMs[k]);
            s.second[k] = samples (kSecondMs[k]);
            s.early[k] = samples (kEarlyMs[k]);
            s.late[k] = samples (kLateMs[k]);
        }
        for (std::size_t side = 0; side < 2; ++side)
            for (std::size_t k = 0; k < kPickUps; ++k)
            {
                const auto& p = kPicked[side][k];
                s.picked[side][k] = std::max (1, samples (p.at * (p.fromLate ? kLateMs : kEarlyMs)[static_cast<std::size_t> (p.part)]));
            }
        return s;
    }

    static float mixed (float old, float to, float share) noexcept { return old + (to - old) * share; }
    template <bool Careful>
    Four whole (const Ring& ring, Part part, float share) const noexcept
    {
        Four x;
        for (std::size_t k = 0; k < kParts; ++k)
        {
            x[k] = ring.at<Careful> (static_cast<int> (k), (now_.*part)[k]);
            if (share < 1) x[k] = mixed (ring.at<Careful> (static_cast<int> (k), (was_.*part)[k]), x[k], share);
        }
        return x;
    }
    template <bool Careful>
    static float between (const Ring& ring, int part, int length, float sway) noexcept
    {
        const int more = static_cast<int> (sway), at = length + more;
        const float t = sway - static_cast<float> (more);
        const float a = ring.at<Careful> (part, at - 1), b = ring.at<Careful> (part, at), c = ring.at<Careful> (part, at + 1), d = ring.at<Careful> (part, at + 2);
        return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }
    template <bool Careful>
    void allPass (Ring& ring, Four& x, float g, Part part, const Four& sway, float share) const noexcept
    {
        Four kept;
        for (std::size_t k = 0; k < kParts; ++k)
        {
            float d = between<Careful> (ring, static_cast<int> (k), (now_.*part)[k], sway[k]);
            if (share < 1) d = mixed (between<Careful> (ring, static_cast<int> (k), (was_.*part)[k], sway[k]), d, share);
            kept[k] = x[k] + g * d;
            x[k] = d - g * kept[k];
        }
        ring.push (kept.data());
    }
    template <bool Careful>
    float pickedUp (std::size_t side, const Shape& s) const noexcept
    {
        float sum = 0;
        for (std::size_t k = 0; k < kPickUps; ++k)
        {
            const auto& p = kPicked[side][k];
            sum += p.gain * (p.fromLate ? late_ : early_).template at<Careful> (p.part, s.picked[side][k]);
        }
        return sum;
    }

    void clearFilters() noexcept
    {
        thin_.clear();
        for (auto& b : bandIn_) b.clear();
        bandOut_.clear();
        dull_.clear();
        in_.clear();
        out_.clear();
        bass_.fill (0.0f);
        damped_.fill (0.0f);
    }

    void tune (int samples) noexcept
    {
        for (std::size_t k = 0; k < kParts; ++k) // it goes on wandering while nobody listens
        {
            const auto go = [&] (double& turn, double hz) { turn += hz * samples / rate_; turn -= std::floor (turn); };
            go (quick_[k], kQuickHz[k]);
            go (slow_[k], kSlowHz[k]);
        }
        if (samples > 0)
        {
            idle_ = peak_ < kNothing ? idle_ + samples : 0;
            peak_ = 0;
            if (idle_ > longest_)
            {
                if (idle_ <= longest_ + samples) clearFilters();
                fading_ = 1;
                if (changed()) now_ = shape();
                dry_.go (addedDry (knobs_[Blend]), samples);
                return;
            }
            if (fading_ >= 1 && changed()) { was_ = now_; now_ = shape(); fading_ = 0; }
        }

        const std::array<double, 3> is { knobs_[Decay], knobs_[Tone], now_.size };
        const auto per = static_cast<float> (samples > 0 ? 1.0 / samples : 0);
        if (samples == 0 || is != lossesFor_)
        {
            lossesFor_ = is;
            // Lows last a sixth longer than the middle, and at 4 kHz it is over after the share that Tone gives.
            const double seconds = oldHallSeconds (knobs_[Decay]), highShare = 0.25 + 0.45 * knobs_[Tone], c = std::cos (2 * kPi * 4000 / rate_);
            loss_ = 0;
            for (std::size_t k = 0; k < kParts; ++k)
            {
                const double trip = (now_.first[k] + now_.second[k] + now_.early[k] + now_.late[k]) / rate_;
                const double keep = std::pow (10.0, -3 * trip / seconds);
                const double h = std::pow (10.0, -6 * trip / seconds * (1 / highShare - 1)), b = (1 - h * c) / (1 - h);
                highTo_[k] = static_cast<float> (keep);
                lowsTo_[k] = static_cast<float> (std::pow (keep, 1 / 1.17));
                darkTo_[k] = static_cast<float> (b - std::sqrt (std::max (0.0, b * b - 1)));
                loss_ += (1 - keep * keep) / kParts;
            }
            if (samples == 0) { high_ = highTo_; lows_ = lowsTo_; dark_ = darkTo_; }
        }
        for (std::size_t k = 0; k < kParts; ++k)
        {
            highStep_[k] = (highTo_[k] - high_[k]) * per;
            lowsStep_[k] = (lowsTo_[k] - lows_[k]) * per;
            darkStep_[k] = (darkTo_[k] - dark_[k]) * per;
            const double a = std::sin (2 * kPi * quick_[k]), b = std::sin (2 * kPi * slow_[k]);
            const auto to = [this] (double wave) { return static_cast<float> (1 + kSway * rate_ * (1 + wave)); };
            const float one = to (0.6 * a + 0.4 * b), two = to (0.6 * b - 0.4 * a);
            if (samples == 0) { swayFirst_[k] = one; swaySecond_[k] = two; }
            swayFirstStep_[k] = (one - swayFirst_[k]) * per;
            swaySecondStep_[k] = (two - swaySecond_[k]) * per;
        }
        into_.go (std::pow (loss_, 0.35), samples);
        if (samples == 0 || knobs_[Tone] != dullFor_)
        {
            dullFor_ = knobs_[Tone];
            dull_.go (matchedLowPass (2300 * std::exp2 (2.3 * dullFor_), 0.6, rate_), samples);
        }
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (kWet * addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Usva };
    double rate_ = 48000, fade_ = 1, fading_ = 1, longest_ = 1, loss_ = 1, dullFor_ = 0, idle_ = 0;
    Grid grid_;
    Shape now_, was_;
    Memory<float, 2> input_;
    Ring first_, early_, second_, late_;
    Four bass_ {}, damped_ {}, high_ {}, highTo_ {}, highStep_ {}, lows_ {}, lowsTo_ {}, lowsStep_ {}, dark_ {}, darkTo_ {}, darkStep_ {};
    Four swayFirst_ {}, swayFirstStep_ {}, swaySecond_ {}, swaySecondStep_ {};
    std::array<double, kParts> quick_ {}, slow_ {};
    std::array<double, 3> lossesFor_ { -1, -1, -1 };
    Ramp into_, dry_, wet_;
    Biquad thin_, bandOut_, dull_;
    std::array<Biquad, 2> bandIn_;
    Converter in_ { 1978 }, out_ { 12 };
    float peak_ = 0, split_ = 1;
};

} // namespace

std::unique_ptr<tkt::Processor> makeOldHall() { return std::make_unique<OldHall>(); }

} // namespace poljin
