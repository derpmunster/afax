// The guitar cabinet with its microphones. Filters and helpers are Takatalvi's (takatalvi/src/tone/Filters.h, D2.h).
//
//   amp -> warm coil -> resonance and suspension -> air in the box -> two low passes -> the cone's resonances
//       -> five rings of paper, each with its own mix of them -> a delay line for each
//       -> a microphone: some forty points of paper, edges and floor, each as late and as loud as its way is long
//       -> the microphone's own tone
//
// Why filters and delays, and not an impulse response: a Processor has nobody but the audio thread, and this moves
// smoothly there. Only the ways to the microphone and four filters follow the knobs. What costs most, the cone, is
// shared by both microphones.
#include "MicCabinet.h"
#include <tone/Filters.h>
#include <tkt/Rng.h>
#include <algorithm>
#include <complex>
#include <vector>

namespace poljin::cab {
using namespace tkt::tone;

namespace {

using Complex = std::complex<double>;

constexpr double kSound = 343;                          // metres a second
constexpr std::size_t kRings = 5, kDeep = 2, kRound = 16, kBells = 10, kModes = kRound + kBells;
/** The lines of delay: the five rings, two for the cone that bends like a bell, the inner rings as heard round the wall
    of the cone, the whole cone as heard from the side, and its back. */
enum Line : std::size_t { kBell2 = kRings, kBell3, kShade, kSide = kShade + kDeep, kBack, kLines };
/** A delay between two samples is read from so many. */
constexpr std::size_t kReach = 4;
constexpr std::array<int, kRings> kAround { 3, 3, 4, 5, 5 };    // points on half of each ring; the other half is its mirror
constexpr std::size_t kPoints = 20 + 5 + 5, kEdges = 2, kMostTaps = kPoints + 6 + 3 + kEdges + 1 + 2;

/** Where a point of paper is, seen from the microphone, comes out of these. */
struct Point { std::size_t line; double x, y, depth, weight, late; };

struct Place { double edge = 0.3, far = 0.25; std::array<double, kNumMics> kind { 1, 0, 0 }; };

/** From 15 mm to 400 mm in front of the speaker's rim. */
double metres (double far) noexcept { return 0.015 * std::pow (0.400 / 0.015, far); }

Complex answer (const Coefs& c, Complex z1) noexcept { return (c.b0 + z1 * (c.b1 + z1 * c.b2)) / (1.0 + z1 * (c.a1 + z1 * c.a2)); }

/** First order low pass that is where the analogue one is at 0 Hz and at the top of the range, so that it is the same at every rate. */
struct Soft
{
    double b0 = 1, b1 = 0, a1 = 0;
    D2 z;
    void set (double hz, double rate) noexcept
    {
        a1 = -std::exp (-2 * kPi * hz / rate);
        const double top = (1 - a1) / std::sqrt (1 + 0.25 * rate * rate / (hz * hz)); // at half the rate
        b0 = 0.5 * (1 + a1 + top);
        b1 = 1 + a1 - b0;
    }
    void clear() noexcept { z = D2 (0.0); }
    D2 operator() (D2 x) noexcept
    {
        const D2 y = D2 (b0) * x + z;
        z = D2 (b1) * x - D2 (a1) * y;
        return y;
    }
};
Complex answer (const Soft& s, Complex z1) noexcept { return (s.b0 + s.b1 * z1) / (1.0 + s.a1 * z1); }

/** Matched to the analogue curve like tkt's (M. Vicanek, 2016): a band pass, 1 at its top. */
Coefs matchedBandPass (double hz, double q, double rate) noexcept
{
    const Matched m (hz, q, rate);
    const double R1 = m.at(), R2 = -m.A0 + m.A1 + 4 * (m.p0 - m.p1) * m.A2;
    const double B2 = (R1 - R2 * m.p1) / (4 * m.p1 * m.p1), B1 = R2 + 4 * (m.p1 - m.p0) * B2;
    const double b1 = -0.5 * std::sqrt (std::max (0.0, B1)), b0 = 0.5 * (std::sqrt (std::max (0.0, B2 + b1 * b1)) - b1);
    return { b0, b1, -b0 - b1, m.a1, m.a2 };
}

/** What an amp gives while a guitar plays, as the ear weighs it (ITU-R BS.1770), dB per hertz in third octaves from 40 Hz
    up: American Clean, British Crunch, Modern and Industrial at their defaults. The guitar is a formula, strings() in
    tests/CabinetTests.cpp, and a test there prints this table; no recording is in it. A tone that suits one of the amps is
    louder there than with the others, so the level is set for the mean of them. */
constexpr std::size_t kThirds = 25;
constexpr std::array<std::array<double, kThirds>, 4> kPlayed { {
    { -20.2, -16.7, -14.6, -2.1, -1.7, -1.0, 0.0, -2.2, -2.2, -4.3, -7.7, -9.2, -10.3, -11.1, -11.7, -12.5, -12.4, -13.5, -15.7, -19.7, -23.6, -29.3, -34.9, -41.7, -63.4 },
    { -17.6, -13.2, -12.0, -7.6, -5.3, -3.0, -0.3, -0.8, -0.0, 0.0, -2.7, -4.1, -6.4, -8.3, -8.8, -10.7, -11.0, -12.7, -15.2, -18.2, -21.8, -26.1, -30.3, -34.6, -40.2 },
    { -19.5, -17.8, -16.0, -4.8, -4.6, -5.5, -6.3, -4.7, -1.8, 0.0, -1.5, -1.2, -2.5, -3.7, -3.2, -4.0, -2.5, -1.2, -1.3, -3.2, -6.7, -11.3, -16.7, -22.1, -27.5 },
    { -18.3, -16.7, -15.2, -4.2, -4.2, -5.2, -5.7, -5.7, -3.2, 0.0, -0.4, -0.2, -1.7, -3.9, -4.2, -7.0, -8.2, -8.2, -8.3, -9.8, -12.8, -16.3, -20.1, -23.9, -28.6 },
} };
/** Played guitars have more under 230 Hz than the formula. This one number, in dB, was set with the test of the levels on
    recordings, like the trims of the amps. */
constexpr double kPlayedLows = 2.5, kPlayedLowsHz = 230;
constexpr std::size_t kTones = 2 * kThirds - 1;     // every sixth of an octave

/** Reads between two samples: the four weights that miss the ideal delay by the least up to 11 kHz, where a cabinet ends.
    With so few, a polynomial would lose half a decibel at the top. */
class Between
{
public:
    void prepare (double rate) noexcept
    {
        const double band = std::max (0.8, 2 * kPi * 11000 / rate);
        const auto alike = [&] (double d) { return std::abs (d) < 1e-9 ? 1.0 : std::sin (band * d) / (band * d); };
        for (std::size_t p = 0; p <= kParts; ++p)
        {
            // Least squares: the normal equations, solved by elimination. They are symmetric and positive.
            const double late = 1 + static_cast<double> (p) / kParts;
            std::array<std::array<double, kReach + 1>, kReach> m;
            for (std::size_t i = 0; i < kReach; ++i)
            {
                for (std::size_t j = 0; j < kReach; ++j) m[i][j] = alike (static_cast<double> (i) - static_cast<double> (j));
                m[i][kReach] = alike (static_cast<double> (i) - late);
            }
            for (std::size_t k = 0; k < kReach; ++k)
                for (std::size_t i = 0; i < kReach; ++i)
                    if (i != k)
                    {
                        const double f = m[i][k] / m[k][k];
                        for (std::size_t j = k; j <= kReach; ++j) m[i][j] -= f * m[k][j];
                    }
            double sum = 0;
            for (std::size_t i = 0; i < kReach; ++i) sum += table_[p][i] = m[i][kReach] / m[i][i];
            for (auto& x : table_[p]) x /= sum; // exactly 1 at 0 Hz
        }
    }
    /** The weights for one sample more than `part`, 0 to 1. */
    std::array<double, kReach> operator() (double part) const noexcept
    {
        const double at = part * kParts;
        const auto p = std::min (kParts - 1, static_cast<std::size_t> (at));
        const double b = at - static_cast<double> (p);
        std::array<double, kReach> w;
        for (std::size_t i = 0; i < kReach; ++i) w[i] = (1 - b) * table_[p][i] + b * table_[p + 1][i];
        return w;
    }

private:
    static constexpr std::size_t kParts = 64;
    std::array<std::array<double, kReach>, kParts + 1> table_ {};
};

//======================================================================================================================
/** The amp's side of it: one electrical signal in, the lines of delay out. */
class Speakers
{
public:
    void prepare (double rate, const CabinetModel& model)
    {
        const auto& d = model.driver;
        rate_ = rate;
        box_ = model.box;
        cone_ = d.cone;
        between_.prepare (rate);

        warm_ = perSample (0.3, rate);
        warmFast_ = perSample (0.004, rate);
        hot_ = d.hot * d.hot;
        pressIn_ = perSample (0.0005, rate);
        pressOut_ = perSample (0.030, rate);
        paper_.set (400, rate);

        const double g = std::tan (kPi * d.resonanceHz / rate);
        res1_ = 1 / (1 + g * (g + 1 / d.q));
        res2_ = g * res1_;
        res3_ = g * res2_;
        resK_ = 1 / d.q;
        travel_ = d.travel;
        const double w = 2 * kPi * d.resonanceHz / rate;
        bend_ = 1 / (w * w);

        for (std::size_t i = 0; i < 2; ++i)
        {
            air_[i].c = matchedBell (model.box.air[i].hz, model.box.air[i].db, model.box.air[i].q, rate);
            top_[i].c = matchedLowPass (d.top[i].hz, d.top[i].q, rate);
        }

        light_.c = matchedBell (d.light.hz, d.light.db, d.light.q, rate);

        // The rings, from the cap to the rim.
        const double c = d.coil, r = d.cone;
        // Where the paper starts to beam and to shade goes with its size. The numbers are for a twelve-inch one.
        const double small = 0.128 / r, shadeHz = 1500 * small, sideHz = 1400 * small, backHz = 1100 * small;
        const std::array<double, kRings + 1> border { 0, c * 1.25, c + 0.36 * (r - c), c + 0.61 * (r - c), c + 0.84 * (r - c), r };
        double all = 0;
        for (std::size_t k = 0; k < kRings; ++k)
        {
            radius_[k] = k == 0 ? 0.7 * c : 0.5 * (border[k] + border[k + 1]);
            area_[k] = border[k + 1] * border[k + 1] - border[k] * border[k];
            if (k < kDeep) area_[k] *= k == 0 ? 2.0 : 1.4; // the wall of the cone is a short horn in front of them
            all += area_[k];
            depth_[k] = d.depth * std::clamp ((r - radius_[k]) / (r - c), 0.0, 1.0);
            if (k < kDeep) shade_[k].set (shadeHz, rate);
            loose_[k].set (d.loosenHz * std::pow (r / radius_[k], 1.4), rate);
        }
        for (std::size_t k = 0; k < kRings; ++k) area_[k] /= all;

        std::size_t at = 0;
        const auto ring = [&] (std::size_t line, std::size_t k, int fold, double weight)
        {
            const int n = kAround[k];
            for (int i = 0; i < n; ++i)
            {
                const double angle = kPi * (i + 0.5) / n;
                points_[at++] = { line, radius_[k] * std::cos (angle), radius_[k] * std::sin (angle), depth_[k],
                                  weight * area_[k] / n * std::cos (fold * angle), (radius_[k] - radius_[0]) / d.waveSpeed };
            }
        };
        for (std::size_t k = 0; k < kRings; ++k) ring (k, k, 0, 1);
        ring (kBell2, 4, 2, 1);
        ring (kBell3, 3, 3, 1);

        // The paper's own resonances. A ring near the coil moves with the coil in all of them; further out the wave turns
        // round, sooner for the higher ones. That is what cuts the notches.
        tkt::Rng draw (static_cast<std::uint64_t> (d.seed));
        const auto place = [&] (std::size_t m, std::size_t count) { return (static_cast<double> (m) + 0.5 + 0.38 * static_cast<double> (draw.bipolar())) / static_cast<double> (count); };
        for (std::size_t m = 0; m < kModes; ++m)
        {
            const bool round = m < kRound;
            const double way = round ? place (m, kRound) : place (m - kRound, kBells);
            const double hz = d.firstHz * std::pow (d.lastHz / d.firstHz, way);
            const double q = d.lossQ * (0.75 + 0.5 * static_cast<double> (draw.uniform()));
            const double off = std::log2 (hz / d.humpHz) / d.humpOctaves;
            const double size = fromDb (d.strengthDb - 6 * off * off + 2.5 * static_cast<double> (draw.bipolar()));
            const auto b = matchedBandPass (hz, q, rate);
            mode_[m] = { D2 (b.b0), D2 (b.b1), D2 (b.a1), D2 (b.a2), D2 (0.0), D2 (0.0) };
            if (round)
            {
                const double waves = 0.7 + 2.6 * way, turn = 0.5 * static_cast<double> (draw.bipolar());
                for (std::size_t k = 0; k < kRings; ++k)
                {
                    const double out = radius_[k] / r;
                    mix_[m][k] = size * std::cos (kPi * waves * out + turn * out) * (1 - 0.7 * out);
                }
            }
            else mix_[m][0] = size * 1.6 * (draw.uniform() < 0.5f ? -1 : 1);
        }

        side_.c = matchedLowPass (sideHz, 0.6, rate);
        back_.set (backHz, rate);

        // A digital low pass of this kind is a part of a sample earlier than its analogue twin, and another part at another rate. Where ways
        // cancel each other that would move the notches, so the ways of these lines are that much longer.
        const auto lead = [rate] (const auto& digital, double hz, double q, double at)
        {
            const Complex s (0, at / hz), analogue = 1.0 / (1.0 + s / q + (q < 1 ? s * s : 0.0));
            return std::arg (answer (digital, std::polar (1.0, -2 * kPi * at / rate)) / analogue) / (2 * kPi * at);
        };
        early_ = {};
        // The same with the resonances against the cone that moves as one, but there it is the input that waits. By half of it:
        // the low passes of the outer rings lead by about the other half.
        const Complex top = answer (matchedBandPass (3000, 6, rate), std::polar (1.0, -2 * kPi * 3000 / rate));
        behind_ = 0.5 * std::arg (top) / (2 * kPi * 3000) * rate;
        for (std::size_t k = 0; k < kDeep; ++k) early_[kShade + k] = lead (shade_[k], shadeHz, 1, 5000);
        early_[kSide] = lead (side_.c, sideHz, 0.6, sideHz);
        early_[kBack] = early_[kSide] + lead (back_, backHz, 1, 500);

        size_ = 1;
        while (static_cast<double> (size_) < 0.016 * rate + 8) size_ *= 2;
        line_.assign (kLines * (size_ + kReach - 1), D2 (0.0));
        clear();
    }
    void clear() noexcept
    {
        paper_.clear();
        press_ = heat_ = res_[0] = res_[1] = held_[0] = held_[1] = D2 (0.0);
        for (std::size_t i = 0; i < 2; ++i) { air_[i].clear(); top_[i].clear(); past_[i] = D2 (0.0); }
        before_ = D2 (0.0);
        light_.clear();
        for (auto& p : loose_) p.clear();
        for (auto& p : shade_) p.clear();
        for (auto& m : mode_) m.y1 = m.y2 = D2 (0.0);
        side_.clear();
        back_.clear();
        std::fill (line_.begin(), line_.end(), D2 (0.0));
        at_ = 0;
    }
    void hurry (bool on) noexcept { hurry_ = on; }

    void push (D2 x) noexcept
    {
        // A warm coil has a higher resistance and takes less from the amp: slowly, and never more than kMostHeat.
        heat_ = heat_ + (x * x - heat_) * D2 (hurry_ ? warmFast_ : warm_);
        x = x * (D2 (1.0) - D2 (kMostHeat) * heat_ / (heat_ + D2 (hot_)));

        // A wide swing takes the coil out of its magnet. Within the first quarter of a wave the lows then get less push. That
        // happens before the resonance, whose own inertia smooths it: a change of push alone makes no click and no false tone.
        x = x + (D2 (1.0) / root (D2 (1.0) + press_) - D2 (1.0)) * paper_.low (x);

        // The resonance as a state variable filter: `high` is what the cone radiates, `low` is where the cone stands and v1
        // how fast it goes. The two are a quarter turn apart, so together they tell how wide it swings without a ripple.
        const D2 v3 = x - res_[1], v1 = D2 (res1_) * res_[0] + D2 (res2_) * v3, low = res_[1] + D2 (res2_) * res_[0] + D2 (res3_) * v3;
        res_[0] = D2 (2.0) * v1 - res_[0];
        res_[1] = D2 (2.0) * low - res_[1];
        const D2 high = x - D2 (resK_) * v1 - low;

        const D2 swing = (low * low + v1 * v1) * D2 (1 / (travel_ * travel_));
        press_ = press_ + (swing - press_) * pick (swing, press_, D2 (pressIn_), D2 (pressOut_));

        // What stays of the swing stretches the suspension and is bent, a little more outwards than inwards. That is a change
        // of place, so its second difference is the change of sound. Only slow swings are wide: no false tones.
        const D2 u = low * D2 (1 / travel_), uu = u * u, near = D2 (1.0) / (D2 (1.0) + uu);
        const D2 held = (u * root (near) - u + D2 (0.12) * uu * near) * D2 (travel_ * bend_);
        x = high + held - D2 (2.0) * held_[0] + held_[1];
        held_[1] = held_[0];
        held_[0] = held;

        for (auto& f : air_) x = f (x);
        for (auto& f : top_) x = f (x);
        x = light_ (x);

        const D2 rigid = x;
        x = x + (before_ - x) * D2 (behind_);
        before_ = rigid;
        const D2 d0 = x - past_[1], d1 = past_[0] - past_[1];
        past_[1] = past_[0];
        past_[0] = x;
        std::array<D2, kRings> r;
        for (std::size_t k = 0; k < kRings; ++k) r[k] = loose_[k] (rigid);
        for (std::size_t m = 0; m < kRound; ++m)
        {
            const D2 y = mode_[m] (d0, d1);
            for (std::size_t k = 0; k < kRings; ++k) r[k] = r[k] + D2 (mix_[m][k]) * y;
        }
        std::array<D2, 2> bell;
        for (std::size_t m = kRound; m < kModes; ++m) bell[m % 2] = bell[m % 2] + D2 (mix_[m][0]) * mode_[m] (d0, d1);

        at_ = (at_ - 1) & (size_ - 1);
        D2 whole;
        for (std::size_t k = 0; k < kRings; ++k) { put (k, r[k]); whole = whole + D2 (area_[k]) * r[k]; }
        put (kBell2, bell[0]);
        put (kBell3, bell[1]);
        for (std::size_t k = 0; k < kDeep; ++k) put (kShade + k, shade_[k] (r[k]));
        const D2 side = side_ (whole);
        put (kSide, side);
        put (kBack, back_ (side));
    }
    /** kReach samples in a row, the newest first, which is `late` samples old. */
    const D2* read (std::size_t line, std::size_t late) const noexcept { return line_.data() + line * (size_ + kReach - 1) + ((at_ + late) & (size_ - 1)); }

    /** What each line holds for a tone, without the suspension and the heat. */
    std::array<Complex, kLines> tone (double hz) const noexcept
    {
        const Complex z1 = std::polar (1.0, -2 * kPi * hz / rate_);
        const double g = res2_ / res1_;
        const Complex s = (1.0 - z1) / (1.0 + z1) / g;
        Complex x = s * s / (s * s + s * resK_ + 1.0);
        for (const auto& f : air_) x *= answer (f.c, z1);
        for (const auto& f : top_) x *= answer (f.c, z1);
        x *= answer (light_.c, z1);
        std::array<Complex, kLines> out {};
        for (std::size_t k = 0; k < kRings; ++k) out[k] = x * answer (loose_[k], z1);
        for (std::size_t m = 0; m < kModes; ++m)
        {
            const auto& c = mode_[m];
            const Complex y = x * (1.0 - behind_ + behind_ * z1) * answer ({ c.b0.left(), c.b1.left(), -c.b0.left() - c.b1.left(), c.a1.left(), c.a2.left() }, z1);
            if (m >= kRound) out[kBell2 + m % 2] += mix_[m][0] * y;
            else for (std::size_t k = 0; k < kRings; ++k) out[k] += mix_[m][k] * y;
        }
        for (std::size_t k = 0; k < kRings; ++k) out[kSide] += area_[k] * out[k];
        for (std::size_t k = 0; k < kDeep; ++k) out[kShade + k] = out[k] * answer (shade_[k], z1);
        out[kSide] *= answer (side_.c, z1);
        out[kBack] = out[kSide] * answer (back_, z1);
        return out;
    }

    const std::array<Point, kPoints>& points() const noexcept { return points_; }
    const Box& box() const noexcept { return box_; }
    double cone() const noexcept { return cone_; }
    /** What the ways of a line are longer by, in seconds. */
    double shift (std::size_t line) const noexcept { return early_[line]; }
    double rate() const noexcept { return rate_; }
    const Between& between() const noexcept { return between_; }

private:
    struct Mode
    {
        D2 b0, b1, a1, a2, y1, y2;
        D2 operator() (D2 d0, D2 d1) noexcept
        {
            const D2 y = b0 * d0 + b1 * d1 - a1 * y1 - a2 * y2;
            y2 = y1;
            y1 = y;
            return y;
        }
    };
    void put (std::size_t line, D2 x) noexcept
    {
        D2* const p = line_.data() + line * (size_ + kReach - 1);
        p[at_] = x;
        if (at_ < kReach - 1) p[at_ + size_] = x; // so that a stretch never wraps
    }

    double rate_ = 48000;
    Box box_ {};
    double cone_ = 0;
    Between between_;
    static constexpr double kMostHeat = 0.2;    // 2 dB
    D2 heat_, press_;
    Pole paper_;
    double warm_ = 1, warmFast_ = 1, hot_ = 1, pressIn_ = 1, pressOut_ = 1;
    bool hurry_ = false;
    std::array<D2, 2> res_, held_, past_;
    D2 before_;
    double behind_ = 0;
    double res1_ = 1, res2_ = 0, res3_ = 0, resK_ = 1, travel_ = 1, bend_ = 1;
    std::array<Biquad, 2> air_, top_;
    Biquad light_;
    std::array<double, kRings> radius_ {}, area_ {}, depth_ {};
    std::array<Soft, kRings> loose_;
    std::array<Soft, kDeep> shade_;
    std::array<Mode, kModes> mode_;
    std::array<std::array<double, kRings>, kModes> mix_ {};
    std::array<Point, kPoints> points_ {};
    Biquad side_;
    Soft back_;
    std::array<double, kLines> early_ {};
    std::vector<D2> line_;
    std::size_t size_ = 1, at_ = 0;
};

//======================================================================================================================
/** The ways from all points to a microphone, before anything is rounded to samples. */
struct Ways
{
    struct Way { std::size_t line = 0; double seconds = 0, all = 0, front = 0; }; // loud = way.all * mic.all + way.front * mic.front
    std::array<Way, kMostTaps> way;
    std::size_t count = 0;

    void add (std::size_t line, double metres, double weight, double cosine, double late = 0) noexcept
    {
        way[count++] = { line, metres / kSound + late, weight / metres, weight / metres * cosine };
    }
    Ways (const Speakers& s, double edge, double far) noexcept
    {
        const auto& box = s.box();
        const double x = 0.94 * s.cone() * edge, d = metres (far);
        double first = 1;
        for (const auto& p : s.points())
        {
            const double dx = p.x - x, z = d + p.depth, way2 = dx * dx + p.y * p.y + z * z;
            const double path = std::sqrt (way2 + 0.02 * 0.02); // a point stands for a patch of paper
            // The cap sits deep in the paper: who looks at it from the side hears its highs round the wall.
            const double shade = p.line < kDeep ? std::min (1.0, 1.6 * (dx * dx + p.y * p.y) / way2) : 0;
            add (p.line, path, p.weight * (1 - shade), z / path, p.late);
            if (p.line < kDeep) add (kShade + p.line, path, p.weight * shade, z / path, p.late);
            first = std::min (first, path / kSound + p.late);
        }
        const double z = d + 0.03;
        for (int i = 0; i < box.numOthers; ++i)
        {
            const auto& o = box.others[static_cast<std::size_t> (i)];
            const double path = std::sqrt ((o.x - x) * (o.x - x) + o.y * o.y + z * z);
            add (kSide, path, 1, z / path);
        }
        for (const double e : box.edges)
        {
            const double back = std::sqrt (e * e + z * z);
            add (kSide, e + back, -0.35, z / back);
        }
        const double all = box.speakers;
        const double floor = std::sqrt (4 * box.floor * box.floor + z * z);
        add (kBack, floor, 0.5 * std::sqrt (all), z / floor);
        if (box.open > 0)
        {
            // The back of the cone pushes when the front pulls. Round the edge, and off a wall behind. Either way it comes
            // in from the side, where a figure of eight hears little.
            const double side = z / std::sqrt (z * z + 0.09);
            add (kBack, d + box.around, -box.open * all * 0.8, side);
            add (kBack, d + 1.6, -box.open * all * 0.4, side);
        }
        for (std::size_t i = 0; i < count; ++i) way[i].seconds = std::max (0.0, way[i].seconds - first + s.shift (way[i].line));
    }
};

/** The microphone's own tone, and how near a source lifts its lows. */
struct Voice
{
    double all = 0, front = 0;
    Coefs low, presence, air, top;

    Voice() = default;
    Voice (const Place& p, double rate) noexcept
    {
        Microphone m {};
        const auto& table = microphones();
        double lowHz = 0, presenceHz = 0, airHz = 0, topHz = 0;
        for (std::size_t i = 0; i < table.size(); ++i)
        {
            const double w = p.kind[i];
            const auto& t = table[i];
            all += w * t.all;
            front += w * t.front;
            lowHz += w * t.lowHz;
            presenceHz += w * t.presence.hz; m.presence.db += w * t.presence.db; m.presence.q += w * t.presence.q;
            airHz += w * t.air.hz;           m.air.db += w * t.air.db;           m.air.q += w * t.air.q;
            topHz += w * t.topHz;            m.topQ += w * t.topQ;
        }
        // Pressure difference grows towards the lows as 1 + c / (jwr) near a source. A cone is wide, so it is never very near.
        const double r = metres (p.far) + 0.09, lift = front / (all + front) * kSound / (2 * kPi * r), end = 30, unit = 100;
        low = bilinear (1, (lift + end) / unit, 0, 1, (end + lowHz) / unit, end * lowHz / (unit * unit), unit, rate);
        presence = matchedBell (presenceHz, m.presence.db, m.presence.q, rate);
        air = matchedBell (airHz, m.air.db, m.air.q, rate);
        top = matchedLowPass (topHz, m.topQ, rate);
    }
};

/** For every microphone and a net of places: how much gain keeps the level while a knob turns, and how long to wait so
    that the cone's sound arrives as from the default place, whatever stands nearest. Two microphones then don't hollow
    each other out. */
class Levels
{
public:
    void prepare (const Speakers& s, double levelDb)
    {
        std::array<std::array<Complex, kLines>, kTones> heard;
        std::array<double, kTones> hz;
        std::array<std::array<double, kTones>, kPlayed.size()> weight;
        for (std::size_t t = 0; t < kTones; ++t)
        {
            hz[t] = 40 * std::exp2 (static_cast<double> (t) / 6);
            heard[t] = s.tone (hz[t]);
        }
        for (std::size_t a = 0; a < kPlayed.size(); ++a)
        {
            const auto& p = kPlayed[a];
            double all = 0;
            for (std::size_t t = 0; t < kTones; ++t) all += weight[a][t] = std::pow (10.0, ((t % 2 == 0 ? p[t / 2] : 0.5 * (p[t / 2] + p[t / 2 + 1])) + (hz[t] < kPlayedLowsHz ? kPlayedLows : 0)) / 10) * hz[t];
            for (auto& w : weight[a]) w /= all;
        }
        const auto sum = [&] (const Ways& ways, std::size_t t, Complex& round, Complex& front)
        {
            round = front = 0;
            for (std::size_t i = 0; i < ways.count; ++i)
            {
                const auto& w = ways.way[i];
                const Complex y = heard[t][w.line] * std::polar (1.0, -2 * kPi * hz[t] * w.seconds);
                round += w.all * y;
                front += w.front * y;
            }
        };
        std::array<Complex, kTones> normal;
        for (std::size_t t = 0; t < kTones; ++t)
        {
            Complex front;
            sum (Ways (s, 0.3, 0.25), t, normal[t], front);
            normal[t] *= std::polar (1.0, -2 * kPi * hz[t] * 5.0e-5); // it waits a little too, for those that come later
        }
        for (std::size_t e = 0; e <= kEdge; ++e)
            for (std::size_t f = 0; f <= kFar; ++f)
            {
                const double edge = static_cast<double> (e) / kEdge, far = static_cast<double> (f) / kFar;
                const Ways ways (s, edge, far);
                std::array<std::array<double, kNumMics>, kPlayed.size()> power {};
                const std::array<Voice, kNumMics> voice { voiceOf (0, far, s.rate()), voiceOf (1, far, s.rate()), voiceOf (2, far, s.rate()) };
                std::array<Complex, kTones> like {};
                for (std::size_t t = 0; t < kTones; ++t)
                {
                    Complex round, front;
                    sum (ways, t, round, front);
                    if (hz[t] > 600 && hz[t] < 5000) like[t] = round * std::conj (normal[t]) / std::sqrt (std::norm (round) + 1e-12) / std::sqrt (std::norm (normal[t]) + 1e-12);
                    const Complex z1 = std::polar (1.0, -2 * kPi * hz[t] / s.rate());
                    for (std::size_t k = 0; k < kNumMics; ++k)
                    {
                        const auto& v = voice[k];
                        const double p = std::norm ((v.all * round + v.front * front) * answer (v.low, z1) * answer (v.presence, z1) * answer (v.air, z1) * answer (v.top, z1));
                        for (std::size_t a = 0; a < kPlayed.size(); ++a) power[a][k] += weight[a][t] * p;
                    }
                }
                for (std::size_t k = 0; k < kNumMics; ++k)
                {
                    double mean = 0;
                    for (const auto& p : power) mean += 10 * std::log10 (p[k]) / static_cast<double> (power.size());
                    db_[k][e][f] = levelDb - mean;
                }
                double best = -1e9;
                for (int i = 0; i <= 40; ++i)
                {
                    const double wait = 5.0e-6 * i;
                    double sameness = 0;
                    for (std::size_t t = 0; t < kTones; ++t) sameness += std::real (like[t] * std::polar (1.0, -2 * kPi * hz[t] * wait));
                    if (sameness > best) { best = sameness; wait_[e][f] = wait; }
                }
            }
    }
    struct At { double gain, wait; };
    At at (const Place& p) const noexcept
    {
        const double e = p.edge * kEdge, f = p.far * kFar;
        const auto i = std::min (kEdge - 1, static_cast<std::size_t> (e)), j = std::min (kFar - 1, static_cast<std::size_t> (f));
        const double a = e - static_cast<double> (i), b = f - static_cast<double> (j);
        const auto between = [&] (const Net& t) { return (1 - a) * ((1 - b) * t[i][j] + b * t[i][j + 1]) + a * ((1 - b) * t[i + 1][j] + b * t[i + 1][j + 1]); };
        double db = 0;
        for (std::size_t k = 0; k < kNumMics; ++k) db += p.kind[k] * between (db_[k]);
        return { fromDb (db), between (wait_) };
    }

private:
    static constexpr std::size_t kEdge = 8, kFar = 8;
    using Net = std::array<std::array<double, kFar + 1>, kEdge + 1>;
    static Voice voiceOf (std::size_t kind, double far, double rate) noexcept
    {
        Place p;
        p.far = far;
        p.kind = {};
        p.kind[kind] = 1;
        return Voice (p, rate);
    }
    std::array<Net, kNumMics> db_ {};
    Net wait_ {};
};

//======================================================================================================================
/** One microphone at work. */
class Ear
{
public:
    void clear() noexcept { for (auto* f : { &low_, &presence_, &air_, &top_ }) f->clear(); }

    /** At once, or over the next samples. */
    void tune (const Speakers& s, const Levels& levels, const Place& p, int samples) noexcept
    {
        // Across the cone only the ways change, not the microphone's own tone.
        if (samples == 0 || p.far != far_ || p.kind != kind_)
        {
            voice_ = Voice (p, s.rate());
            far_ = p.far;
            kind_ = p.kind;
            low_.go (voice_.low, samples);
            presence_.go (voice_.presence, samples);
            air_.go (voice_.air, samples);
            top_.go (voice_.top, samples);
        }
        const auto& v = voice_;

        now_ ^= 1;
        auto& taps = taps_[now_];
        const Ways ways (s, p.edge, p.far);
        const auto [gain, wait] = levels.at (p);
        taps.count = 0;
        for (std::size_t i = 0; i < ways.count; ++i)
        {
            const auto& w = ways.way[i];
            const double late = (w.seconds + wait) * s.rate(), g = gain * (w.all * v.all + w.front * v.front);
            const auto whole = static_cast<std::size_t> (late);
            if (g == 0) continue;
            const auto c = s.between() (late - static_cast<double> (whole));
            taps.tap[taps.count++] = { w.line, whole, { D2 (g * c[0]), D2 (g * c[1]), D2 (g * c[2]), D2 (g * c[3]) } };
        }
        left_ = samples;
        step_ = samples > 0 ? 1.0 / samples : 0;
    }
    D2 operator() (const Speakers& s) noexcept
    {
        D2 x = sum (s, taps_[now_]);
        if (left_ > 0)
        {
            --left_;
            x = x + (sum (s, taps_[now_ ^ 1]) - x) * D2 (left_ * step_);
        }
        return top_ (air_ (presence_ (low_ (x))));
    }

private:
    struct Tap { std::size_t line = 0, late = 0; std::array<D2, kReach> c; };
    struct Taps { std::array<Tap, kMostTaps> tap; std::size_t count = 0; };
    D2 sum (const Speakers& s, const Taps& taps) const noexcept
    {
        D2 a, b;
        for (std::size_t i = 0; i < taps.count; ++i)
        {
            const auto& t = taps.tap[i];
            const D2* const x = s.read (t.line, t.late);
            a = a + (t.c[0] * x[0] + t.c[1] * x[1]);
            b = b + (t.c[2] * x[2] + t.c[3] * x[3]);
        }
        return a + b;
    }

    std::array<Taps, 2> taps_ {};
    std::size_t now_ = 0;
    int left_ = 0;
    double step_ = 0, far_ = 0;
    std::array<double, kNumMics> kind_ {};
    Voice voice_;
    Biquad low_, presence_, air_, top_;
};

/** Goes to its target in about 25 ms. One step for each tick. */
struct Glide
{
    double now = 0, to = 0;
    bool moving() const noexcept { return now != to; }
    void snap() noexcept { now = to; }
    void step (double share) noexcept
    {
        now += (to - now) * share;
        if (std::abs (to - now) < 1.0e-5) now = to;
    }
};

class MicCabinet final : public tkt::Processor
{
public:
    explicit MicCabinet (const CabinetModel& m) : model_ (&m) { mic_[1].kind = 1; mic_[1].edge.to = 0.6; mic_[1].far.to = 0.4; }

    void prepare (double rate, int) override
    {
        speakers_.prepare (rate, *model_);
        levels_.prepare (speakers_, model_->levelDb);
        tick_ = 32;
        for (double r = rate; r > 70000; r /= 2) tick_ *= 2;
        share_ = perSample (0.008, rate / tick_);
        settleTicks_ = static_cast<int> (0.010 * rate / tick_);
        reset();
    }
    void reset() noexcept override
    {
        speakers_.clear();
        speakers_.hurry (false);
        at_ = 0;
        settle_ = 0;
        fresh_ = true;
    }
    void setParam (int index, float normalised) noexcept override
    {
        double x = 0;
        if (! readParam (normalised, x)) return;
        const auto kind = static_cast<std::size_t> (std::clamp (std::lround (15 * x), 0L, static_cast<long> (kNumMics - 1)));
        switch (index)
        {
            case CabMic:       mic_[0].kind = kind; break;
            case CabPosition:  mic_[0].edge.to = x; break;
            case CabDistance:  mic_[0].far.to = x; break;
            case CabMic2:      mic_[1].kind = kind; break;
            case CabPosition2: mic_[1].edge.to = x; break;
            case CabDistance2: mic_[1].far.to = x; break;
            case CabBlend:     blend_.to = x; break;
            default: break;
        }
    }
    void process (float* l, float* r, int n, const tkt::Context&) noexcept override
    {
        // What was set before the first sample stands there from the start. So it doesn't matter what was played or set earlier.
        if (fresh_ && n > 0)
        {
            fresh_ = false;
            blend_.snap();
            for (std::size_t i = 0; i < mic_.size(); ++i)
            {
                start (mic_[i]);
                mic_[i].loud.go (loudness (i), 0);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            if (at_ == 0) turn();
            if (++at_ == tick_) at_ = 0;
            speakers_.push (D2 (tame (l[i]), tame (r[i])));
            D2 y;
            for (auto& m : mic_) if (m.heard) y = y + m.ear (speakers_) * D2 (m.loud.next());
            l[i] = static_cast<float> (y.left());
            r[i] = static_cast<float> (y.right());
        }
    }
    int latencySamples() const noexcept override { return 0; }
    void hurry (bool on) noexcept override { speakers_.hurry (on); }
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const MicCabinet&> (other); return true; }

private:
    struct Mic
    {
        Ear ear;
        Glide edge { 0.3, 0.3 }, far { 0.25, 0.25 };
        std::array<Glide, kNumMics> is;
        std::size_t kind = 0;
        Ramp loud;
        bool heard = false;

        Place place() const noexcept { return { edge.now, far.now, { is[0].now, is[1].now, is[2].now } }; }
        void aim() noexcept { for (std::size_t k = 0; k < is.size(); ++k) is[k].to = k == kind ? 1 : 0; }
        bool moving() const noexcept { return edge.moving() || far.moving() || is[0].moving() || is[1].moving() || is[2].moving(); }
    };

    /** Two microphones on one cone are alike, but not the same, and lose a little where they meet. */
    double loudness (std::size_t mic) const noexcept
    {
        constexpr double alike = 0.75;
        const double b = blend_.now, a = 1 - b;
        return (mic == 0 ? a : b) / std::sqrt (a * a + b * b + 2 * alike * a * b);
    }
    /** From silence, at its place. One that is not heard costs nothing, so it knows nothing either. */
    void start (Mic& m) noexcept
    {
        m.aim();
        m.edge.snap();
        m.far.snap();
        for (auto& k : m.is) k.snap();
        m.ear.clear();
        m.ear.tune (speakers_, levels_, m.place(), 0);
        m.heard = loudness (static_cast<std::size_t> (&m - mic_.data())) > 0;
    }
    /** Every tick_ samples since reset(), so that the blocks don't matter. */
    void turn() noexcept
    {
        // One that comes in listens for a moment before it is heard, so that its filters have settled.
        bool blending = blend_.moving();
        for (std::size_t i = 0; i < mic_.size(); ++i)
            if (auto& m = mic_[i]; blending && ! m.heard) { start (m); m.heard = true; m.loud.go (0, 0); settle_ = settleTicks_; }
        if (blending && settle_ > 0) { --settle_; blending = false; }
        if (blending) blend_.step (share_);
        for (std::size_t i = 0; i < mic_.size(); ++i)
        {
            auto& m = mic_[i];
            if (! m.heard) continue;
            if (blending) m.loud.go (loudness (i), tick_);
            else if (! blend_.moving() && m.loud.to <= 0) { m.heard = false; continue; }
            m.aim();
            if (! m.moving()) continue;
            m.edge.step (share_);
            m.far.step (share_);
            for (auto& k : m.is) k.step (share_);
            m.ear.tune (speakers_, levels_, m.place(), tick_);
        }
    }

    const CabinetModel* model_;
    Speakers speakers_;
    Levels levels_;
    std::array<Mic, 2> mic_;
    Glide blend_;
    int tick_ = 32, at_ = 0;   // samples from one look at the knobs to the next, about 0.7 ms
    double share_ = 1;
    bool fresh_ = true;
    int settle_ = 0, settleTicks_ = 0;
};

} // namespace

std::unique_ptr<tkt::Processor> makeMicCabinet (const CabinetModel& m) { return std::make_unique<MicCabinet> (m); }

} // namespace poljin::cab
