// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Isku.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** Transient shaper. It compares quick and slow measures of the level, so it does not care how loud the playing
    is. The front of a stroke is where the quick one runs ahead; the body is what lies under the level that the
    stroke has reached. A boost fills up the wave under its highest peak and does not raise the peak itself. */
class Isku final : public DrivePedal<4>
{
    enum { Strike, Body, Focus, Level };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Isku&> (other); return true; }

    Isku() noexcept : DrivePedal (PedalType::Isku, Level) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        ceiling_.prepare (rate_);
        split_.set (300, rate_);
        quickUp_ = perSample (0.0010, rate_); quickDown_ = perSample (0.020, rate_);
        slowUp_ = perSample (0.040, rate_); slowDown_ = perSample (0.060, rate_);
        evenDown_ = perSample (0.060, rate_); smooth_ = perSample (0.020, rate_); letGo_ = perSample (0.0005, rate_); // slower than a swing of the lowest string
        holdDown_ = perSample (0.500, rate_);
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        ceiling_.reset();
        split_.clear();
        quick_ = slow_ = held_ = even_ = under_ = 0;
        tune (0);
    }
    void process (float* l, float* r, int n, const Context&) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i])), low = split_.low (x);
            const D2 a = abs (x);
            const double size = std::max (a.left(), a.right());

            quick_ += (size - quick_) * (size > quick_ ? quickUp_ : quickDown_);
            slow_ += (quick_ - slow_) * (quick_ > slow_ ? slowUp_ : slowDown_);
            held_ = std::max (quick_, held_ + (quick_ - held_) * holdDown_);
            // 0 to 1: how far the quick level is ahead of the slow one, and how far it lies under the front.
            const double front = std::clamp (1.5 - 1.8 * slow_ / (quick_ + 1.0e-9), 0.0, 1.0);
            even_ = std::max (quick_, even_ + (quick_ - even_) * evenDown_);
            const double under = std::min (1.0, 1.5 * (1 - even_ / (held_ + 1.0e-9)));
            under_ += (under - under_) * (under > under_ ? smooth_ : letGo_); // a new stroke is let go at once

            const double strike = strike_.next() * front, sustain = std::exp (body_.next() * under_);
            const double onLow = std::exp (strike * lowShare_.next()) * sustain, onHigh = std::exp (strike * highShare_.next()) * sustain;
            const double most = std::max (onLow, onHigh);
            const D2 z = x * D2 (onHigh) + low * D2 (onLow - onHigh), b = abs (z);
            const double held = ceiling_ (size, std::max (b.left(), b.right()) / most, most, 1.19) / most;
            const D2 y = z * D2 (held * trim_.next() * level());
            give (y, l[i], r[i]);
        }
    }

private:
    void tune (int samples) noexcept
    {
        strike_.go (around (Strike, 24) / 8.686, samples);
        body_.go (around (Body, 15) / 8.686, samples);
        lowShare_.go (std::min (1.0, 2 - 2 * knob (Focus)), samples); // focus: only the thump at 0, all of it in the middle, only the pick at 1
        highShare_.go (std::min (1.0, 2 * knob (Focus)), samples);
        trim_.go (fromDb (-std::max (0.0, around (Strike, 1.5))), samples); // as loud as before, only harder
    }

    DriveCeiling ceiling_;
    Pole split_;
    Ramp strike_, body_, lowShare_, highShare_, trim_;
    double rate_ = 48000, quickUp_ = 1, quickDown_ = 1, slowUp_ = 1, slowDown_ = 1, holdDown_ = 1, evenDown_ = 1, smooth_ = 1, letGo_ = 1;
    double quick_ = 0, slow_ = 0, held_ = 0, even_ = 0, under_ = 0;
};

} // namespace

std::unique_ptr<Processor> makeIsku() { return std::make_unique<Isku>(); }

} // namespace tkt
