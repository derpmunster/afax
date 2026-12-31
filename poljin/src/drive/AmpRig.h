#pragma once
// After an idea from Takatalvi's core/src/tone/Rig.h: knobs that slide and a circuit that runs at a finer rate.
#include "Amps.h"
#include "GainLaw.h"
#include "Lanes.h"
#include "Rest.h"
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

/** A circuit in volts becomes an amp with Poljin's knobs, as late as all the others. While both sides are the same, as
    they are until a pedal makes them differ, it works out only one. */
template <template <typename> class Circuit>
class AmpRig final : public tkt::Processor
{
    using D2 = tkt::tone::D2;
    using One = Circuit<D1>;
    using Two = Circuit<D2>;

public:
    /** `trim`: how much louder than the circuit, to stand level with the other amps. */
    AmpRig (double trim, const GainLaw& law) noexcept : law_ (law), out_ (One::kOut * trim) {}
    void prepare (double sampleRate, int) override
    {
        rest_.prepare (sampleRate);
        fine_.prepare (sampleRate);
        knobs_.prepare (sampleRate);
        one_.prepare (fine_.rate());
        two_.prepare (fine_.rate());
        patience_ = static_cast<int> (3 * sampleRate);
        settles_ = static_cast<int> (0.2 * sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.reset();
        grid_ = {};
        fine_.clear();
        turned_ = -1;
        one_.tune (lawful_, 0);
        behind (0);
        one_.clear();
        two_.clear();
        two_.widenFrom (one_);
        wide_ = false;
        same_ = moving_ = 0;
        rest_.wake();
    }
    void hurry (bool on) noexcept override { one_.hurry (on); two_.hurry (on); }
    void setParam (int index, float normalised) noexcept override { rest_.turned (index, normalised); knobs_.set (index, normalised); moving_ = settles_; }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context&) { run (left, right, m); });
    }
    int latencySamples() const noexcept override { return fine_.latency(); }

private:
    void run (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            if (moving_ > 0) { --moving_; knobs_.next(); }
            const double left = tkt::tone::tame (l[i]), right = tkt::tone::tame (r[i]);
            if (left != right)
            {
                if (! wide_) { two_.widenFrom (one_); wide_ = true; }
                same_ = 0;
            }
            else if (wide_ && ++same_ > patience_) { one_.widenFrom (two_); wide_ = false; } // nothing is left of the difference
            if (grid_())
            {
                const int samples = tkt::tone::Grid::kStep * fine_.times();
                if (wide_) two_.tune (lawful_, samples); else one_.tune (lawful_, samples);
                behind (tkt::tone::Grid::kStep);
            }
            const D2 in = D2 (left, right) * D2 (One::kIn);
            const D2 y = D2 (out_ * behind_.next()) * (wide_ ? fine_ (in, [this] (D2 x) { return two_.step (x); })
                                                 : fine_ (in, [this] (D2 x) { return D2 (one_.step (x.left()).v); }));
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

    void behind (int samples) noexcept
    {
        if (knobs_.now (AmpGain) == turned_) return;
        turned_ = knobs_.now (AmpGain);
        behind_.go (GainLaw::at (law_.behind, turned_), samples);
    }

    using Knobs = tkt::tone::Knobs<static_cast<std::size_t> (kNumAmpKnobs)>;
    Rest rest_;
    GainLaw law_;
    double out_, turned_ = -1;
    tkt::tone::Ramp behind_;
    AmpFine fine_;
    tkt::tone::Grid grid_;
    Knobs knobs_ { One::kDefaults };
    Lawful<Knobs> lawful_ { knobs_, law_ };
    One one_;
    Two two_;
    bool wide_ = false;
    int same_ = 0, patience_ = 0;
    int moving_ = 0, settles_ = 0;      ///< a knob stands exactly where it should within 0.2 s
};

} // namespace poljin::drive
