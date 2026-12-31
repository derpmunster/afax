#include "CabinetData.h"

namespace poljin::cab {

/** No recording and no impulse response went into these. Sizes, resonances and boxes are what is commonly published about
    guitar speakers and their boxes. For twelve inches: free-air resonance 75 to 110 Hz, voice coil 1.75 inches, about flat to 1 kHz, 5 to 8 dB
    up between 2 and 4 kHz, and a steep end from 5 kHz. The paper's numbers (q, depth, and from `loosenHz` to `seed`) were searched for,
    so that the curve in third octaves follows that description at the middle and the edge of the cone, near and far. */
static constexpr CabinetModel twoOpen
{
    { 92, 0.80, 0.024, 0.128, 0.065, 1786, 500, { { { 4730, 0, 1.59 }, { 7500, 0, 1.40 } } }, { 2457, 12.0, 0.53 },
      900, 8703, 8.3, 6.1, 2000, 0.80, 318, 0.5, 0.5 },
    { 2, 1, { { { 0.34, 0.0 } } }, 0.75, 0.55, { 0.17, 0.26 }, 0.30, { { { 215, 1.5, 1.2 }, { 480, -1.5, 1.5 } } } },
    5.18
};

// The others, in the order of CabinetKind. Each differs from every other by 2.5 dB or more as a mean of third octaves
// ("no two are alike" in tests/CabinetTests.cpp), and says what is typical of its class.

/** A small combo with no back: one speaker, whose back wave comes round the edge soon and takes the lows away under the
    resonance. What is left sounds from 150 to 500 Hz, and the presence is broad. */
static constexpr CabinetModel oneOpen
{
    { 138, 1.71, 0.022, 0.128, 0.068, 1644, 557, { { { 4968, 0, 1.58 }, { 6689, 0, 1.40 } } }, { 2332, 13.9, 1.14 },
      982, 9069, 10.9, 8.5, 1959, 0.73, 308, 0.5, 0.45 },
    { 1, 0, {}, 0.74, 0.39, { 0.16, 0.2 }, 0.25, { { { 192, 3.1, 0.8 }, { 457, 1.6, 0.8 } } } },
    4.67
};

/** A closed box for two, with a bigger coil: full and firm from 80 to 200 Hz, a dip where the box is half a wave deep, and a
    presence that starts late. */
static constexpr CabinetModel twoClosed
{
    { 86, 1.18, 0.032, 0.128, 0.046, 2501, 489, { { { 4013, 0, 1.56 }, { 8431, 0, 1.40 } } }, { 3220, 11.5, 0.84 },
      726, 8189, 9.7, 6.8, 1502, 1.54, 338, 0.65, 0.55 },
    { 2, 1, { { { 0.34, 0 } } }, 0, 0, { 0.22, 0.27 }, 0.32, { { { 163, 2.8, 2 }, { 443, -5.9, 1 } } } },
    4.11
};

/** Four in a closed box, light paper and a small magnet: full from 100 to 400 Hz, the presence peak near 3 kHz, and the
    darkest top of the twelve-inch ones. */
static constexpr CabinetModel fourVintage
{
    { 102, 0.98, 0.022, 0.128, 0.062, 2448, 402, { { { 3675, 0, 1.77 }, { 7687, 0, 1.40 } } }, { 2608, 12.2, 1.11 },
      1014, 8229, 10.4, 6.3, 1738, 0.87, 196, 0.5, 0.45 },
    { 4, 3, { { { 0.33, 0 }, { 0, 0.33 }, { 0.33, 0.33 } } }, 0, 0, { 0.17, 0.21 }, 0.55, { { { 258, -0.3, 1 }, { 441, 5.7, 2.2 } } } },
    4.74
};

/** Four in a big, stiff box, heavy magnets: a low and well damped resonance, so the lows are tight and lean over 125 Hz, a
    scoop round 500 Hz, and more from 2 to 5 kHz than the vintage one. */
static constexpr CabinetModel fourModern
{
    { 77, 0.76, 0.032, 0.13, 0.064, 2538, 556, { { { 4432, 0, 1.70 }, { 7295, 0, 1.40 } } }, { 2711, 14.9, 0.35 },
      1190, 8779, 7.9, 8, 2118, 0.97, 46, 0.65, 0.6 },
    { 4, 3, { { { 0.34, 0 }, { 0, 0.34 }, { 0.34, 0.34 } } }, 0, 0, { 0.18, 0.2 }, 0.55, { { { 89, 2.7, 1.4 }, { 422, -3.1, 0.9 } } } },
    5.39
};

/** Four ten-inch speakers with an open back. A smaller cone beams less and its paper gives way later: the top goes on past
    6 kHz, further than in any of the others, over lean lows. */
static constexpr CabinetModel fourTensOpen
{
    { 113, 0.73, 0.019, 0.105, 0.04, 1573, 407, { { { 6434, 0, 1.77 }, { 8784, 0, 1.40 } } }, { 3275, 14, 0.35 },
      711, 8667, 9, 7.4, 3139, 0.72, 355, 0.45, 0.45 },
    { 4, 3, { { { 0.27, 0 }, { 0, 0.27 }, { 0.27, 0.27 } } }, 0.83, 0.69, { 0.14, 0.16 }, 0.32, { { { 239, -1.4, 1 }, { 675, 1, 1 } } } },
    5.32
};

/** Eight ten-inch speakers in small sealed chambers. The most from 80 to 200 Hz, no guitar speaker's presence peak, a
    gentle middle, and an end from 4 to 5 kHz. */
static constexpr CabinetModel eightTensBass
{
    { 77, 1.19, 0.025, 0.107, 0.049, 1666, 536, { { { 3584, 0, 1.33 }, { 7133, 0, 1.40 } } }, { 2150, 7.1, 0.37 },
      695, 9474, 7.6, 7.3, 1253, 1.52, 256, 0.8, 0.6 },
    { 8, 3, { { { 0.27, 0 }, { 0, 0.27 }, { 0.27, 0.27 } } }, 0, 0, { 0.15, 0.15 }, 0.7, { { { 148, 0.4, 1.6 }, { 335, -2.7, 1.7 } } } },
    4.6
};

/** One small speaker in a small box, half open: a high resonance with little under 150 Hz, all middle, and an early end. */
static constexpr CabinetModel smallBox
{
    { 204, 1.61, 0.013, 0.082, 0.022, 2044, 544, { { { 4097, 0, 1.76 }, { 7959, 0, 1.40 } } }, { 2137, 13.1, 1.03 },
      1094, 9093, 7.5, 7.1, 2050, 0.75, 244, 0.4, 0.4 },
    { 1, 0, {}, 0.67, 0.25, { 0.1, 0.15 }, 0.15, { { { 227, 5.7, 0.8 }, { 850, 5.1, 1.8 } } } },
    6.85
};

const CabinetModel* cabinetModel (CabinetKind k) noexcept
{
    switch (k)
    {
        case CabinetKind::OneOpen:       return &oneOpen;
        case CabinetKind::TwoOpen:       return &twoOpen;
        case CabinetKind::TwoClosed:     return &twoClosed;
        case CabinetKind::FourVintage:   return &fourVintage;
        case CabinetKind::FourModern:    return &fourModern;
        case CabinetKind::FourTensOpen:  return &fourTensOpen;
        case CabinetKind::EightTensBass: return &eightTensBass;
        case CabinetKind::SmallBox:      return &smallBox;
        case CabinetKind::Own:
        case CabinetKind::Count:         break;
    }
    return nullptr;
}

const std::array<Microphone, kNumMics>& microphones() noexcept
{
    static constexpr std::array<Microphone, kNumMics> table { {
        // A moving coil behind a grille: thin under 200 Hz unless it is close, and a lift around 5 kHz.
        { 0.50, 0.50, 150, { 5200, 5.0, 0.9 }, { 9500, 2.0, 1.6 }, 13500, 0.8 },
        // A ribbon hears front and back alike and nothing from the side. Deep, and soft at the top.
        { 0.00, 1.00, 28, { 3300, 1.0, 0.7 }, { 9000, -2.5, 0.7 }, 11000, 0.6 },
        // A large condenser, nearly as open to the sides as to the front.
        { 0.65, 0.35, 22, { 4200, 0.8, 0.8 }, { 10500, 3.5, 0.9 }, 19000, 0.75 },
    } };
    return table;
}

} // namespace poljin::cab
