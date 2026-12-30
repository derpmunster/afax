#include "AmericanClean.h"

namespace poljin::drive {

struct AmericanClean::Curves
{
    GridCurrent grid;
    StageCurves one { k12AX7, 270, 100, 1.5, 100 * 95.0 / 195.0 };
    StageCurves two { k12AX7, 270, 100, 1.5, 100 * 330.0 / 430.0 };
    PowerCurves power { { k12AT7, k6L6GC, 400, 22, 100, 1.5, 450, 38, 4.2, 82, 45, 4.5, 27 } };
};

const AmericanClean::Curves& AmericanClean::curves() { static const Curves c; return c; }

AmericanClean::AmericanClean() : c_ (&curves()) {}

static constexpr double kGridCapacitance = Miller::kWhole;
static constexpr double kInverterCapacitance = 0.05, kInverterLeak = 1000;

void AmericanClean::prepare (double rate) noexcept
{
    h_ = 1e6 / rate;
    one_.prepare (c_->one, k12AX7, 25000, h_);
    two_.prepare (c_->two, k12AX7, 25000, h_);
    miller_.prepare (h_);
    inK_ = h_ / (h_ + 34 * kGridCapacitance);
    inFeed_ = GridCurrent::feed (34 * inK_);
    power_.prepare (c_->power, h_);
}

void AmericanClean::clear() noexcept
{
    inGrid_ = D2 (0.0);
    one_.clear();
    two_.clear();
    miller_.clear();
    tone_.clear();
    master_.clear();
    power_.clear();
}

void AmericanClean::tone (double gain, double bass, double middle, double treble, int samples) noexcept
{
    const double volume = audioTaper (gain);
    Plan p;
    p.r (P, -1, 100);
    p.c (P, T, 0.25);
    p.r (P, A, 100);
    p.r (T, O, 250 * (1 - treble));
    p.r (O, T2, 250 * treble);
    p.c (A, T2, 100);
    p.r (T2, M, 250 * audioTaper (bass));
    p.c (A, M, 47);
    p.r (M, -1, 10 * middle);
    p.r (O, G, 1000 * (1 - volume));
    p.c (O, G, 0.047);
    p.r (G, -1, 1000 * volume);
    p.c (G, -1, kGridCapacitance);
    p.in (P);
    p.in (G);
    const auto s = p.solve (h_);
    tone_.go (s, { P }, samples);
    gridFeed_ = GridCurrent::feed (s.b[4][1]);
}

void AmericanClean::master (double turn, int samples) noexcept
{
    const double volume = audioTaper (turn);
    Plan p;
    p.r (P2, -1, 100);
    p.c (P2, X, 47);
    p.r (X, W, 1000 * (1 - volume));
    p.r (W, -1, 1000 * volume);
    p.r (W, Y, 220);
    p.r (Y, -1, 220);
    p.c (Y, I, 1);
    p.r (I, -1, kInverterLeak);
    p.c (I, -1, kInverterCapacitance);
    p.in (P2);
    p.in (I);
    const auto s = p.solve (h_);
    master_.go (s, { P2 }, samples);
    lastFeed_ = GridCurrent::feed (s.b[2][1], power_.gridShare());
}

D2 AmericanClean::before (D2 in) noexcept
{
    const auto& c = *c_;
    tone_.slide();
    master_.slide();

    const D2 open1 = inGrid_ + (in - inGrid_) * D2 (inK_), grid1 = c.grid (open1 - one_.cathode, inFeed_);
    inGrid_ = open1 - D2 (inFeed_.r) * grid1;
    tone_.step();
    tone_.add (0, D2 (0.0) - one_ (inGrid_, grid1, tone_.at (0), tone_.reach (0), hurry_));

    const D2 grid2 = c.grid (tone_.x[4] - two_.cathode, gridFeed_);
    tone_.add (1, miller_.missing - grid2);
    master_.step();
    const D2 held = master_.at (0), current = two_ (tone_.x[4], grid2, held, master_.reach (0), hurry_);
    master_.add (0, D2 (0.0) - current);
    miller_ (tone_.x[4], held - D2 (master_.reach (0)) * current);

    const D2 grid3 = power_.inverterGrid (c.grid, master_.x[2], lastFeed_);
    master_.add (1, power_.foot() * D2 (1 / kInverterLeak) - grid3);
    return master_.x[2];
}

} // namespace poljin::drive
