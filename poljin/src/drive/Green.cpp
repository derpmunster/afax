#include "Green.h"
#include "Rest.h"
#include <pedals/DriveTools.h>

namespace poljin {

namespace drive {

static const GridCurrent& curve() { static const GridCurrent c; return c; }

GreenCircuit::GreenCircuit() : curve_ (&curve()) {}

void GreenCircuit::prepare (double rate) noexcept
{
    h_ = 1e6 / rate;
    store_ = kFeedbackC / h_;
    in_.set (1000, 10, h_);     // 16 Hz
    out_.set (1000, 100, h_);   // under 2 Hz, into the level pot
}

void GreenCircuit::clear() noexcept
{
    last_ = leg_ = across_ = open_ = in_.held = out_.held = D2 (0.0);
    tone_.clear();
    feedback (half_.now);
    // The curve's area where nothing is on.
    const double w = curve_->omega (D1 (leak_ / kThermal + shift_)).v;
    area_ = D2 (leak_ * leak_ * 0.5 - kThermal * kThermal * w * (w * 0.5 + 1));
}

void GreenCircuit::feedback (double half) noexcept
{
    keeps_ = store_ - half;
    all_ = 1 / (store_ + half);
    leak_ = kLeak * all_;
    shift_ = std::log (leak_ / kThermal);
}

double GreenCircuit::legCapacitor (double tight) noexcept
{
    const double hz = tkt::drive::between (400, 1060, tight);
    return 1e6 / (2 * tkt::tone::kPi * kLeg * hz);
}

void GreenCircuit::tune (double drive, double tone, double tight, int samples) noexcept
{
    half_.go (0.5 / (kFeedback + kPot * drive), samples);
    if (samples <= 0) feedback (half_.now);
    into_.go (h_ / (2 * legCapacitor (tight)), samples);

    // The tone network: 1 k into 220 nF and 10 k; from there a pot of 20 k to the second op-amp's other input, its
    // wiper on 220 ohms and 220 nF to ground; and 1 k from that input to the output. Both ends of the pot have one voltage.
    static constexpr double kC = 220, kR = 0.22, kPotR = 20;
    const double ahead = kPotR * tone, behind = kPotR - ahead; // the wiper's way to the first and to the second input
    const double t = kC * (kR + ahead * behind / kPotR), up = kC * ahead / kPotR, down = kC * behind / kPotR;
    // out / in = (1 + (t + up) s) / ((1.1 + 220 s) (1 + t s) + down s), and the bilinear transform
    const double k = 2 / h_, a0 = 1.1, a1 = 1.1 * t + kC + down, a2 = kC * t, n1 = t + up;
    const double per = 1 / (a0 + a1 * k + a2 * k * k);
    tone_.go ({ (1 + n1 * k) * per, 2 * per, (1 - n1 * k) * per, 2 * (a0 - a2 * k * k) * per, (a0 - a1 * k + a2 * k * k) * per }, samples);
}

} // namespace drive

namespace {

using namespace tkt::drive;

class GreenDrive final : public DrivePedal<4>
{
    enum { Drive, Tone, Tight, Level };
    static constexpr double kIn = 1.5; ///< volts at full scale, as in the amps
    static constexpr double kOut = 0.35 / kIn; ///< about as loud as a guitar went in; DriveMatch does the rest

public:
    GreenDrive() noexcept : DrivePedal (tkt::PedalType::Pakkanen, Level, 15) {}
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const GreenDrive&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        prepareKnobs (sampleRate);
        rest_.prepare (sampleRate);
        jack_.set (20, 510, 1e6 / sampleRate); // 16 Hz
        loud_.prepare (sampleRate);
        match_.prepare (sampleRate);
        fine_.prepare (sampleRate);
        circuit_.prepare (fine_.rate());
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        rest_.wake();
        loud_.reset();
        match_.reset();
        fine_.clear();
        jack_.held = D2 (0.0);
        tune (0);
        circuit_.clear();
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override
    {
        rest_.look (4, [this] (int i) { return target (i); });
        rest_ (l, r, n, c, [this] (float* left, float* right, int m, const tkt::Context&) { run (left, right, m); });
    }

private:
    void run (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x = jack_ (D2 (tame (l[i]), tame (r[i])));
            loud_ (x);
            const D2 y = fine_ (x * D2 (kIn), [this] (D2 s) { return circuit_.step (s); }) * D2 (kOut);
            if (! loud_.resting()) match_ (x, y);
            give (y * D2 (level() * even_.next()), l[i], r[i]);
        }
    }
    void tune (int samples) noexcept
    {
        if (samples == 0 || turned (Drive, Tone, Tight))
        {
            circuit_.tune (knob (Drive), knob (Tone), knob (Tight), samples * fine_.times());
            mark();
        }
        even_.go (match_.gain(), samples);
    }

    poljin::drive::Rest rest_;
    poljin::drive::GreenCircuit::Coupling jack_; ///< at the input jack
    DriveLoudness loud_;
    DriveMatch match_;
    DriveFine fine_;
    poljin::drive::GreenCircuit circuit_;
    Ramp even_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeGreenDrive() { return std::make_unique<GreenDrive>(); }

} // namespace poljin
