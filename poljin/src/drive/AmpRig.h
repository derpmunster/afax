#pragma once
// After an idea from Takatalvi's core/src/tone/Rig.h: knobs that slide and a circuit that runs at a finer rate.
#include "Amps.h"
#include <tone/Rig.h>

namespace poljin::drive {

/** A circuit in volts becomes an amp with Poljin's knobs, as late as all the others. */
template <typename Circuit>
class AmpRig final : public tkt::Processor
{
    using D2 = tkt::tone::D2;

public:
    void prepare (double sampleRate, int) override
    {
        fine_.prepare (sampleRate);
        knobs_.prepare (sampleRate);
        circuit_.prepare (fine_.rate());
        reset();
    }
    void reset() noexcept override
    {
        knobs_.reset();
        grid_ = {};
        fine_.clear();
        circuit_.tune (knobs_, 0);
        circuit_.clear();
    }
    void hurry (bool on) noexcept override { circuit_.hurry (on); }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }
    void process (float* l, float* r, int n, const tkt::Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) circuit_.tune (knobs_, tkt::tone::Grid::kStep * fine_.times());
            const D2 y = fine_ (D2 (tkt::tone::tame (l[i]), tkt::tone::tame (r[i])) * D2 (Circuit::kIn), [this] (D2 x) { return circuit_.step (x); }) * D2 (Circuit::kOut);
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return fine_.latency(); }
    Circuit& circuit() noexcept { return circuit_; }

private:
    tkt::tone::Fine fine_;
    tkt::tone::Grid grid_;
    tkt::tone::Knobs<static_cast<std::size_t> (kNumAmpKnobs)> knobs_ { Circuit::kDefaults };
    Circuit circuit_;
};

} // namespace poljin::drive
