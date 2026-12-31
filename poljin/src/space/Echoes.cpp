// Kaiku's Tape, Bucket and Drum. What they have in common is in Echo.h. The emphasis around the tape's saturation and the drum's
// tubes that lean to one side are ideas from ÄfÄX's src/dsp/EchoMachine.h.
#include "Echo.h"
#include <tkt/Rng.h>

namespace poljin {
using namespace tkt::space;

namespace {

/** Where Tone puts the end of the highs, as in Takatalvi's Kaiku. */
double toneHz (double tone) noexcept { return 1000 * std::exp2 (3.7 * tone); }

//==============================================================================
/** How far the speed of a worn machine is from even: a slow turn and a quicker one of its wheels, and between them
    a wandering that is stronger the slower it is. 1 is about 0.5 % rms. */
class Unsteady
{
public:
    void reset() noexcept { *this = {}; }
    double next (double seconds) noexcept
    {
        wheel_ = turned (wheel_, 0.73 * seconds);
        roller_ = turned (roller_, 6.3 * seconds);
        toDraw_ += seconds / kDraw;
        while (toDraw_ >= 1)
        {
            toDraw_ -= 1;
            slow_.draw (rng_.bipolar(), 0.6);
            quick_.draw (rng_.bipolar(), 8.0);
        }
        return 0.0032 * std::sin (2 * kPi * wheel_) + 0.0016 * std::sin (2 * kPi * roller_) + 0.0045 * slow_.at (toDraw_) + 0.0014 * quick_.at (toDraw_);
    }

private:
    static constexpr double kDraw = 0.020; // seconds between two random numbers, the same at every sample rate
    static double turned (double phase, double by) noexcept { phase += by; return phase - std::floor (phase); }
    struct Wander
    {
        double was = 0, now = 0;
        void draw (double random, double hz) noexcept
        {
            const double a = 1 - std::exp (-2 * kPi * hz * kDraw);
            was = now;
            now += (random * std::sqrt (3 * (2 - a) / a) - now) * a; // 1 rms
        }
        double at (double part) const noexcept { return was + (now - was) * part; }
    };
    tkt::Rng rng_ { 1974 };
    double wheel_ = 0, roller_ = 0.3, toDraw_ = 0;
    Wander slow_, quick_;
};

/** What the tape keeps of a sound. A recording with bias follows the tape's anhysteretic curve: no dead zone and no
    loop around zero, only a smooth bend to where the tape is full. So there is no hysteresis here, and the bend has
    even no memory. Highs are recorded louder and played back softer, as machines do it against hiss, so they
    fill the tape first: a hard stroke comes back duller than a soft one. */
class Recording
{
public:
    void prepare (double rate) noexcept
    {
        twice_ = rate < 70000;
        up_.c = highShelf (3200, kEmphasis, rate);
        down_.c = highShelf (3200, -kEmphasis, rate);
        clear();
    }
    void clear() noexcept { up_.clear(); down_.clear(); fine_.clear(); bend_.clear(); }
    double latency() const noexcept { return twice_ ? decltype (fine_)::kDelay + 0.25 : 0.5; }
    D2 operator() (D2 x) noexcept
    {
        x = up_ (x) * D2 (kDrive);
        if (twice_)
        {
            D2 a, b;
            fine_.up (x, a, b);
            a = bend_ (a);
            b = bend_ (b);
            x = fine_.down (a, b);
        }
        else x = bend_ (x);
        return down_ (x * D2 (1 / kDrive));
    }

private:
    static constexpr double kDrive = 1.5, kEmphasis = 10;
    Biquad up_, down_;
    Twice<8> fine_;
    Clip bend_;
    bool twice_ = true;
};

/** Tape. One head reads two tracks, and it never stands quite straight on tape that moves sideways. */
class TapeMachine
{
public:
    static constexpr std::array<double, 1> kAt { 1.0 };
    static constexpr double kSettle = 0.12, kPull = 2.0, kTilt = 12.0e-6;

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        thin_.c = highPass (95, 0.6, rate);
        bump_.c = bell (105, 2.0, 0.7, rate);
        recording_.prepare (rate);
    }
    void clear() noexcept { thin_.clear(); head_.clear(); bump_.clear(); recording_.clear(); }
    double latency() const noexcept { return recording_.latency(); }
    double uneven (double seconds) noexcept { return unsteady_.next (seconds); }
    void tune (double tone, double time, int samples) noexcept
    {
        // The slower the tape, the shorter its waves against the gap of the head. 400 ms is where Tone means the same as in Clean.
        const double hz = 1000 * std::exp2 (3.7 * tone - 0.2 * std::clamp (time + 1.32, -2.0, 2.0));
        if (samples > 0 && hz == dull_) return;
        head_.go (matchedLowPass (hz, 0.6, rate_), samples);
        dull_ = hz;
    }
    template <typename Read>
    D2 pass (D2 x, double again, Read&& read, D2& heard) noexcept
    {
        const D2 echo = head_ (read (0));
        heard = bump_ (echo);
        return recording_ (thin_ (x + echo * D2 (again)));
    }

private:
    double rate_ = 48000, dull_ = 0;
    Unsteady unsteady_;
    Recording recording_;
    Biquad thin_, head_, bump_;
};

//==============================================================================
/** A chain of buckets, 16384 of them, that hand the sound on at every beat of a clock. The delay is the clock: a longer one is
    a slower one, which lets fewer highs through, on the way in and once more on the way out.

    The buckets are small and hiss. So the sound is pressed together before them, two to one, and let out again behind them, both
    by a follower of the level that needs a moment. When it is loud enough to fill the buckets, it is rounded off. The hiss is
    there only while something is in the buckets, and swells and sinks with it. */
class BucketMachine
{
public:
    static constexpr std::array<double, 1> kAt { 1.0 };
    static constexpr double kSettle = 0.025, kPull = 10.0, kTilt = 0; // no motor: only a clock

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        thin_.c = highPass (85, 0.6, rate);
        up_ = perSample (0.003, rate);
        down_ = perSample (0.045, rate);
        hiss_ = 0.0022 * std::sqrt (rate / 48000); // as much of it under every tone at any rate
    }
    void clear() noexcept { thin_.clear(); in_.clear(); out_.clear(); bend_.clear(); near_ = far_ = D2 (0.0); }
    double latency() const noexcept { return 0.5 + 2 * rate_ / (kQ * 2 * kPi * dull_); } // the bend and both filters
    double uneven (double seconds) noexcept
    {
        turn_ += seconds;
        turn_ -= std::floor (turn_ / 40) * 40; // where both waves are at their start
        return 0.0042 * std::sin (2 * kPi * 0.55 * turn_) + 0.0014 * std::sin (2 * kPi * 2.375 * turn_);
    }
    void tune (double tone, double time, int samples) noexcept
    {
        const double set = 1.3 * toneHz (tone), clock = kBuckets / (2 * std::exp2 (time)), most = 0.37 * clock;
        const double hz = 1 / std::sqrt (1 / (set * set) + 1 / (most * most));
        if (samples > 0 && hz == dull_) return;
        const auto c = matchedLowPass (hz, kQ, rate_);
        in_.go (c, samples);
        out_.go (c, samples);
        dull_ = hz;
    }
    template <typename Read>
    D2 pass (D2 x, double again, Read&& read, D2& heard) noexcept
    {
        const D2 line = out_ (read (0));
        far_ = followed (far_, line);
        heard = line * pressedBy (far_);
        const D2 pressed = in_ (thin_ (x + heard * D2 (again))) / pressedBy (near_);
        const D2 kept = bend_ (pressed * D2 (1 / kFull)) * D2 (kFull);
        near_ = followed (near_, kept);
        const double left = rng_.bipolar(), right = rng_.bipolar();
        return kept + D2 (left, right) * D2 (hiss_) * min (D2 (1.0), near_ * D2 (15.0));
    }

private:
    static constexpr double kBuckets = 16384, kQ = 0.62, kLeast = 0.03, kFull = 1.35;
    /** The level that the sound is pressed by, never under kLeast. It gets there round a bend: a corner in it is a tick in the echo. */
    static D2 pressedBy (D2 level) noexcept { return root (level * level + D2 (kLeast * kLeast)); }
    D2 followed (D2 now, D2 x) const noexcept
    {
        const D2 level = abs (x);
        return now + (level - now) * pick (level, now, D2 (up_), D2 (down_));
    }

    double rate_ = 48000, dull_ = 3000, up_ = 1, down_ = 1, hiss_ = 0, turn_ = 0;
    tkt::Rng rng_ { 1979 };
    Biquad thin_, in_, out_;
    Clip bend_;
    D2 near_, far_;
};

//==============================================================================
/** A drum with a magnetic rim that turns past three playback heads, at a half, three quarters and the whole of the time. With
    a quarter note that is an eighth, a dotted eighth and a quarter: a rhythm out of one stroke, whatever the tempo. Only the last head
    feeds the drum again, so the rhythm comes back whole. The first head is more to the left, the second to the right.

    A heavy drum turns more evenly than tape is pulled. Its tubes lean to one side, and the lows fill them up first. */
class DrumMachine
{
public:
    static constexpr std::array<double, 3> kAt { 0.5, 0.75, 1.0 };
    static constexpr double kSettle = 0.22, kPull = 1.6, kTilt = 0;

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        thin_.c = highPass (120, 0.6, rate);
        body_.c = bell (280, 2.0, 0.6, rate);
        clear();
        lean_ = bend_ (D2 (kBias)).left(); // exactly what silence gives
    }
    void clear() noexcept { thin_.clear(); again_.clear(); heads_.clear(); body_.clear(); rest(); }
    double latency() const noexcept { return 0.5; }
    double uneven (double seconds) noexcept
    {
        turn_ += seconds;
        turn_ -= std::floor (turn_ / 80) * 80; // where both waves are at their start
        return 0.0026 * std::sin (2 * kPi * 1.4 * turn_) + 0.0012 * std::sin (2 * kPi * 0.1875 * turn_);
    }
    void tune (double tone, double time, int samples) noexcept
    {
        const double hz = 1000 * std::exp2 (3.7 * tone - 0.1 * std::clamp (time + 1.32, -2.0, 2.0)); // a wide rim at any speed
        if (samples > 0 && hz == dull_) return;
        const auto c = matchedLowPass (hz, 0.55, rate_);
        again_.go (c, samples);
        heads_.go (c, samples);
        dull_ = hz;
    }
    template <typename Read>
    D2 pass (D2 x, double again, Read&& read, D2& heard) noexcept
    {
        const D2 last = read (2);
        heard = body_ (heads_ (read (0) * D2 (0.56, 0.32) + read (1) * D2 (0.36, 0.62) + last * D2 (0.72)));
        const D2 in = x + again_ (last) * D2 (again);
        return thin_ ((bend_ (in * D2 (kDrive) + D2 (kBias)) - D2 (lean_)) * D2 (kBack));
    }

private:
    static constexpr double kDrive = 1.6, kBias = 0.4, kBack = 1.2494 / kDrive; // the bend's slope at the bias is 1.16 ^ -1.5
    /** The tubes stand at their bias, or the first sample of all would be a click on the drum. */
    void rest() noexcept { bend_.was = D2 (kBias); bend_.wasRoot = root (D2 (1.0) + D2 (kBias) * D2 (kBias)); }
    double rate_ = 48000, dull_ = 0, turn_ = 0, lean_ = 0;
    Biquad thin_, again_, heads_, body_;
    Clip bend_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeTapeEcho() { return std::make_unique<echo::Echo<TapeMachine>>(); }
std::unique_ptr<tkt::Processor> makeBucketEcho() { return std::make_unique<echo::Echo<BucketMachine>>(); }
std::unique_ptr<tkt::Processor> makeDrumEcho() { return std::make_unique<echo::Echo<DrumMachine>>(); }

} // namespace poljin
