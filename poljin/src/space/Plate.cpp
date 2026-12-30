// Usva's Plate and Hall. Their lines and the matrix between them are in Tank.h.
#include "Tank.h"

namespace poljin {

namespace {

using tank::Lengths;
using tank::Reflection;

/** A sheet of steel in a frame: dense from its first milliseconds, without any single reflection, open at the top, and
    able to ring for half a minute. The rounds on the way in swell and pass over into the tail within some 50 ms.

    Real steel also carries highs faster than lows. That is left out: delays that depend on the frequency are not used
    here until the patent named in docs/prompts/POLJIN.md for the spring has been read. */
struct Plate
{
    // Lengths in ms. No two have a simple ratio.
    static constexpr Lengths kMs { 23.9, 29.3, 37.1, 43.7, 53.3, 61.1, 71.9, 79.7, 89.3, 97.9, 107.3, 115.1, 124.7, 132.1, 140.3, 147.7 };
    static constexpr Lengths kTaps { 0.0, 0.31, 0.83, 1.27, 1.61, 2.23, 2.71, 3.37, 3.79, 4.43, 5.03, 5.59, 6.31, 6.89, 7.57, 8.11 };
    static constexpr Lengths kSecond { 7.9, 0.2, 14.3, 3.7, 18.7, 1.9, 10.9, 5.3, 0.9, 16.1, 4.7, 12.7, 2.9, 17.3, 9.1, 19.9 };
    static constexpr Lengths kThird { 0.1, 12.1, 4.3, 26.9, 8.9, 21.1, 1.7, 16.9, 30.7, 6.7, 23.3, 2.9, 18.1, 10.3, 28.7, 14.3 };
    static constexpr Lengths kFourth { 2.3, 5.9, 0.7, 4.1, 0.1, 6.7, 3.1, 1.3, 5.3, 1.7, 7.1, 0.4, 3.7, 6.1, 2.9, 4.7 };
    static constexpr std::array<Reflection, 0> kEarly {};
    static constexpr double kLargest = 1.2; // of all of them, with Size all the way up
    static double grown (double size) noexcept { return 0.65 * std::exp2 (0.8845 * size); }
    static double earlier (double size) noexcept { return 0.5 + 0.35 * size; }
    static constexpr double kSway = 0.00022, kSwayHz = 0.19, kSwayHzMore = 0.083; // seconds, and turns in one
    static double seconds (double decay) noexcept { return plateSeconds (decay); }
    static double highShare (double tone) noexcept { return 0.25 + 0.6 * tone; } // larger than in Room
    static double dullHz (double tone) noexcept { return 2500 * std::exp2 (2.9 * tone); }
    static constexpr double kThinHz = 110, kLess = 0.35, kFirst = 0.7, kWet = 0.18;
};

/** A hall that is larger than any that was built. First a few single reflections from far walls, then the rounds on the
    way in, long enough to grow for a tenth of a second, and a tail in lines of up to a quarter of a second, which
    lasts up to half a minute. Its highs last nearly as long as its middle when Tone is up. */
struct Hall
{
    static constexpr Lengths kMs { 67.3, 78.1, 86.9, 95.3, 103.9, 113.3, 122.9, 131.9, 142.1, 151.3, 162.7, 173.9, 184.3, 196.1, 209.3, 223.7 };
    static constexpr Lengths kTaps { 9.1, 11.3, 14.9, 17.3, 21.7, 26.3, 29.9, 33.1, 37.9, 41.3, 46.7, 51.1, 56.3, 61.7, 66.1, 71.3 };
    static constexpr Lengths kSecond { 21.1, 1.7, 39.7, 11.9, 53.9, 5.3, 29.3, 15.1, 3.1, 44.9, 13.7, 35.3, 8.3, 48.1, 24.7, 57.1 };
    static constexpr Lengths kThird { 0.7, 29.9, 10.7, 61.3, 19.9, 48.7, 4.3, 38.9, 71.9, 15.7, 53.3, 7.1, 42.1, 23.9, 66.7, 33.7 };
    static constexpr Lengths kFourth { 5.3, 14.3, 1.9, 10.1, 0.3, 16.7, 7.7, 3.1, 12.7, 4.1, 17.9, 1.1, 8.9, 15.1, 6.7, 11.3 };
    static constexpr std::array<Reflection, 6> kEarly { { { 13.7, 0, 0.9f, 0.25f }, { 19.3, 1, 0.25f, 0.9f }, { 31.1, 1, 0.7f, -0.2f }, { 38.3, 0, -0.2f, 0.7f }, { 53.9, 0, 0.5f, 0.2f }, { 62.9, 1, 0.2f, 0.5f } } };
    static constexpr double kLargest = 1.25;
    static double grown (double size) noexcept { return 0.62 * std::exp2 (size); }
    static double earlier (double size) noexcept { return 0.36 + 0.42 * size; }
    static constexpr double kSway = 0.00030, kSwayHz = 0.13, kSwayHzMore = 0.061;
    static double seconds (double decay) noexcept { return hallSeconds (decay); }
    static double highShare (double tone) noexcept { return 0.32 + 0.66 * tone; }
    static double dullHz (double tone) noexcept { return 2600 * std::exp2 (3.0 * tone); }
    static constexpr double kThinHz = 95, kLess = 0.38, kFirst = 0.55, kWet = 0.155;
};

} // namespace

std::unique_ptr<tkt::Processor> makePlate() { return std::make_unique<tank::Tank<Plate>>(); }
std::unique_ptr<tkt::Processor> makeHall() { return std::make_unique<tank::Tank<Hall>>(); }

} // namespace poljin
