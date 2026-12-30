// Revontuli's Chorus, Lamp and Rotary. Knobs and the row of waves that never meet twice are Takatalvi's (pedals/Revontuli.cpp).
// The lamp and its four stages follow ÄfÄX's src/dsp/LampPhaser.h, the rotors its src/effects/Flainsari.h, the chorus of two
// bucket brigades that move against each other its src/effects/Chorus.h.
#include "Moving.h"

namespace poljin {
using namespace tkt::space;

namespace {

enum { Speed, Depth, Feedback, Colour, Blend };

double wave (double turns) noexcept { return std::sin (2 * kPi * turns); }
double turned (double turns, double by) noexcept { turns += by; return turns - std::floor (turns); }

/** Two chips, one for each side, that hold the sound for 4 to 17 ms. A slow clock makes both longer and shorter, one always
    against the other, so one playing becomes two that part and meet. The faster it moves, the less far: that keeps it in
    tune. Longer is darker, because the chip's clock is slower then. A hard stroke is rounded off a little. */
class Chorus
{
public:
    void prepare (double rate)
    {
        rate_ = rate;
        tape_.prepare (static_cast<int> (0.030 * rate));
        above_.set (110, rate);
    }
    void clear() noexcept
    {
        tape_.clear();
        above_.clear();
        in_.clear();
        out_.clear();
        bend_.clear();
        back_ = D2 (0.0);
    }
    void start (const Knobs&) noexcept { turn_ = 0.08; slowTurn_ = 0.17; colourFor_ = -1; }
    void turn (const Knobs& k, double seconds) noexcept
    {
        turn_ = turned (turn_, chorusHz (k[Speed]) * seconds);
        slowTurn_ = turned (slowTurn_, 0.618 * chorusHz (k[Speed]) * seconds);
    }
    void tune (const Knobs& k, int samples) noexcept
    {
        const double middle = 0.0045 * std::exp2 (1.9 * k[Colour]), hz = chorusHz (k[Speed]);
        const double reach = k[Depth] * std::min (0.6 * middle, 0.0032 / std::sqrt (1 + (hz / 0.55) * (hz / 0.55)));
        const double by = reach * (0.8 * wave (turn_) + 0.2 * wave (slowTurn_));
        late_.go (D2 (middle + by, middle - by) * D2 (rate_) - D2 (1.5), samples); // the bend and the tape take one and a half
        if (samples == 0 || k[Colour] != colourFor_)
        {
            colourFor_ = k[Colour];
            const auto c = matchedLowPass (9500 * std::exp2 (1.2 * (0.5 - colourFor_)), 0.75, rate_);
            in_.go (c, samples);
            out_.go (c, samples);
        }
        const double feedback = kMostBack * k[Feedback];
        lift_.go (kLoud * std::pow ((1 + feedback) / (1 - feedback), 0.22), samples);
    }
    D2 moved (D2 x, double knob) noexcept
    {
        const double feedback = kMostBack * knob;
        const D2 high = above_.high (x);
        tape_.push (bend_ (in_ (high + back_ * D2 (feedback)) * D2 (kDrive)) * D2 (1 / kDrive));
        const D2 late = late_.next(), out = tape_.before (late.left(), late.right());
        back_ = out;
        return out_ (out) * D2 (lift_.next() * (1 - feedback)) - high;
    }
    static double share (double blend) noexcept { return blend; }
    static double give (const Knobs& k) noexcept { return 0.9 * std::min (k[Blend], 1 - k[Blend]); }

private:
    static double chorusHz (double speed) noexcept { return 0.04 * std::exp2 (7.3 * speed); } // as in Phaser and Flanger
    static constexpr double kDrive = 0.7, kMostBack = 0.75, kLoud = 1.03;
    double rate_ = 48000, turn_ = 0, slowTurn_ = 0, colourFor_ = -1;
    Tape tape_;
    Pole above_;
    Biquad in_, out_;
    Clip bend_;
    Ramp2 late_;
    Ramp lift_;
    D2 back_;
};

/** A bulb between light-sensitive resistors, one bulb for each side. The wire glows as hot as the current makes it, and loses
    its heat the faster the hotter it is; the resistors need time as well, and more of it in the dark. So the sweep hurries up
    and dawdles down, and gets smaller the faster it is, without a curve that says so. */
class Bulb
{
public:
    /** As if it had been at half strength for ever. */
    void settle() noexcept { heat_ = D2 (std::sqrt (kMiddle)); carriers_ = D2 (kMiddle * std::sqrt (kMiddle)); }
    void step (D2 swing, double depth, double hz, double seconds) noexcept
    {
        const D2 volts = max (D2 (0.0), D2 (kMiddle) + D2 (0.47 * depth * (1 + 0.3 * std::min (1.0, hz / 7.6))) * swing);
        const D2 square = heat_ * heat_, by (seconds / 0.020);
        heat_ = heat_ + by * (volts * volts - square * square);
        const D2 hot = heat_ * heat_, light = hot * hot * hot;
        carriers_ = carriers_ + by * (light - carriers_ * carriers_);
    }
    /** What a resistor lets through together with the fixed one in front of it, in 1 / ohm. */
    D2 conductance() const noexcept { return carriers_ / (D2 (4700.0) * carriers_ + D2 (12000.0)); }

private:
    static constexpr double kMiddle = 0.45;
    D2 heat_, carriers_;
};

/** Four phase stages around the bulb, each at a very different place, because their capacitors are 15 nF, 220 nF, 470 pF
    and 4.7 nF. None lets everything through equally, so the sound throbs as well as turns. Values: Darabundit, Wedelich and Bischoff,
    "Digital Grey Box Model of the Uni-Vibe Effects Pedal", DAFx 2019, table 1. */
class Lamp
{
public:
    void prepare (double rate) noexcept { rate_ = rate; above_.set (150, rate); }
    void clear() noexcept { z_.fill (D2 (0.0)); above_.clear(); }
    void start (const Knobs& k) noexcept
    {
        turn_ = 0;
        bulb_.settle();
        for (int i = 0; i < 400; ++i) glow (k, 0.001); // the first sweep is like any other
    }
    void turn (const Knobs& k, double seconds) noexcept
    {
        turn_ = turned (turn_, lampHz (k[Speed]) * seconds);
        glow (k, seconds);
    }
    void tune (const Knobs& k, int samples) noexcept
    {
        const D2 conductance = bulb_.conductance() * D2 (std::exp2 (2 * k[Colour] - 1));
        for (std::size_t s = 0; s < kStages; ++s)
        {
            const auto place = [&] (double c) { const double g = std::tan (std::min (1.41, c * tuning (s) * kPi / rate_)); return g / (1 + g); };
            place_[s].go (D2 (place (conductance.left()), place (conductance.right())), samples);
        }
        const double feedback = kMostBack * k[Feedback];
        lift_.go (kLoud * std::pow ((1 + feedback) / (1 - feedback), 0.22), samples);
    }
    D2 moved (D2 sound, double knob) noexcept
    {
        const D2 x = above_.high (sound); // the lowest notch would take the bottom of the low string
        // The feedback is solved within the sample, for a sound that is soft enough not to bend.
        const double feedback = kMostBack * knob;
        std::array<D2, kStages> g;
        D2 all (1.0), rest (0.0);
        for (std::size_t s = 0; s < kStages; ++s)
        {
            g[s] = place_[s].next();
            const D2 b (bottom (s) + kHigh[s]), through = b * g[s] - D2 (kHigh[s]);
            rest = through * rest + b * (D2 (1.0) - g[s]) * z_[s];
            all = through * all;
        }
        const D2 round (feedback / kLoudest), out = (all * x + rest) / (D2 (1.0) - round * all);
        D2 y = x + round * bent (out);
        for (std::size_t s = 0; s < kStages; ++s)
        {
            const D2 low = z_[s] + (y - z_[s]) * g[s];
            z_[s] = D2 (2.0) * low - z_[s];
            y = bent (D2 (bottom (s)) * low - D2 (kHigh[s]) * (y - low));
        }
        return y * D2 (lift_.next() * (1 - feedback)) - x;
    }
    static double share (double blend) noexcept { return blend; }
    static double give (const Knobs& k) noexcept { return 0.92 * std::min (k[Blend], 1 - k[Blend]); }

private:
    static constexpr std::size_t kStages = 4;
    static constexpr std::array<double, kStages> kFarads { 15e-9, 220e-9, 470e-12, 4.7e-9 }, kLow { 1.01, 0.98, 0.97, 0.95 }, kHigh { 1.11, 1.09, 1.10, 1.09 };
    static constexpr double kCoupling = 1e-6, kLoudest = 1.4507, kMostBack = 0.85, kLoud = 0.98;
    /** Hz for each 1 / ohm. */
    static constexpr double tuning (std::size_t s) noexcept { return (kCoupling + kFarads[s]) / (2 * kPi * kFarads[s] * kCoupling); }
    /** What is left of the lows, far under the stage's place. */
    static constexpr double bottom (std::size_t s) noexcept { return (kLow[s] * kCoupling - kHigh[s] * kFarads[s]) / (kCoupling + kFarads[s]); }
    static double lampHz (double speed) noexcept { return 0.04 * std::exp2 (7.3 * speed); }
    static D2 bent (D2 x) noexcept { return x / root (D2 (1.0) + D2 (0.3) * x * x); }
    void glow (const Knobs& k, double seconds) noexcept { bulb_.step (D2 (wave (turn_), wave (turn_ + 0.25)), k[Depth], lampHz (k[Speed]), seconds); }

    double rate_ = 48000, turn_ = 0;
    Bulb bulb_;
    Pole above_;
    std::array<D2, kStages> z_;
    std::array<Ramp2, kStages> place_;
    Ramp lift_;
};

/** A cabinet with a horn for the highs and a drum for the lows, turning against each other in front of two microphones that
    stand a quarter of a turn apart. What turns towards a microphone comes sooner, louder and, from the horn,
    brighter. A wall behind the horn sends some of it back the other way round. The horn is light and the drum is
    heavy, so after a new speed they arrive one after the other.

    Speed goes from a crawl over slow (0.8 turns a second, the default) to fast (6.9). Colour is horn against drum. Feedback is how much
    the cabinet itself rings. The untouched sound leaves early on the way of Blend: next to it the rotors would sound like
    a flanger. */
class Rotary
{
public:
    void prepare (double rate)
    {
        rate_ = rate;
        horn_.prepare (static_cast<int> (0.006 * rate));
        drum_.prepare (static_cast<int> (0.006 * rate));
        // They move against each other, so where they meet their powers add up and not their waves: 3 dB down each.
        low_.c = lowPass (800, 0.7071, rate);
        high_.c = highPass (800, 0.7071, rate);
        beam_.set (2500, rate);
    }
    void clear() noexcept
    {
        horn_.clear();
        drum_.clear();
        low_.clear();
        high_.clear();
        beam_.clear();
        driver_.clear();
        hornBack_ = drumBack_ = D2 (0.0);
    }
    void start (const Knobs& k) noexcept
    {
        hornAt_ = 0.1;
        drumAt_ = 0.4;
        hornHz_ = hornHz (k[Speed]);
        drumHz_ = kGear * hornHz_;
        colourFor_ = -1;
    }
    void turn (const Knobs& k, double seconds) noexcept
    {
        const double to = hornHz (k[Speed]);
        const auto motor = [seconds] (double& now, double wanted, double up, double down) { now += (wanted - now) * (1 - std::exp (-seconds / (wanted > now ? up : down))); };
        motor (hornHz_, to, 0.45, 0.6);
        motor (drumHz_, kGear * to, 1.7, 2.0);
        hornAt_ = turned (hornAt_, hornHz_ * seconds);
        drumAt_ = turned (drumAt_, -drumHz_ * seconds);
    }
    void tune (const Knobs& k, int samples) noexcept
    {
        const double depth = k[Depth], hornReach = 0.00055 * depth, drumReach = 0.00035 * depth, colour = 6 * (k[Colour] - 0.5);
        const auto facing = [] (double at) { return D2 (wave (at + 0.25), wave (at)); }; // 1 towards the microphone, -1 away from it
        const D2 horn = facing (hornAt_), drum = facing (drumAt_), one (1.0), half (0.5);
        const auto late = [&] (double middle, double reach, D2 towards) { return D2 (rate_) * (D2 (middle + reach) - D2 (reach) * towards) - one; };
        hornLate_.go (late (0.00015, hornReach, horn), samples);
        wallLate_.go (late (0.00105, hornReach, D2 (0.0) - horn), samples);
        drumLate_.go (late (0.00015, drumReach, drum), samples);
        const D2 hornAway = half * (one - horn), drumAway = half * (one - drum);
        hornLoud_.go (D2 (kHornLoud * fromDb (colour)) * (one - D2 (0.55 * depth) * hornAway), samples);
        bright_.go (one - D2 (0.65 * depth) * hornAway, samples);
        drumLoud_.go (D2 (kDrumLoud * fromDb (-colour)) * (one - D2 (0.5 * depth) * drumAway), samples);
        if (samples == 0 || k[Colour] != colourFor_)
        {
            colourFor_ = k[Colour];
            driver_.go (matchedLowPass (5200 * std::exp2 (1.4 * colourFor_), 0.7, rate_), samples);
        }
    }
    D2 moved (D2 x, double knob) noexcept
    {
        const double feedback = 0.6 * knob;
        horn_.push (hornBack_ * D2 (feedback) - driver_ (high_ (x))); // the other way round, or the two would cancel where they meet
        drum_.push (low_ (x) + drumBack_ * D2 (feedback));
        const D2 a = hornLate_.next(), b = wallLate_.next(), c = drumLate_.next();
        const D2 direct = horn_.before (a.left(), a.right()), wall = horn_.before (b.left(), b.right());
        hornBack_ = direct;
        drumBack_ = drum_.before (c.left(), c.right());
        const D2 dull = beam_.low (direct);
        const D2 horn = (dull + (direct - dull) * bright_.next()) * hornLoud_.next() + wall * D2 (0.18);
        const D2 all = (horn + drumBack_ * drumLoud_.next()) * D2 (1 - 0.7 * feedback);
        return all + D2 (all.right(), all.left()) * D2 (0.25) - x; // each microphone hears a little of the other's side
    }
    static double share (double blend) noexcept { const double dry = 1 - blend; return 1 - dry * dry * dry; }
    static double give (const Knobs& k) noexcept { return 0.9 * k[Blend] * (1 - k[Blend]); }

private:
    static double hornHz (double speed) noexcept { return 0.4 * std::exp2 (4.1 * speed); }
    static constexpr double kGear = 0.85, kHornLoud = 1.33, kDrumLoud = 0.83;
    double rate_ = 48000, hornAt_ = 0, drumAt_ = 0, hornHz_ = 1, drumHz_ = 1, colourFor_ = -1;
    Tape horn_, drum_;
    Biquad low_, high_, driver_;
    Pole beam_;
    Ramp2 hornLate_, wallLate_, drumLate_, hornLoud_, drumLoud_, bright_;
    D2 hornBack_, drumBack_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeChorus() { return std::make_unique<Moving<Chorus>>(); }
std::unique_ptr<tkt::Processor> makeLamp() { return std::make_unique<Moving<Lamp>>(); }
std::unique_ptr<tkt::Processor> makeRotary() { return std::make_unique<Moving<Rotary>>(); }

} // namespace poljin
