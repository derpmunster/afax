#include "CabinetData.h"

namespace poljin::cab {

/** No recording and no impulse response went into these. Sizes, resonances and boxes are what is commonly published about
    twelve-inch guitar speakers: free-air resonance 75 to 110 Hz, voice coil 1.75 inches, about flat to 1 kHz, 5 to 8 dB
    up between 2 and 4 kHz, and a steep end from 5 kHz. The paper's numbers (from `loosenHz` to `seed`) were searched for,
    so that the curve in third octaves follows that description at the middle and the edge of the cone, near and far. */
static constexpr CabinetModel twoOpen
{
    { 92, 1.0, 0.024, 0.128, 0.059, 1950, 500, { { { 4690, 0, 1.60 }, { 7500, 0, 1.40 } } }, { 2540, 12.0, 0.51 },
      890, 9000, 6.5, 3.8, 2000, 0.80, 1043, 0.5, 0.5 },
    { 2, 1, { { { 0.34, 0.0 } } }, 0.75, 0.55, { 0.17, 0.26 }, 0.30, { { { 215, 1.5, 1.2 }, { 480, -1.5, 1.5 } } } },
    5.2
};
static constexpr CabinetModel fourVintage
{
    { 112, 1.25, 0.022, 0.128, 0.042, 1950, 500, { { { 4195, 0, 1.59 }, { 7500, 0, 1.40 } } }, { 2290, 12.0, 0.40 },
      638, 8000, 7.4, 9.0, 2000, 0.82, 232, 0.45, 0.45 },
    { 4, 3, { { { 0.33, 0.0 }, { 0.0, 0.33 }, { 0.33, 0.33 } } }, 0.0, 0.0, { 0.19, 0.21 }, 0.55, { { { 245, -1.5, 2.0 }, { 430, 2.0, 1.6 } } } },
    5.8
};

const CabinetModel* cabinetModel (CabinetKind k) noexcept
{
    switch (k)
    {
        case CabinetKind::TwoOpen:     return &twoOpen;
        case CabinetKind::FourVintage: return &fourVintage;
        default:                       return nullptr;
    }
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
