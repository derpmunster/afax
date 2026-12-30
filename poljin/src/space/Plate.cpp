// Sixteen lines that feed one another through a Hadamard matrix, as in Takatalvi's pedals/Usva.cpp, whose knobs and tools
// (pedals/SpaceKit.h) it shares. The way in, the lengths, the movement and the losses are Plate's own.
#include "Memory.h"
#include "Space.h"
#include "engine/SlowTwin.h"
#include "pedals/SpaceKit.h"

namespace poljin {
using namespace tkt::space;

namespace {

constexpr std::size_t kLines = 16;
using Row = std::array<float, kLines>;

/** Every value into every other, at the same power. */
void mix (Row& x) noexcept
{
    alignas (16) Row y;
    const auto round = [] (const Row& from, Row& to) noexcept
    {
        for (std::size_t i = 0; i < kLines / 2; ++i) to[i] = from[2 * i] + from[2 * i + 1];
        for (std::size_t i = 0; i < kLines / 2; ++i) to[kLines / 2 + i] = from[2 * i] - from[2 * i + 1];
    };
    round (x, y);
    round (y, x);
    round (x, y);
    round (y, x);
    for (auto& v : x) v *= 0.25f;
}

using Lines = Memory<float, static_cast<int> (kLines)>;

/** A sheet of steel in a frame: dense from its first milliseconds, without any single reflection, open at the top, and
    able to ring for half a minute.

    The playing goes through four rounds of sixteen delays, each round mixed into all the others: 65536
    reflections, which swell and pass over into the tail within some 50 ms. There is no loop in that, so nothing in it can
    ring. The tail is in sixteen long lines whose lengths wander, each at its own pace and so little that no
    pitch is heard to move, but enough that no tone stays the strongest for long.

    Real steel also carries highs faster than lows. That is left out: delays that depend on the frequency are not used
    here until the patent named in docs/prompts/POLJIN.md for the spring has been read. */
class Plate final : public tkt::Processor, public SlowTwin
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Plate&> (other); return true; }
    bool startCopyFrom (const Processor& other) noexcept override
    {
        input_.copySlowly();
        for (auto* lines : all()) lines->copySlowly();
        return copyStateFrom (other);
    }
    void finishCopy() noexcept override
    {
        input_.finishCopy();
        for (auto* lines : all()) lines->finishCopy();
    }

    void prepare (double sampleRate, int maxBlock) override
    {
        const auto room = [=] (double seconds) { return static_cast<int> ((seconds + 0.002) * sampleRate) + 8; };
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        input_.prepare (room (kLongestWait + 0.001 * kTaps.back() * kLargest), maxBlock, sampleRate);
        second_.prepare (room (0.001 * 20 * kLargest), maxBlock, sampleRate);
        fourth_.prepare (room (0.001 * 8 * kLargest), maxBlock, sampleRate);
        third_.prepare (room (0.001 * 32 * kLargest), maxBlock, sampleRate);
        ring_.prepare (room (0.001 * kMs.back() * kLargest + 4 * kSway), maxBlock, sampleRate);
        thin_.c = highPass (110, 0.7, sampleRate);
        fade_ = 1 / (0.060 * sampleRate);
        longest_ = 0.5 * sampleRate; // more than all the lines on the way
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        input_.clear();
        for (auto* lines : all()) lines->clear();
        clearFilters();
        grid_ = {};
        turn_.fill (0.0);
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
        for (auto* lines : all()) { lines->goOnCopying (n); plain = plain && lines->plain(); }
        if (plain) play<false> (l, r, n);
        else       play<true> (l, r, n);
    }
    int latencySamples() const noexcept override { return 0; }

private:
    std::array<Lines*, 4> all() noexcept { return { &second_, &third_, &fourth_, &ring_ }; }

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
            const D2 in = thin_ (x);
            const std::array<float, 2> both { static_cast<float> (in.left()), static_cast<float> (in.right()) };
            input_.push (both.data());

            fading_ = std::min (1.0, fading_ + fade_);
            alignas (16) Row first, line;
            faded (first, [this] (const Shape& s, Row& to) { readInput<Careful> (s, to); });
            mix (first);
            second_.push (first.data());
            faded (first, [this] (const Shape& s, Row& to) { for (std::size_t k = 0; k < kLines; ++k) to[k] = second_.at<Careful> (static_cast<int> (k), s.second[k]); });
            mix (first);
            third_.push (first.data());
            faded (first, [this] (const Shape& s, Row& to) { for (std::size_t k = 0; k < kLines; ++k) to[k] = third_.at<Careful> (static_cast<int> (k), s.third[k]); });
            mix (first);
            fourth_.push (first.data());
            faded (first, [this] (const Shape& s, Row& to) { for (std::size_t k = 0; k < kLines; ++k) to[k] = fourth_.at<Careful> (static_cast<int> (k), s.fourth[k]); });
            mix (first);

            for (std::size_t k = 0; k < kLines; ++k) sway_[k] += swayStep_[k];
            faded (line, [this] (const Shape& s, Row& to) { readLines<Careful> (s, to); });

            float left = 0, right = 0, leftFirst = 0, rightFirst = 0, most = 0;
            for (std::size_t k = 0; k < kLines; ++k)
            {
                left += line[k] * kLeft[k];
                right += line[k] * kRight[k];
                leftFirst += first[k] * kRight[k];
                rightFirst += first[k] * kLeft[k];
            }
            for (std::size_t k = 0; k < kLines; ++k) most = std::max (most, std::abs (line[k]) + std::abs (first[k]));
            peak_ = std::max ({ peak_, loud, most });
            const double share = first_.next();
            // A tenth of the other side: the tail is wide, and still doesn't get thin where left and right are added up.
            const D2 wide (left + share * leftFirst, right + share * rightFirst);
            const D2 wet = dull_ (wide + D2 (wide.right(), wide.left()) * D2 (0.1));

            const auto into = static_cast<float> (into_.next());
            for (std::size_t k = 0; k < kLines; ++k)
            {
                keep_[k] += keepStep_[k];
                dark_[k] += darkStep_[k];
                low_[k] = line[k] + (low_[k] - line[k]) * dark_[k];
                line[k] = low_[k] * keep_[k];
            }
            mix (line);
            for (std::size_t k = 0; k < kLines; ++k) line[k] += first[k] * into;
            ring_.push (line.data());

            const D2 y = x * D2 (dry) + wet * D2 (wet_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

    enum { Size, Decay, Tone, Delay, Blend };
    static constexpr double kLongestWait = 0.120; // as in Room
    static constexpr double kLargest = 1.2;       // of the lengths below, with Size all the way up
    static constexpr double kSway = 0.00022;      // seconds
    static constexpr double kWet = 0.18;
    static constexpr float kNothing = 1.0e-7f;    // -140 dBFS
    // Lengths in ms. No two have a simple ratio.
    static constexpr std::array<double, kLines> kMs { 23.9, 29.3, 37.1, 43.7, 53.3, 61.1, 71.9, 79.7, 89.3, 97.9, 107.3, 115.1, 124.7, 132.1, 140.3, 147.7 };
    static constexpr std::array<double, kLines> kTaps { 0.0, 0.31, 0.83, 1.27, 1.61, 2.23, 2.71, 3.37, 3.79, 4.43, 5.03, 5.59, 6.31, 6.89, 7.57, 8.11 };
    static constexpr std::array<double, kLines> kSecond { 7.9, 0.2, 14.3, 3.7, 18.7, 1.9, 10.9, 5.3, 0.9, 16.1, 4.7, 12.7, 2.9, 17.3, 9.1, 19.9 };
    static constexpr std::array<double, kLines> kThird { 0.1, 12.1, 4.3, 26.9, 8.9, 21.1, 1.7, 16.9, 30.7, 6.7, 23.3, 2.9, 18.1, 10.3, 28.7, 14.3 };
    static constexpr std::array<double, kLines> kFourth { 2.3, 5.9, 0.7, 4.1, 0.1, 6.7, 3.1, 1.3, 5.3, 1.7, 7.1, 0.4, 3.7, 6.1, 2.9, 4.7 };
    // Two rows that have nothing in common with each other
    static constexpr Row kLeft { 1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, -1, 1 };
    static constexpr Row kRight { 1, -1, -1, 1, 1, -1, -1, 1, -1, 1, 1, 1, -1, -1, -1, -1 };

    /** The lengths, in whole samples. */
    struct Shape
    {
        double size = -1, wait = -1;
        std::array<int, kLines> line {}, tap {}, second {}, third {}, fourth {};
    };
    bool changed() const noexcept { return now_.size != knobs_.target (Size) || now_.wait != knobs_.target (Delay); }
    Shape shape() const noexcept
    {
        Shape s;
        s.size = knobs_.target (Size);
        s.wait = knobs_.target (Delay);
        const double scale = 0.001 * rate_ * 0.65 * std::exp2 (0.8845 * s.size), early = 0.001 * rate_ * (0.5 + 0.35 * s.size), wait = kLongestWait * std::pow (s.wait, 1.2) * rate_;
        const auto whole = [] (double x) { return std::max (1, static_cast<int> (std::lround (x))); };
        for (std::size_t k = 0; k < kLines; ++k)
        {
            s.line[k] = whole (kMs[k] * scale);
            s.tap[k] = static_cast<int> (std::lround (wait + kTaps[k] * early));
            s.second[k] = whole (kSecond[k] * early);
            s.third[k] = whole (kThird[k] * early);
            s.fourth[k] = whole (kFourth[k] * early);
        }
        return s;
    }

    void clearFilters() noexcept
    {
        thin_.clear();
        dull_.clear();
        low_.fill (0.0f);
    }

    /** Reads with one set of lengths, or on the way from one to another with both. The way is straight, so that the loop
        never gains. */
    template <typename Read>
    void faded (Row& x, Read&& read) const noexcept
    {
        read (now_, x);
        if (fading_ >= 1) return;
        alignas (16) Row old;
        read (was_, old);
        const auto share = static_cast<float> (fading_);
        for (std::size_t k = 0; k < kLines; ++k) x[k] = old[k] + (x[k] - old[k]) * share;
    }
    template <bool Careful>
    void readInput (const Shape& s, Row& x) const noexcept
    {
        for (std::size_t k = 0; k < kLines; k += 2)
        {
            x[k] = input_.at<Careful> (0, s.tap[k] + 1);
            x[k + 1] = input_.at<Careful> (1, s.tap[k + 1] + 1);
        }
    }
    /** Between the samples with a cubic: a straight line would take the highs out of a long tail. */
    template <bool Careful>
    void readLines (const Shape& s, Row& x) const noexcept
    {
        for (std::size_t k = 0; k < kLines; ++k)
        {
            const int channel = static_cast<int> (k), whole = static_cast<int> (sway_[k]);
            const float t = sway_[k] - static_cast<float> (whole);
            const int late = s.line[k] + whole;
            const float a = ring_.at<Careful> (channel, late - 1), b = ring_.at<Careful> (channel, late), c = ring_.at<Careful> (channel, late + 1), d = ring_.at<Careful> (channel, late + 2);
            x[k] = b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
        }
    }

    void tune (int samples) noexcept
    {
        if (samples > 0)
        {
            idle_ = peak_ < kNothing ? idle_ + samples : 0;
            peak_ = 0;
            if (idle_ > longest_)
            {
                // Nobody hears it move, and another size is there at once.
                if (idle_ <= longest_ + samples) clearFilters();
                fading_ = 1;
                if (changed()) now_ = shape();
                dry_.go (addedDry (knobs_[Blend]), samples);
                return;
            }
            if (fading_ >= 1 && changed()) { was_ = now_; now_ = shape(); fading_ = 0; }
        }

        // Losses. Decay is the time for 60 dB from the lows to the middle. High tones die sooner: at 4 kHz after a share of it
        // that Tone gives, which is larger than in Room.
        const std::array<double, 3> is { knobs_[Decay], knobs_[Tone], now_.size };
        const double per = samples > 0 ? 1.0 / samples : 0;
        if (samples == 0 || is != lossesFor_)
        {
            lossesFor_ = is;
            const double seconds = plateSeconds (knobs_[Decay]), highShare = 0.25 + 0.6 * knobs_[Tone];
            const double c = std::cos (2 * kPi * 4000 / rate_);
            loss_ = 0;
            for (std::size_t k = 0; k < kLines; ++k)
            {
                const double length = now_.line[k] / rate_;
                const double keep = std::pow (10.0, -3 * length / seconds);
                const double h = std::pow (10.0, -6 * length / seconds * (1 / highShare - 1)), b = (1 - h * c) / (1 - h);
                const double dark = b - std::sqrt (std::max (0.0, b * b - 1));
                loss_ += (1 - keep * keep) / kLines;
                keepTo_[k] = static_cast<float> (keep);
                darkTo_[k] = static_cast<float> (dark);
            }
            if (samples == 0) { keep_ = keepTo_; dark_ = darkTo_; }
        }
        for (std::size_t k = 0; k < kLines; ++k)
        {
            keepStep_[k] = (keepTo_[k] - keep_[k]) * static_cast<float> (per);
            darkStep_[k] = (darkTo_[k] - dark_[k]) * static_cast<float> (per);
        }
        // A long tail would pile up under a riff, so less goes into it.
        into_.go (std::pow (loss_, 0.35), samples);
        first_.go (0.7, samples);

        for (std::size_t k = 0; k < turn_.size(); ++k)
        {
            turn_[k] += (0.19 + 0.083 * static_cast<double> (k)) * Grid::kStep / rate_;
            turn_[k] -= std::floor (turn_[k]);
        }
        for (std::size_t k = 0; k < kLines; ++k)
        {
            const double to = 1 + kSway * rate_ * (1 + std::sin (2 * kPi * (turn_[k % 4] + 0.25 * static_cast<double> (k / 4))));
            if (samples == 0) { sway_[k] = static_cast<float> (to); swayStep_[k] = 0; }
            else swayStep_[k] = static_cast<float> ((to - sway_[k]) * per);
        }

        if (samples == 0 || knobs_[Tone] != dullFor_)
        {
            dullFor_ = knobs_[Tone];
            dull_.go (matchedLowPass (2500 * std::exp2 (2.9 * dullFor_), 0.6, rate_), samples);
        }
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (kWet * addedWet (knobs_[Blend]), samples);
    }

    Knobs knobs_ { tkt::PedalType::Usva };
    double rate_ = 48000, fade_ = 1, fading_ = 1, longest_ = 1, loss_ = 1, dullFor_ = 0, idle_ = 0;
    Grid grid_;
    Shape now_, was_;
    Memory<float, 2> input_;
    Lines second_, third_, fourth_, ring_;
    alignas (16) Row low_ {}, keep_ {}, keepTo_ {}, keepStep_ {}, dark_ {}, darkTo_ {}, darkStep_ {}, sway_ {}, swayStep_ {};
    std::array<double, 4> turn_ {};
    std::array<double, 3> lossesFor_ { -1, -1, -1 };
    Ramp into_, first_, dry_, wet_;
    Biquad thin_, dull_;
    float peak_ = 0;
};

} // namespace

std::unique_ptr<tkt::Processor> makePlate() { return std::make_unique<Plate>(); }

} // namespace poljin
