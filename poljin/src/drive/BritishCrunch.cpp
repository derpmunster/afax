#include "BritishCrunch.h"

namespace poljin::drive {

FollowerCurves::FollowerCurves (const TubeKind& t, const GridKind& kind, double supply, double rk, double openGrid, double feed, double loadIn) : load (loadIn)
{
    // The cathode's current is the plate's and the grid's together.
    double g = 0;
    const auto solve = [&] (double open, double source, double r, bool draws = true)
    {
        return root (0, (supply - source) / r, [&] (double i)
        {
            const double vk = source + r * i;
            g = ! draws ? 0 : root (0, std::max (0.0, (open - vk) / feed) + kind.leak, [&] (double x) { return kind.leak * std::exp (std::min (200.0, (open - vk - x * (feed + kind.own)) / kind.thermal)) - x; });
            return triode (t, open - vk - g * feed, supply - vk) + g - i;
        });
    };
    idle = solve (openGrid, 0, rk);
    const double source = idle * (rk - load);
    current = Curve (-260, 160, 1050, [&] (double x) { return solve (openGrid + x, source, load); });
    grid = Curve (-260, 160, 1050, [&] (double x) { solve (openGrid + x, source, load); return g; });
    const auto free = [&] (double x) { return solve (openGrid + x, source, load, false); };
    const double begins = root (0, 160, [&] (double x) { return 0.22 - (openGrid + x - source - load * free (x)); });
    slope = (free (begins + 2) - free (begins - 2)) / 4;
    rises = 1 - load * slope;
    draws = begins - kind.silent / rises; // a millionth of what it draws there
    gridRest = draws < 0 ? grid (D1 (0.0)).v : 0;
}

/** kilohm, nF, V. */
struct BritishParts
{
    double plate1 = 100, rk1 = 2.7, ck1 = 680, coupling = 22, bright = 0.1, rk2 = 0.82, ck2 = 680, follower = 100;
    double treble = 0.47, slope = 33, trebles = 250, middles = 25; ///< the stack: its small capacitor, its resistor, two of its pots
    GridKind grid = kColdGrid;                  ///< Crunch and Lead stay with Koren's until somebody has listened
};
static constexpr BritishParts partsOf (British k) noexcept
{
    BritishParts p;
    if (k == British::Lead) { p.coupling = 4.7; p.bright = 0.47; }
    if (k == British::Chime) p = { 220, 1.5, 25000, 4.7, 0.12, 1.5, 25000, 56, 0.056, 100, 1000, 20, kWarmGrid };
    return p;
}
static constexpr double kColdFoot = 10; ///< kilohm under the cold clipper
struct BritishCurves
{
    static constexpr double kSupply = 300, kPlate = 100, kFeed = 60;
    static double beside (double a, double b) noexcept { return a * b / (a + b); }
    BritishParts parts;
    GridCurrent grid;
    StageCurves one { k12AX7, 270, parts.plate1, parts.rk1, beside (parts.plate1, 700) };
    StageCurves cold { k12AX7, kSupply, 100, kColdFoot, beside (100, 800), true };
    StageCurves two { k12AX7, kSupply, kPlate, parts.rk2, kPlate };
    FollowerCurves follower { k12AX7, parts.grid, kSupply, parts.follower, kSupply - two.idle * kPlate, kFeed, parts.follower < 100 ? 40.0 : 32.0 };
    PowerCurves power;
    BritishCurves (const BritishParts& p, const PowerParts& last) : parts (p), power (last) {}
};
template <British kKind> static const BritishCurves& curves()
{
    // Steps in parts would cost both of these half as much again, for 1 to 5 dB less aliasing in Chime and none in Lead.
    // OPEN: between Chime's inverter and its tail of 47 k stand 1.2 k, not the 0.47 k here: https://ampbooks.com/mobile/classic-circuits/vox-ac15 and
    // https://music-electronics-forum.com/forum/amplification/guitar-amps/theory-design/9013-long-tail-component-values?t=8783
    // With 1.2 k (one number here and one in tools/reference/amps.py) the seventh harmonic, 26 and 38 dB under the note, is
    // 5.2 dB off in the preamp and 11 dB with Gain at 0.1, more than the tests allow. It also needs the inverter's second grid to
    // follow the foot through its 1 M and 100 nF, which PowerStage.h leaves out: without that the note is 1.6 dB off, with it 0.9.
    // OPEN: its EL84 share 130 ohms at their cathodes (the first of these and https://www.voxac30.org.uk/vox_ac15_second_circuit.html).
    // Here their bias is held still at 36 mA each, so it doesn't rise under a loud note.
    // Chime's one pair of EL84 runs at 9 W a tube and meets its load of 8 k before either of them shuts by much.
    static const BritishCurves c (partsOf (kKind), kKind == British::Chime ? PowerParts { k12AX7, kEL84, 290, 47, 100, 1.5, 320, 36, 8, 90, 40, 3.5, 1e6, partsOf (kKind).grid, 1e9, 0.2, 0.47 }
                                                                          : PowerParts { k12AX7, kEL34, 320, 10, 22, 5.6, 440, 38, 3.4, 95, 40, 4, 47, partsOf (kKind).grid, kKind == British::Lead ? 1e9 : 3, kKind == British::Lead ? 0.2 : 0.02 });
    return c;
}

template <typename V, British kKind> BritishAmp<V, kKind>::BritishAmp() : c_ (&curves<kKind>()) {}

static constexpr double kInverterCapacitance = 0.07, kInverterLeak = 1000;
static constexpr double kColdCapacitance = kPlateToGrid * 7 + 0.0023; ///< the cold clipper's gain is only about 6

template <typename V, British kKind> void BritishAmp<V, kKind>::prepare (double rate) noexcept
{
    h_ = 1e6 / rate;
    one_.prepare (c_->one, k12AX7, c_->parts.ck1, h_);
    two_.prepare (c_->two, k12AX7, c_->parts.ck2, h_);
    follower_.prepare (c_->follower, k12AX7);
    miller_.prepare (h_);
    inK_ = h_ / (h_ + 34 * kGridCapacitance);
    inFeed_ = c_->grid.feed (34 * inK_, c_->parts.grid, -c_->one.cathode);
    power_.prepare (c_->power, h_);
    if constexpr (kLead) { cold_.prepare (c_->cold, k12AX7, 1e12, h_); between(); }
}

template <typename V, British kKind> void BritishAmp<V, kKind>::clear() noexcept
{
    inGrid_ = plate_ = V (0.0);
    one_.clear();
    two_.clear();
    if constexpr (kLead) { cold_.clear(); between_.clear(); }
    miller_.clear();
    follower_.clear();
    gain_.clear();
    tone_.clear();
    power_.clear();
}

template <typename V, British kKind> void BritishAmp<V, kKind>::gain (double turn, int samples) noexcept
{
    const double volume = 0.0003 + 0.9997 * turn; // a linear pot here, so that the crunch begins before the middle
    Plan p;
    p.r (P, -1, c_->parts.plate1);
    p.c (P, X, c_->parts.coupling);
    p.r (X, W, 1000 * (1 - volume));
    p.c (X, W, c_->parts.bright);
    p.r (W, -1, 1000 * volume);
    p.r (W, G, 470);
    p.c (W, G, 0.47);
    p.r (G, -1, 470);
    p.c (G, -1, kLead ? kColdCapacitance : kGridCapacitance);
    p.in (P);
    p.in (G);
    const auto s = p.solve (h_);
    gain_.go (s, P, samples);
    gridFeed_ = c_->grid.feed (s.b[3][1], c_->parts.grid, kLead ? -c_->cold.cathode : -c_->two.cathode);
}

/** From the cold clipper to the second triode. Nothing there is turned. */
template <typename V, British kKind> void BritishAmp<V, kKind>::between() noexcept
{
    Plan p;
    p.r (P, -1, 100);
    p.c (P, X, 4.7);
    p.r (X, G, 470);
    p.c (X, G, 0.47);
    p.r (G, -1, 470);
    p.c (G, -1, kGridCapacitance);
    p.r (W, -1, 1); // not used
    p.in (P);
    p.in (G);
    const auto s = p.solve (h_);
    between_.go (s, P, 0);
    coldFeed_ = c_->grid.feed (s.b[2][1], c_->parts.grid, -c_->two.cathode);
}

template <typename V, British kKind> void BritishAmp<V, kKind>::tone (double bass, double middle, double treble, double master, double presence, int samples) noexcept
{
    const double volume = audioTaper (master);
    Plan p;
    const auto& z = c_->parts;
    p.r (K, -1, z.follower);
    p.c (K, T, z.treble);
    p.r (K, A, z.slope);
    p.r (T, O, z.trebles * (1 - treble));
    p.r (O, T2, z.trebles * treble);
    p.c (A, T2, 22);
    p.r (T2, M, 1000 * audioTaper (bass));
    p.r (M, MW, z.middles * (1 - middle));
    p.r (MW, -1, z.middles * middle);
    p.c (A, MW, 22);
    p.r (O, Q, 1000 * (1 - volume));
    p.r (Q, -1, 1000 * volume);
    p.c (Q, I, 22);
    p.r (I, -1, kInverterLeak);
    p.c (I, -1, kInverterCapacitance);
    if (kChime)
    {
        p.c (I, N, 0.47);
        p.r (N, -1, 2 + 1000 * presence * presence);
    }
    p.in (K);
    p.in (I);
    const auto s = p.solve (h_);
    tone_.go (s, K, samples);
    lastFeed_ = power_.gridFeed (c_->grid, s.b[4][1]);
}

template <typename V, British kKind> V BritishAmp<V, kKind>::before (V in) noexcept
{
    const auto& c = *c_;
    gain_.slide();
    tone_.slide();

    // Each stage works on what the one before it gave a step ago, 5 microseconds. A processor can then do them side by side.
    // A grid's own current counts at once, so the grid is read again after it.
    V grid2;
    if constexpr (kLead)
    {
        grid2 = c.grid (between_.x (2) - two_.cathode, coldFeed_);
        between_.add (1, miller_.missing - grid2);
        // The cold clipper's cathode goes along with its grid.
        gain_.add (1, V (0.0) - c.grid (gain_.x (3) - cold_.now * V (kColdFoot), gridFeed_));
    }
    else
    {
        grid2 = c.grid (gain_.x (3) - two_.cathode, gridFeed_);
        gain_.add (1, miller_.missing - grid2);
    }
    const V at = [this] { if constexpr (kLead) return between_.x (2); else return gain_.x (3); }();
    if constexpr (kLead)
    {
        between_.step();
        between_.add (0, V (0.0) - cold_ (gain_.x (3), V (0.0), between_.held(), between_.reach(), 1));
    }
    const V pull = follower_.grid * V (BritishCurves::kPlate);
    const V open = plate_;       // the second plate without the follower's grid
    const V plate = (two_ (at, grid2, V (0.0) - pull, V (BritishCurves::kPlate), hurry_)) * V (-BritishCurves::kPlate) - pull;
    plate_ = plate + follower_.grid * V (BritishCurves::kFeed);
    miller_ (at, plate);
    tone_.step();
    tone_.add (0, follower_ (open, tone_.held(), tone_.reach()));

    const V open1 = inGrid_ + (in - inGrid_) * V (inK_), grid1 = c.grid (open1 - one_.cathode, inFeed_);
    inGrid_ = open1 - V (inFeed_.r) * grid1;
    gain_.step();
    gain_.add (0, V (0.0) - one_ (inGrid_, grid1, gain_.held(), gain_.reach(), hurry_));

    const V grid3 = power_.inverterGrid (c.grid, tone_.x (4), lastFeed_);
    tone_.add (1, power_.foot() * V (1 / kInverterLeak) - grid3);
    return tone_.x (4);
}

template class BritishAmp<D1, British::Crunch>;
template class BritishAmp<D2, British::Crunch>;
template class BritishAmp<D1, British::Chime>;
template class BritishAmp<D2, British::Chime>;
template class BritishAmp<D1, British::Lead>;
template class BritishAmp<D2, British::Lead>;

} // namespace poljin::drive
