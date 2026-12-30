#pragma once
#include "Cabinets.h"
#include <array>

namespace poljin::cab {

/** What a cabinet is, in lengths, frequencies and losses. MicCabinet.cpp turns it into sound. A new cabinet is a new
    row in CabinetData.cpp and nothing else. Metres, hertz and decibels. */

struct Bump { double hz, db, q; };
struct Spot { double x, y; };

struct Driver
{
    double resonanceHz, q;              ///< in its box, not in free air
    double coil, cone, depth;           ///< radius of the voice coil's cap, radius of the cone, how deep the cap sits
    double loosenHz;                    ///< over this the rim no longer follows the coil
    double waveSpeed;                   ///< how fast a push at the coil runs out through the paper, m/s
    std::array<Bump, 2> top;            ///< two low passes in a row: the coil's inductance and its spring to the paper
    Bump light;                         ///< where the rim lets go the coil has less to carry and moves more, and the cone is its horn
    // The paper's own resonances, drawn from `seed` between two frequencies.
    double firstHz, lastHz;
    double lossQ;                       ///< how long they ring. Soft, doped paper is lower
    double strengthDb;                  ///< against the cone that moves as one, at the hump
    double humpHz, humpOctaves;
    int seed;
    double travel;                      ///< the slow swing, in full scales of the amp, where the suspension holds back
    double hot;                         ///< the level (rms) where the warm coil has cost half of what it can
};

struct Box
{
    int speakers;                       ///< also those that `others` leaves out because they are far away
    int numOthers;
    std::array<Spot, 3> others;         ///< from the one in front of the microphone
    double open;                        ///< 0 closed, 1 no back at all
    double around;                      ///< from the back of the cone round the edge to the front
    std::array<double, 2> edges;        ///< from the cone's centre to the nearest edges of the front
    double floor;                       ///< height of that cone's centre
    std::array<Bump, 2> air;            ///< standing waves inside
};

struct CabinetModel
{
    Driver driver;
    Box box;
    double levelDb;                     ///< so that a riff is as loud through all of them
};

/** Null for the user's own, which is a recording. */
const CabinetModel* cabinetModel (CabinetKind) noexcept;

/** A microphone: how it hears by angle, and its own tone. */
struct Microphone
{
    double all, front;                  ///< all + front * cos (angle): 0 and 1 is a figure of eight
    double lowHz;                       ///< its own end in the lows, first order
    Bump presence, air;
    double topHz, topQ;
};
const std::array<Microphone, kNumMics>& microphones() noexcept;

} // namespace poljin::cab
