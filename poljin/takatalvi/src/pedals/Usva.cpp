// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Usva.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

constexpr std::size_t kLines = 16;
using Row = std::array<float, kLines>;

/** Every value into every other, at the same power: a Hadamard matrix in four rounds of sums and differences. */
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

/** A room as sixteen delay lines that feed one another. Every line is fed by sixteen reflections of the
    playing, so the room is dense from the first moment on, and the lines together are long enough that no
    single tone stands out of the tail. The lowest octaves stay out of it.

    Frozen: the lines stop losing anything and nothing more gets in. What was ringing goes on until the
    switch is turned back. If nothing was ringing, the next thing played is caught first. */
class Usva final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Usva&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        input_.prepare (static_cast<int> ((kLongestWait + kTaps.back() * 0.001 + 0.002) * sampleRate));
        std::size_t frames = 16;
        while (frames < static_cast<std::size_t> ((kMs.back() * 0.001 + 0.002) * sampleRate)) frames *= 2;
        if (ring_.size() != frames * kLines) ring_.assign (frames * kLines, 0.0f);
        written_ = frames; // so that reset() reaches all of it
        frames = 16;
        while (frames < static_cast<std::size_t> (0.030 * sampleRate)) frames *= 2;
        if (spread_.size() != frames * kLines) spread_.assign (frames * kLines, 0.0f);
        thin1_.c = highPass (140, 0.7, sampleRate);
        fade_ = 1 / (0.060 * sampleRate);
        heard_ = perSample (0.040, sampleRate / Grid::kStep);
        forget_ = fromDb (-3.0 * Grid::kStep / sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        input_.clear();
        std::fill_n (ring_.begin(), static_cast<std::ptrdiff_t> (std::min (written_ * kLines, ring_.size())), 0.0f);
        std::fill_n (spread_.begin(), static_cast<std::ptrdiff_t> (std::min (written_ * kLines, spread_.size())), 0.0f);
        written_ = 0;
        thin1_.clear();
        dull_.clear();
        low_.fill (0.0f);
        grid_ = {};
        turn_.fill (0.0);
        hold_ = 0;
        held_ = false;
        inTank_ = coming_ = loudest_ = out_ = tankNow_ = comingNow_ = outNow_ = 0;
        fading_ = 1;
        now_ = was_ = shape();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        const std::size_t mask = ring_.size() / kLines - 1, spreadMask = spread_.size() / kLines - 1;
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), in = thin1_ (x);
            input_.push (in);
            comingNow_ += std::max (std::abs (in.left()), std::abs (in.right()));

            // Sixteen reflections of the playing. Mixed, set apart from one another once more and mixed again they are 256.
            fading_ = std::min (1.0, fading_ + fade_);
            alignas (16) Row first, line;
            faded (first, [this] (const Shape& s, Row& x) { readInput (s, x); });
            mix (first);
            std::copy (first.begin(), first.end(), spread_.begin() + static_cast<std::ptrdiff_t> ((written_ & spreadMask) * kLines));
            faded (first, [this, spreadMask] (const Shape& s, Row& x) { readSpread (s, spreadMask, x); });
            mix (first);

            // What each line gives now
            for (std::size_t k = 0; k < kLines; ++k) sway_[k] += swayStep_[k];
            faded (line, [this, mask] (const Shape& s, Row& x) { readLines (s, mask, x); });

            // Out: the first reflections and the lines, each side with signs of its own
            float left = 0, right = 0, leftFirst = 0, rightFirst = 0;
            for (std::size_t k = 0; k < kLines; ++k)
            {
                left += line[k] * kLeft[k];
                right += line[k] * kRight[k];
                leftFirst += first[k] * kRight[k];
                rightFirst += first[k] * kLeft[k];
            }
            const double share = first_.next();
            const D2 wet = dull_ (D2 (left + share * leftFirst, right + share * rightFirst));

            // Round again: darker, weaker, mixed, and with the new sound on top
            const auto into = static_cast<float> (into_.next());
            float power = 0;
            for (std::size_t k = 0; k < kLines; ++k)
            {
                keep_[k] += keepStep_[k];
                dark_[k] += darkStep_[k];
                low_[k] = line[k] + (low_[k] - line[k]) * dark_[k];
                line[k] = low_[k] * keep_[k];
                power += line[k] * line[k];
            }
            tankNow_ += power;
            mix (line);
            float* to = ring_.data() + (written_ & mask) * kLines;
            for (std::size_t k = 0; k < kLines; ++k) to[k] = line[k] + first[k] * into;
            ++written_;

            outNow_ += (wet * wet).left() + (wet * wet).right();
            const D2 y = x * D2 (dry_.next()) + wet * D2 (wet_.next() * drone_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Size, Decay, Tone, Delay, Blend };
    static constexpr double kLongestWait = 0.120;
    // Lengths in ms of the largest room. No two have a simple ratio.
    static constexpr std::array<double, kLines> kMs { 51.3, 55.9, 59.7, 63.1, 67.9, 71.3, 76.1, 79.9, 84.7, 89.3, 94.1, 98.9, 104.3, 110.9, 117.1, 123.7 };
    static constexpr std::array<double, kLines> kTaps { 0.9, 2.1, 3.7, 5.9, 7.3, 9.1, 11.9, 13.1, 15.7, 17.9, 20.3, 22.1, 25.7, 28.1, 31.3, 34.7 };
    static constexpr std::array<double, kLines> kSpread { 13.1, 0.7, 22.7, 8.3, 28.7, 4.3, 17.3, 11.9, 2.9, 24.7, 9.7, 19.1, 6.1, 26.9, 15.7, 21.1 };
    // Two rows that have nothing in common with each other
    static constexpr Row kLeft { 1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, -1, 1 };
    static constexpr Row kRight { 1, -1, -1, 1, 1, -1, -1, 1, -1, 1, 1, 1, -1, -1, -1, -1 };

    /** The lengths of a room, in whole samples. */
    struct Shape
    {
        double size = -1, wait = -1;
        std::array<int, kLines> line {}, tap {}, spread {};
        bool operator== (const Shape& o) const noexcept { return size == o.size && wait == o.wait; }
    };
    Shape shape() const noexcept
    {
        Shape s;
        s.size = knobs_.target (Size);
        s.wait = knobs_.target (Delay);
        const double scale = 0.13 * std::exp2 (2.943 * s.size), lines = 0.2 * std::exp2 (2.322 * s.size), wait = kLongestWait * std::pow (s.wait, 1.2);
        for (std::size_t k = 0; k < kLines; ++k)
        {
            s.line[k] = static_cast<int> (std::lround (0.001 * kMs[k] * lines * rate_));
            s.tap[k] = static_cast<int> (std::lround ((wait + 0.001 * kTaps[k] * scale) * rate_));
            s.spread[k] = static_cast<int> (std::lround (0.001 * kSpread[k] * scale * rate_));
        }
        return s;
    }

    /** Reads with the lengths of the room, or on the way from one size to another with both. The way is straight,
        so that the loop never gains. */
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
    void readInput (const Shape& s, Row& x) const noexcept
    {
        const auto newest = input_.written() - 1;
        for (std::size_t k = 0; k < kLines; k += 2)
        {
            x[k] = static_cast<float> (input_.at (newest - s.tap[k]).left());
            x[k + 1] = static_cast<float> (input_.at (newest - s.tap[k + 1]).right());
        }
    }
    void readSpread (const Shape& s, std::size_t mask, Row& x) const noexcept
    {
        for (std::size_t k = 0; k < kLines; ++k) x[k] = spread_[((written_ - static_cast<std::size_t> (s.spread[k])) & mask) * kLines + k];
    }
    void readLines (const Shape& s, std::size_t mask, Row& x) const noexcept
    {
        for (std::size_t k = 0; k < kLines; ++k)
        {
            const float late = sway_[k];
            const auto whole = static_cast<int> (late);
            const float part = late - static_cast<float> (whole);
            const std::size_t at = written_ - static_cast<std::size_t> (s.line[k] + whole);
            const float a = ring_[(at & mask) * kLines + k], b = ring_[((at - 1) & mask) * kLines + k];
            x[k] = a + (b - a) * part;
        }
    }

    void tune (int samples) noexcept
    {
        // How much is in the lines, how much is coming in, and the loudest of the last seconds
        if (samples > 0)
        {
            inTank_ += (tankNow_ / (samples * static_cast<double> (kLines)) - inTank_) * heard_;
            coming_ += (comingNow_ / samples - coming_) * heard_;
            if (! held_) loudest_ = std::max (coming_, loudest_ * forget_);
            out_ += (0.5 * outNow_ / samples - out_) * 0.1 * heard_;
            tankNow_ = comingNow_ = outNow_ = 0;
        }
        const bool frozen = knobs_.mode() == 1;
        if (! frozen) held_ = false;
        else if (! held_) held_ = std::sqrt (inTank_) > kEnough * loudest_ && loudest_ > 0.0015;
        const bool catching = frozen && ! held_;
        // A sound that was caught late in its fall comes up to the level of the playing before it, and a loud one goes down.
        const double even = held_ && hold_ == 1 ? std::clamp (kDrone * loudest_ / std::sqrt (out_ + 1.0e-12), 0.4, 4.0) : 1.0;
        drone_.go (samples > 0 ? drone_.to + (even - drone_.to) * 0.1 * heard_ : 1.0, samples);
        hold_ = std::clamp (hold_ + (held_ ? samples * fade_ : -samples * fade_), 0.0, 1.0);

        if (fading_ >= 1 && hold_ == 0 && samples > 0)
            if (const auto next = shape(); ! (next == now_)) { was_ = now_; now_ = next; fading_ = 0; }

        // Losses. High tones die sooner: at 4 kHz after a share of the time that Tone gives.
        const double seconds = catching ? 20 : 0.2 * std::exp2 (6.6 * knobs_[Decay]), highShare = 0.15 + 0.6 * knobs_[Tone];
        const double c = std::cos (2 * kPi * 4000 / rate_), per = samples > 0 ? 1.0 / samples : 0;
        double loss = 0;
        for (std::size_t k = 0; k < kLines; ++k)
        {
            const double length = now_.line[k] / rate_;
            double keep = std::pow (10.0, -3 * length / seconds);
            const double h = std::pow (10.0, -6 * length / seconds * (1 / highShare - 1)), b = (1 - h * c) / (1 - h);
            double dark = b - std::sqrt (std::max (0.0, b * b - 1));
            loss += (1 - keep * keep) / kLines;
            keep += (1 - keep) * hold_;
            dark *= 1 - hold_;
            if (samples == 0 || hold_ == 1) { keep_[k] = static_cast<float> (keep); dark_[k] = static_cast<float> (dark); keepStep_[k] = darkStep_[k] = 0; }
            else
            {
                keepStep_[k] = static_cast<float> ((keep - keep_[k]) * per);
                darkStep_[k] = static_cast<float> ((dark - dark_[k]) * per);
            }
        }
        // A long tail would pile up under a riff, so less goes into it.
        into_.go ((1 - hold_) * std::pow (loss, 0.35), samples);
        first_.go ((1 - hold_) * 0.5, samples);

        // A slow sway keeps long tails from standing still. A held sound is read at whole samples, or it would fade.
        const double reach = 0.00012 * rate_ * std::clamp ((seconds - 1) / 3, 0.0, 1.0) * (1 - hold_);
        for (std::size_t k = 0; k < turn_.size(); ++k)
        {
            turn_[k] += (0.11 + 0.073 * static_cast<double> (k)) * Grid::kStep / rate_;
            turn_[k] -= std::floor (turn_[k]);
        }
        for (std::size_t k = 0; k < kLines; ++k)
        {
            const double to = reach * (1 + std::sin (2 * kPi * (turn_[k % 4] + 0.25 * static_cast<double> (k / 4))));
            if (samples == 0 || (hold_ == 1 && to == 0)) { sway_[k] = static_cast<float> (to); swayStep_[k] = 0; }
            else swayStep_[k] = static_cast<float> ((to - sway_[k]) * per);
        }

        dull_.go (matchedLowPass (1500 * std::exp2 (3.2 * knobs_[Tone]), 0.6, rate_), samples);
        dry_.go (addedDry (knobs_[Blend]), samples);
        wet_.go (kWet * addedWet (knobs_[Blend]), samples);
    }

    static constexpr double kEnough = 0.1, kDrone = 2.4, kWet = 0.23;

    Knobs knobs_ { PedalType::Usva };
    double rate_ = 48000, fade_ = 1, fading_ = 1, heard_ = 1, forget_ = 1;
    double hold_ = 0, inTank_ = 0, coming_ = 0, loudest_ = 0, out_ = 0, tankNow_ = 0, comingNow_ = 0, outNow_ = 0;
    bool held_ = false;
    Grid grid_;
    Shape now_, was_;
    Tape input_;
    std::vector<float> ring_, spread_; // sixteen samples side by side, one of each line
    std::size_t written_ = 0;
    alignas (16) Row low_ {}, keep_ {}, keepStep_ {}, dark_ {}, darkStep_ {}, sway_ {}, swayStep_ {};
    std::array<double, 4> turn_ {};
    Ramp into_, first_, dry_, wet_, drone_;
    Biquad thin1_, dull_;
};

} // namespace

std::unique_ptr<Processor> makeUsva() { return std::make_unique<Usva>(); }

} // namespace tkt
