// Copied from github.com/derpmunster/takatalvi, core/src/tone/Rig.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "Filters.h"
#include <tkt/Processor.h>

namespace tkt::tone {

/** A value that sets off softly and arrives softly, in about 30 ms. Slide has a corner where it sets off, which a clean
    or an evenly driven sound does not hide. */
class Glide
{
public:
    void prepare (double rate) noexcept { k_ = perSample (0.005, rate); }
    void aim (double x) noexcept { target_ = x; }
    void snap() noexcept { now_ = half_ = target_; }
    double next() noexcept
    {
        half_ += (target_ - half_) * k_;
        now_ += (half_ - now_) * k_;
        if (std::abs (target_ - now_) + std::abs (target_ - half_) < 1.0e-6) now_ = half_ = target_;
        return now_;
    }
    double now() const noexcept { return now_; }

private:
    double now_ = 0, half_ = 0, target_ = 0, k_ = 1;
};

/** The knobs of a rig on their way to where the host wants them. */
template <std::size_t Count>
class Knobs
{
public:
    explicit Knobs (const std::array<double, Count>& defaults) noexcept : param_ (defaults) {}
    void prepare (double rate) noexcept { for (auto& s : slide_) s.prepare (rate); }
    void reset() noexcept
    {
        for (std::size_t i = 0; i < Count; ++i) { slide_[i].aim (param_[i]); slide_[i].snap(); }
        used_.fill (-1);
    }
    void set (int index, float normalised) noexcept
    {
        if (index < 0 || index >= static_cast<int> (Count)) return;
        const auto i = static_cast<std::size_t> (index);
        if (readParam (normalised, param_[i])) slide_[i].aim (param_[i]);
    }
    void next() noexcept { for (auto& s : slide_) s.next(); }

    double now (std::size_t i) const noexcept { return slide_[i].now(); }
    /** -span to +span. */
    double around (std::size_t i, double span) const noexcept { return span * (2 * now (i) - 1); }
    /** Whether the knob has moved since this was last asked. */
    bool turned (std::size_t i) noexcept
    {
        if (used_[i] == now (i)) return false;
        used_[i] = now (i);
        return true;
    }

private:
    std::array<double, Count> param_, used_ {};
    std::array<Glide, Count> slide_ {};
};

/** What the amps and bass rigs have in common: knobs that slide, and a circuit that runs at the fine rate, so
    all of them are equally late. A circuit has

        static constexpr std::array<double, N> kDefaults
        void prepare (double rate, double fineRate)
        void clear() noexcept
        void hurry (bool) noexcept                      see Processor
        void tune (Knobs<N>&, int samples) noexcept     to where the knobs are, in so many fine samples
        double open (float clean) noexcept              its gate, once for each sample of the host
        D2 step (D2) noexcept                           one fine sample */
template <typename Circuit>
class Rig final : public Processor
{
public:
    void prepare (double sampleRate, int) override
    {
        fine_.prepare (sampleRate);
        knobs_.prepare (sampleRate);
        circuit_.prepare (sampleRate, fine_.rate());
        reset();
    }
    void reset() noexcept override
    {
        knobs_.reset();
        grid_ = {};
        fine_.clear();
        circuit_.clear();
        circuit_.tune (knobs_, 0);
    }
    void hurry (bool on) noexcept override { circuit_.hurry (on); }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) circuit_.tune (knobs_, Grid::kStep * fine_.times());
            const double open = circuit_.open (context.clean[i]);
            const D2 y = fine_ (D2 (tame (l[i]), tame (r[i])) * D2 (open), [this] (D2 x) { return circuit_.step (x); });
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return fine_.latency(); }

private:
    Fine fine_;
    Grid grid_;
    Knobs<Circuit::kDefaults.size()> knobs_ { Circuit::kDefaults };
    Circuit circuit_;
};

/** The gain that keeps a sound of level `level` as loud through settled() as it was, however hard it is driven. */
inline double keepLevel (double gain, double level) noexcept { return std::sqrt (1 + gain * gain * level * level) / gain; }

} // namespace tkt::tone
