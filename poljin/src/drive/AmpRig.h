#pragma once
// After an idea from Takatalvi's core/src/tone/Rig.h: knobs that slide and a circuit that runs at a finer rate.
#include "Amps.h"
#include <pedals/DriveTools.h>
#include <tone/Rig.h>

namespace poljin::drive {

/** Runs a circuit at 176.4 kHz or more. The filters are minimum phase and wait for nothing, so a plain delay makes up for
    the rest of what the other amps, whose filters are linear phase, take. */
class AmpFine
{
    using D2 = tkt::tone::D2;

public:
    void prepare (double rate) noexcept
    {
        fine_.prepare (rate);
        tkt::tone::Fine other;
        other.prepare (rate);
        latency_ = other.latency();
        wait_ = std::max (0, latency_ - (fine_.times() == 4 ? 4 : fine_.times() == 2 ? 2 : 0)); // what the filters take in the middle of the range
        clear();
    }
    void clear() noexcept { fine_.clear(); line_.fill (D2 (0.0)); at_ = 0; }
    double rate() const noexcept { return fine_.rate(); }
    int times() const noexcept { return fine_.times(); }
    int latency() const noexcept { return latency_; }
    template <typename Step>
    D2 operator() (D2 x, Step&& step) noexcept
    {
        if (wait_ > 0)
        {
            std::swap (x, line_[static_cast<std::size_t> (at_)]);
            if (++at_ == wait_) at_ = 0;
        }
        return fine_ (x, step);
    }

private:
    tkt::drive::DriveFine fine_;
    std::array<D2, 32> line_ {};
    int at_ = 0, wait_ = 0, latency_ = 0;
};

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
    AmpFine fine_;
    tkt::tone::Grid grid_;
    tkt::tone::Knobs<static_cast<std::size_t> (kNumAmpKnobs)> knobs_ { Circuit::kDefaults };
    Circuit circuit_;
};

} // namespace poljin::drive
