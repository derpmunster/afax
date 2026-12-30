// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Avanto.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

/** One resonant filter that keeps the bottom and lets some of the top leak, so it speaks like a wah without
    thinning the low string. Frequency is where it rests, by hand, and its lowest point when it moves. All
    movement is counted in octaves and slides, whichever hand moves it.

    By hand, Speed is how quickly it goes after the knob, and Amount has nothing to do.
    Playing: the clean strings open it, Speed is how soon it falls shut again.
    In time: it is widest open on the beat, and Speed picks the division. */
class Avanto final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Avanto&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        clock_.prepare (sampleRate);
        touch_.prepare (sampleRate, 0.002, 0.1);
        quick_ = perSample (0.0025, sampleRate);
        lead_ = 0.0025 * sampleRate + Grid::kStep; // how late the filter follows, taken off again when it follows the song
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        clock_.reset();
        touch_.reset();
        grid_ = {};
        one_ = two_ = D2 (0.0);
        place_ = knobs_[Frequency] * kSpan;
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
            const double played = touch_ (context.clean[i]);
            switch (knobs_.mode())
            {
                case ByHand:  place_ += (kSpan * knobs_.target (Frequency) - place_) * hand_; break;
                case Playing: place_ += (kSpan * knobs_[Frequency] + kReach * knobs_[Amount] * played - place_) * quick_; break;
                default:
                {
                    const double beats = division (kDivisions, knobs_.target (Speed)), turns = (clock_.now() + lead_ * clock_.step()) / beats;
                    const double open = 0.5 + 0.5 * std::cos (2 * kPi * (turns - std::floor (turns)));
                    place_ += (kSpan * knobs_[Frequency] + kReach * knobs_[Amount] * open - place_) * quick_;
                }
            }
            clock_.next();
            if (grid_()) tune (Grid::kStep);

            // A state-variable filter, solved for each sample, so it stays in place however fast it is moved.
            const D2 x (tame (l[i]), tame (r[i]));
            const double g = g_.next(), k = k_.next(), a1 = 1 / (1 + g * (g + k)), a2 = g * a1;
            const D2 v3 = x - two_, v1 = D2 (a1) * one_ + D2 (a2) * v3, v2 = two_ + D2 (a2) * one_ + D2 (g * a2) * v3;
            one_ = D2 (2) * v1 - one_;
            two_ = D2 (2) * v2 - two_;
            const D2 rest = x - D2 (k) * v1 - v2;
            const D2 y = x + ((v2 + D2 (kLeak) * v1 + D2 (top_.next()) * rest) * D2 (level_.next()) - x) * D2 (knobs_[Blend]);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Frequency, Peak, Amount, Speed, Blend };
    enum { ByHand, Playing };
    static constexpr double kLowest = 160, kSpan = 5.7, kReach = 4, kLeak = 0.7, kRoom = 4;
    static constexpr std::array<double, 9> kDivisions { 8, 4, 2, 1.5, 1, 0.75, 0.5, 1.0 / 3, 0.25 };

    /** This kind of filter gives up too early near the end of the range, the more so at a low host rate. The
        share of the high-pass that brings the level at 9 kHz most of the way, which suits the octaves under it. */
    double missingTop (double hz, double damping) const noexcept
    {
        const auto parts = [&] (double w) { return std::array { 1 - w * w, damping * w, kLeak * w }; }; // the filter is (1 + j c) / (a + j b)
        const double w = 9000 / hz, v = std::tan (kPi * std::min (9000.0, 0.4 * rate_) / rate_) / std::tan (kPi * hz / rate_);
        const auto [a, b, c] = parts (w);
        const auto [p, q, r] = parts (v);
        // |1 + j r - m v²|² = goal, for the m nearest to nothing
        const double goal = (1 + c * c) / (a * a + b * b) * (p * p + q * q), inside = goal - r * r;
        return inside > 0 ? std::clamp ((1 - std::sqrt (inside)) / (v * v), -0.5, 0.5) * 0.75 : 0.0;
    }

    void tune (int samples) noexcept
    {
        const double speed = knobs_[Speed];
        hand_ = perSample (0.250 * std::exp2 (-6 * speed), rate_);
        touch_.release (0.400 * std::exp2 (-4 * speed));
        const double hz = std::min (kLowest * std::exp2 (place_), 0.42 * rate_);
        g_.go (std::tan (kPi * hz / rate_), samples);
        const double damping = 1.2 * std::exp2 (-3.2 * knobs_[Peak]);
        k_.go (damping, samples);
        top_.go (missingTop (hz, damping), samples);
        level_.go (fromDb (-kRoom * knobs_[Peak] * knobs_[Peak]), samples); // the peak grows, the rest makes room for it
    }

    Knobs knobs_ { PedalType::Avanto };
    SongClock clock_;
    Touch touch_;
    double rate_ = 48000, quick_ = 1, hand_ = 1, lead_ = 0, place_ = 0;
    Grid grid_;
    Ramp g_, k_, top_, level_;
    D2 one_, two_;
};

} // namespace

std::unique_ptr<Processor> makeAvanto() { return std::make_unique<Avanto>(); }

} // namespace tkt
