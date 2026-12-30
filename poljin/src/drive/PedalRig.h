#pragma once
#include "PedalParts.h"
#include "Rest.h"
#include <memory>

namespace poljin::drive {

/** A circuit in volts becomes a mode of a pedal of Takatalvi's, with that pedal's knobs in their order. The level comes out
    as it went in (Takatalvi's loudness matching), and the last knob, Level, goes from there. A circuit has

        kKnobs, kOut                    how many knobs, and about 1 / its gain
        prepare (rate, fineRate), clear()
        tune (knobs, samples, fine)     to these knobs in so many samples of the host, each of `fine` finer ones
        step (D2)                       volts to volts, at the finer rate
        after (D2)                      what follows, once for each sample of the host */
template <typename Circuit>
class PedalRig final : public tkt::drive::DrivePedal<Circuit::kKnobs>
{
    using Base = tkt::drive::DrivePedal<Circuit::kKnobs>;
    static constexpr int kLevel = Circuit::kKnobs - 1;
    static constexpr double kIn = 1.5; ///< volts at full scale, as in the amps

public:
    PedalRig (tkt::PedalType type, double span) noexcept : Base (type, kLevel, span) {}
    bool copyStateFrom (const tkt::Processor& other) noexcept override { *this = static_cast<const PedalRig&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        this->prepareKnobs (sampleRate);
        rest_.prepare (sampleRate);
        jack_.set (20, 510, 1e6 / sampleRate); // 16 Hz
        loud_.prepare (sampleRate);
        match_.prepare (sampleRate);
        fine_.prepare (sampleRate);
        circuit_.prepare (sampleRate, fine_.rate());
        reset();
    }
    void reset() noexcept override
    {
        this->resetKnobs();
        rest_.wake();
        loud_.reset();
        match_.reset();
        fine_.clear();
        jack_.clear();
        tune (0);
        circuit_.clear();
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_.look (Circuit::kKnobs, [this] (int i) { return this->target (i); });
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context&) { run (left, right, m); });
    }

private:
    void run (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            this->slideKnobs();
            if (this->grid_()) tune (tkt::tone::Grid::kStep);
            const D2 x = jack_ (D2 (tkt::tone::tame (l[i]), tkt::tone::tame (r[i])));
            loud_ (x);
            const D2 y = circuit_.after (fine_ (x * D2 (kIn), [this] (D2 s) { return circuit_.step (s); })) * D2 (Circuit::kOut / kIn);
            if (! loud_.resting()) match_ (x, y);
            tkt::drive::give (y * D2 (this->level() * even_.next()), l[i], r[i]);
        }
    }
    void tune (int samples) noexcept
    {
        bool moved = samples == 0;
        typename Circuit::Knobs k {};
        for (int i = 0; i < kLevel; ++i) { moved = moved || this->turned (i); k[static_cast<std::size_t> (i)] = this->knob (i); }
        if (moved) { circuit_.tune (k, samples, fine_.times()); this->mark(); }
        even_.go (match_.gain(), samples);
    }

    Rest rest_;
    Couple jack_;
    tkt::drive::DriveLoudness loud_;
    tkt::drive::DriveMatch match_;
    tkt::drive::DriveFine fine_;
    Circuit circuit_;
    Ramp even_;
};

} // namespace poljin::drive
