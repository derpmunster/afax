#pragma once
#include "PedalParts.h"
#include "Rest.h"
#include <memory>

namespace poljin::drive {

/** Takatalvi's DriveMatch, but it may take 24 dB away: a distorted sound is as loud however softly one plays, and with 12 a guitar
    at -38 dBFS came out 8 dB too loud for good. */
class Match
{
public:
    void prepare (double rate) noexcept { learn_ = tkt::tone::perSample (2.0, rate); reset(); }
    void reset() noexcept { in_ = out_ = tkt::drive::DriveLoudness::kStart * tkt::drive::DriveLoudness::kStart; }
    /** `out` is the pedal's sound without this gain. Not to be called in rests, or it learns from noise. */
    void operator() (D2 in, D2 out) noexcept
    {
        in_ += (power (in) - in_) * learn_;
        out_ += (power (out) - out_) * learn_;
    }
    double gain() const noexcept { return std::clamp (std::sqrt (std::max (in_, 1.0e-12) / std::max (out_, 1.0e-12)), 0.063, 4.0); }

private:
    static double power (D2 x) noexcept { return x.left() * x.left() + x.right() * x.right(); }
    double learn_ = 1, in_ = 1, out_ = 1;
};

/** A circuit in volts becomes a mode of a pedal of Takatalvi's, with that pedal's knobs in their order. The level comes out
    as it went in, and the last knob, Level, goes from there. Two things see to that. A circuit's own table says how much louder each
    knob makes it for a guitar at -18 dBFS rms, so a knob or a mode that is turned is right at once; and the loudness matching
    learns over two seconds what is left, which hangs on the guitar and on how hard it is played. A circuit has

        kKnobs                          how many knobs
        kLoud                           dB over what went in along each knob but Level, the others at their defaults;
                                        written by tools/reference/PedalLevels.cpp
        slept (microseconds)            if anything in it takes longer to settle than the four seconds before it rests
        kMatched                        false: only the table's value at the defaults counts. For a boost, which should boost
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
    PedalRig (tkt::PedalType type, double span) noexcept : Base (type, kLevel, span)
    {
        for (int i = 0; i < kLevel; ++i) defaults_[static_cast<std::size_t> (i)] = static_cast<double> (tkt::pedalInfo (type).knobs[static_cast<std::size_t> (i)].def);
    }
    bool copyStateFrom (const tkt::Processor& other) noexcept override { *this = static_cast<const PedalRig&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        this->prepareKnobs (sampleRate);
        rest_.prepare (sampleRate);
        long_ = 1e6 / sampleRate;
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
        rest_.slept();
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
        if constexpr (requires { circuit_.slept (1.0); })
            if (const auto samples = rest_.slept(); samples > 0) circuit_.slept (static_cast<double> (samples) * long_);
        for (int i = 0; i < n; ++i)
        {
            this->slideKnobs();
            if (this->grid_()) tune (tkt::tone::Grid::kStep);
            const D2 x = jack_ (D2 (tkt::tone::tame (l[i]), tkt::tone::tame (r[i])));
            loud_ (x);
            const D2 y = circuit_.after (fine_ (x * D2 (kIn), [this] (D2 s) { return circuit_.step (s); })) * D2 (brings_.next() / kIn);
            if (Circuit::kMatched && ! loud_.resting()) match_ (x, y);
            tkt::drive::give (y * D2 (this->level() * even_.next()), l[i], r[i]);
        }
    }
    void tune (int samples) noexcept
    {
        bool moved = samples == 0;
        typename Circuit::Knobs k {};
        for (int i = 0; i < kLevel; ++i) { moved = moved || this->turned (i); k[static_cast<std::size_t> (i)] = this->knob (i); }
        if (moved) { circuit_.tune (k, samples, fine_.times()); brings_.go (brings (Circuit::kMatched ? k : defaults_), samples); this->mark(); }
        even_.go (match_.gain(), samples);
    }

    /** The gain that takes away what these knobs make louder. */
    double brings (const typename Circuit::Knobs& k) const noexcept
    {
        const auto at = [] (std::size_t i, double knob)
        {
            const auto& row = Circuit::kLoud[i];
            const double x = std::sqrt (std::clamp (knob, 0.0, 1.0)) * static_cast<double> (row.size() - 1);
            const auto cell = std::min (static_cast<std::size_t> (x), row.size() - 2);
            return row[cell] + (x - static_cast<double> (cell)) * (row[cell + 1] - row[cell]);
        };
        double db = at (0, defaults_[0]);
        for (std::size_t i = 0; i < k.size(); ++i) db += at (i, k[i]) - at (i, defaults_[i]);
        return std::pow (10.0, -db / 20);
    }

    typename Circuit::Knobs defaults_ {};
    Rest rest_;
    Couple jack_;
    tkt::drive::DriveLoudness loud_;
    Match match_;
    tkt::drive::DriveFine fine_;
    Circuit circuit_;
    Ramp even_, brings_;
    double long_ = 20;                  ///< microseconds for each sample of the host
};

} // namespace poljin::drive
