// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Napa.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "SpaceKit.h"

namespace tkt {
using namespace space;

namespace {

/** One zero over one pole that follow the analogue curve up to the top of the range, unlike a bilinear
    design: both sides of the shelf are matched at 0 Hz and near the end of the range. */
Coefs matchedShelf (double hz, double db, double rate) noexcept
{
    const double half = 0.45, bend = 1 - std::cos (2 * kPi * half);
    // 1 + (f / corner)² as |1 + b z^-1|² / (1 + b)² = 1 + c (1 - cos w), with c = -2b / (1 + b)²
    const auto place = [&] (double corner)
    {
        const double c = half * rate / corner * (half * rate / corner) / bend;
        return -c / (c + 1 + std::sqrt (2 * c + 1));
    };
    const double g = fromDb (db / 2), zero = place (hz / g), pole = place (hz * g), k = (1 + pole) / (1 + zero);
    return { k, k * zero, 0, pole, 0 };
}

/** A steep low cut that keeps a little thump at its corner, then four broad bands. */
class Napa final : public Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Napa&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        used_.fill (-1);
        grid_ = {};
        for (auto* b : { &cut1_, &cut2_, &low_, &mud_, &bite_, &high_ }) b->clear();
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }

    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            D2 y = x + (cut2_ (cut1_ (x)) - x) * D2 (cutting_.next());
            y = high_ (bite_ (mud_ (low_ (y)))) * D2 (level_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    enum { Cut, Low, Mud, Bite, High, Level };

    void tune (int samples) noexcept
    {
        const auto turned = [this] (int k)
        {
            auto& was = used_[static_cast<std::size_t> (k)];
            return was != knobs_[k] && (was = knobs_[k], true);
        };
        const auto gain = [this] (int k) { return 2 * kMost * knobs_[k] - kMost; };
        if (turned (Cut))
        {
            // On its first few degrees the knob brings in a cut that is still under the lowest string, so that off is off.
            cutting_.go (std::min (1.0, 25 * knobs_[Cut]), samples);
            const double hz = 24 * std::exp2 (3.7 * knobs_[Cut]);
            cut1_.go (highPass (hz, 0.56, rate_), samples);
            cut2_.go (highPass (hz, 1.5, rate_), samples);
        }
        if (turned (Low)) low_.go (lowShelf (115, gain (Low), rate_), samples);
        if (turned (Mud)) mud_.go (bell (340, gain (Mud), 0.8, rate_), samples);
        if (turned (Bite)) bite_.go (matchedBell (2100, gain (Bite), 0.7, rate_), samples);
        if (turned (High)) high_.go (matchedShelf (4800, 1.25 * gain (High), rate_), samples);
        if (turned (Level)) level_.go (fromDb (gain (Level)), samples);
    }

    static constexpr double kMost = 12; // dB either way

    Knobs knobs_ { PedalType::Napa };
    double rate_ = 48000;
    Grid grid_;
    std::array<double, kMaxKnobs> used_ {};
    Biquad cut1_, cut2_, low_, mud_, bite_, high_;
    Ramp cutting_, level_;
};

} // namespace

std::unique_ptr<Processor> makeNapa() { return std::make_unique<Napa>(); }

} // namespace tkt
