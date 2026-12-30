#pragma once
#include "Space.h"
#include "pedals/SpaceKit.h"

namespace poljin {

/** What the new modes of Revontuli have in common, as in Takatalvi's pedals/Revontuli.cpp: a circuit gives what it adds to the
    untouched sound at Blend 1, and what its notches take from everything over the bottom is given back.

    A Circuit has prepare (rate), clear(), start (knobs), turn (knobs, seconds) for what moves, tune (knobs, samples) for what is
    worked out from that, moved (x, feedback), share (blend) and give (knobs). Nothing is worked out while there is silence,
    but what turns goes on turning.

    After reset() the sound comes into the circuit over 5 ms. The pedal's switch may start one in the middle of a loud note,
    and a delay would play that sudden beginning some milliseconds later, when it is already heard. */
template <typename Circuit>
class Moving final : public tkt::Processor
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Moving&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        knobs_.prepare (sampleRate);
        given_.set (180, sampleRate);
        circuit_.prepare (sampleRate);
        reset();
    }
    void reset() noexcept override
    {
        knobs_.snap();
        given_.clear();
        circuit_.clear();
        circuit_.start (knobs_);
        in_ = 0;
        grid_ = {};
        peak_ = 0;
        quiet_ = 0;
        tune (0);
    }
    void setParam (int index, float normalised) noexcept override { knobs_.set (index, normalised); }
    int latencySamples() const noexcept override { return 0; }

    void process (float* l, float* r, int n, const tkt::Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            knobs_.next();
            if (grid_()) tick();
            const tkt::tone::D2 x (tkt::tone::tame (l[i]), tkt::tone::tame (r[i]));
            const double loud = std::max (std::abs (x.left()), std::abs (x.right()));
            if (resting())
            {
                if (loud < kNothing) { l[i] = static_cast<float> (x.left()); r[i] = static_cast<float> (x.right()); continue; }
                quiet_ = 0;
                tune (0);
            }
            if (in_ < 1) in_ = std::min (1.0, in_ + 1 / (0.005 * rate_));
            const auto moved = circuit_.moved (in_ < 1 ? x * tkt::tone::D2 (in_ * in_ * (3 - 2 * in_)) : x, knobs_[2]);
            peak_ = std::max ({ peak_, loud, std::abs (moved.left()), std::abs (moved.right()) });
            auto y = x + moved * tkt::tone::D2 (circuit_.share (knobs_[4]));
            y = y + given_.high (y) * tkt::tone::D2 (give_.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }

private:
    static constexpr double kNothing = 1.0e-7; // -140 dBFS
    bool resting() const noexcept { return quiet_ > 0.5 * rate_; }
    void tick() noexcept
    {
        circuit_.turn (knobs_, tkt::tone::Grid::kStep / rate_);
        const bool before = resting();
        quiet_ = peak_ < kNothing ? quiet_ + tkt::tone::Grid::kStep : 0;
        peak_ = 0;
        if (! resting()) tune (tkt::tone::Grid::kStep);
        else if (! before) { circuit_.clear(); given_.clear(); }
    }
    void tune (int samples) noexcept
    {
        circuit_.tune (knobs_, samples);
        give_.go (circuit_.give (knobs_), samples);
    }

    tkt::space::Knobs knobs_ { tkt::PedalType::Revontuli };
    double rate_ = 48000, peak_ = 0, quiet_ = 0, in_ = 0;
    tkt::tone::Grid grid_;
    tkt::tone::Ramp give_;
    tkt::tone::Pole given_;
    Circuit circuit_;
};

} // namespace poljin
