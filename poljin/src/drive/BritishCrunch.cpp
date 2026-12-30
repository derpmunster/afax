#include "BritishCrunch.h"

namespace poljin::drive {

FollowerCurves::FollowerCurves (const TubeKind& t, double supply, double rk, double openGrid, double feed, double loadIn) : load (loadIn)
{
    // The cathode's current is the plate's and the grid's together.
    double g = 0;
    const auto solve = [&] (double open, double source, double r, bool draws = true)
    {
        return root (0, (supply - source) / r, [&] (double i)
        {
            const double vk = source + r * i;
            g = ! draws ? 0 : root (0, std::max (1e-9, (open - vk) / feed), [&] (double x) { return GridCurrent::kLeak * std::exp (std::min (200.0, (open - vk - x * (feed + GridCurrent::kOwn)) / GridCurrent::kThermal)) - x; });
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
    draws = begins - 0.4 / rises; // a millionth of what it draws there
}

struct BritishCrunchCurves
{
    static constexpr double kSupply = 300, kPlate = 100, kFeed = 60;
    GridCurrent grid;
    StageCurves one { k12AX7, 270, 100, 2.7, 100 * 700.0 / 800.0 };
    StageCurves two { k12AX7, kSupply, kPlate, 0.82, kPlate };
    FollowerCurves follower { k12AX7, kSupply, 100, kSupply - two.idle * kPlate, kFeed, 32 };
    PowerCurves power { { k12AX7, kEL34, 320, 10, 22, 5.6, 440, 38, 3.4, 95, 40, 4, 47 } };
};

static const BritishCrunchCurves& curves() { static const BritishCrunchCurves c; return c; }

template <typename V> BritishCrunch<V>::BritishCrunch() : c_ (&curves()) {}

static constexpr double kInverterCapacitance = 0.07, kInverterLeak = 1000;

template <typename V> void BritishCrunch<V>::prepare (double rate) noexcept
{
    h_ = 1e6 / rate;
    one_.prepare (c_->one, k12AX7, 680, h_);
    two_.prepare (c_->two, k12AX7, 680, h_);
    follower_.prepare (c_->follower, k12AX7);
    miller_.prepare (h_);
    inK_ = h_ / (h_ + 34 * kGridCapacitance);
    inFeed_ = GridCurrent::feed (34 * inK_);
    power_.prepare (c_->power, h_);
}

template <typename V> void BritishCrunch<V>::clear() noexcept
{
    inGrid_ = plate_ = V (0.0);
    one_.clear();
    two_.clear();
    miller_.clear();
    follower_.clear();
    gain_.clear();
    tone_.clear();
    power_.clear();
}

template <typename V> void BritishCrunch<V>::gain (double turn, int samples) noexcept
{
    const double volume = 0.0003 + 0.9997 * turn; // a linear pot here, so that the crunch begins before the middle
    Plan p;
    p.r (P, -1, 100);
    p.c (P, X, 22);
    p.r (X, W, 1000 * (1 - volume));
    p.c (X, W, 0.1);
    p.r (W, -1, 1000 * volume);
    p.r (W, G, 470);
    p.c (W, G, 0.47);
    p.r (G, -1, 470);
    p.c (G, -1, kGridCapacitance);
    p.in (P);
    p.in (G);
    const auto s = p.solve (h_);
    gain_.go (s, P, samples);
    gridFeed_ = GridCurrent::feed (s.b[3][1]);
}

template <typename V> void BritishCrunch<V>::tone (double bass, double middle, double treble, double master, int samples) noexcept
{
    const double volume = audioTaper (master);
    Plan p;
    p.r (K, -1, 100);
    p.c (K, T, 0.47);
    p.r (K, A, 33);
    p.r (T, O, 250 * (1 - treble));
    p.r (O, T2, 250 * treble);
    p.c (A, T2, 22);
    p.r (T2, M, 1000 * audioTaper (bass));
    p.r (M, MW, 25 * (1 - middle));
    p.r (MW, -1, 25 * middle);
    p.c (A, MW, 22);
    p.r (O, Q, 1000 * (1 - volume));
    p.r (Q, -1, 1000 * volume);
    p.c (Q, I, 22);
    p.r (I, -1, kInverterLeak);
    p.c (I, -1, kInverterCapacitance);
    p.in (K);
    p.in (I);
    const auto s = p.solve (h_);
    tone_.go (s, K, samples);
    lastFeed_ = GridCurrent::feed (s.b[4][1], power_.gridShare());
}

template <typename V> V BritishCrunch<V>::before (V in) noexcept
{
    const auto& c = *c_;
    gain_.slide();
    tone_.slide();

    // Each stage works on what the one before it gave a step ago, 5 microseconds. A processor can then do them side by side.
    const V grid2 = c.grid (gain_.x (3) - two_.cathode, gridFeed_);
    gain_.add (1, miller_.missing - grid2);
    const V pull = follower_.grid * V (BritishCrunchCurves::kPlate);
    const V open = plate_;       // the second plate without the follower's grid
    const V plate = (two_ (gain_.x (3), grid2, V (0.0) - pull, V (BritishCrunchCurves::kPlate), hurry_)) * V (-BritishCrunchCurves::kPlate) - pull;
    plate_ = plate + follower_.grid * V (BritishCrunchCurves::kFeed);
    miller_ (gain_.x (3), plate);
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

template class BritishCrunch<D1>;
template class BritishCrunch<D2>;

} // namespace poljin::drive
