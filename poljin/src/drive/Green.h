#pragma once
#include "Tubes.h"
#include <tkt/Processor.h>
#include <tone/Filters.h>
#include <memory>

namespace poljin {

/** The mode "Green" of Pakkanen. Knobs in the order of its row: Drive, Tone, Tight, Level. */
std::unique_ptr<tkt::Processor> makeGreenDrive();

namespace drive {

/** The mid-push overdrive of the late seventies, from the published schematic, volts to volts. An op-amp whose gain only
    reaches the notes over a corner, with two silicon diodes back to back in its feedback: they clip the driven part to
    about half a volt, and the untouched sound always lies under it. Then the tone network around a second op-amp.
    Tight moves the corner, which is 720 Hz in the original and at the knob's default. */
class GreenCircuit
{
public:
    /** Kilohms and nanofarads as in the drawing. */
    static constexpr double kLeg = 4.7, kFeedback = 51, kPot = 500, kFeedbackC = 0.051;
    static constexpr double kLeak = 2.52e-6, kThermal = 1.752 * 0.025852;      ///< mA and V, of a 1N4148

    GreenCircuit();
    void prepare (double rate) noexcept;
    void clear() noexcept;
    /** To these knobs, in so many samples. */
    void tune (double drive, double tone, double tight, int samples) noexcept;
    /** The capacitor from the leg to ground: 47 nF in the drawing. */
    static double legCapacitor (double tight) noexcept;

    D2 step (D2 in) noexcept
    {
        if (half_.left > 0) feedback (half_.next());
        in = in_ (in);
        const double into = into_.next(); // half a step's volts for each mA in the leg's capacitor

        // What flows in the leg to ground flows through the feedback too.
        const D2 middle = (in + last_) * D2 (0.5), flows = (middle - leg_) * D2 (1 / (kLeg + into));
        leg_ = leg_ + flows * D2 (2 * into);

        // The capacitor, the resistor and the diodes share it. The first two go by the trapezoid rule, the diodes by
        // their current at the end of the step, because they are far quicker than a step once they conduct.
        const D2 open = (flows + across_ * D2 (keeps_)) * D2 (all_), size = abs (open) + D2 (leak_), vt (kThermal);
        const D2 w = curve_->omega (size * D2 (1 / kThermal) + D2 (shift_));
        const D2 v = size - vt * w, now = pick (open, D2 (0.0), v, D2 (0.0) - v);

        // The mean on the way from the last step to this one, which keeps false tones out. The area under this curve
        // has a formula.
        const D2 area = size * size * D2 (0.5) - vt * vt * w * (w * D2 (0.5) + D2 (1.0));
        const D2 by = open - open_, small = pick (D2 (1e-3), abs (by), D2 (1.0), D2 (0.0));
        const D2 mean = pick (small, D2 (0.5), (now + across_) * D2 (0.5), (area - area_) / (by + small));
        last_ = in;
        open_ = open;
        area_ = area;
        across_ = now;
        return out_ (tone_ (middle + mean));
    }

    /** A coupling capacitor of so many nF into so many kilohms: no direct voltage gets through. */
    struct Coupling
    {
        double half = 0, all = 1;
        D2 held;
        void set (double nanofarad, double kiloohm, double h) noexcept { half = h / (2 * nanofarad * kiloohm); all = 1 / (1 + half); }
        D2 operator() (D2 x) noexcept
        {
            const D2 y = (x - held) * D2 (all);
            held = held + y * D2 (2 * half);
            return y;
        }
    };

private:
    void feedback (double halfConductance) noexcept;

    const GridCurrent* curve_;                 ///< a grid is a diode with a resistor too, so its curve does for these
    double h_ = 5.2, store_ = 0, keeps_ = 0, all_ = 1, leak_ = 0, shift_ = 0;
    tkt::tone::Ramp half_, into_;
    tkt::tone::Biquad tone_;
    Coupling in_, out_;
    D2 last_, leg_, across_, open_, area_;
};

} // namespace drive
} // namespace poljin
