#pragma once
#include <array>

/** What ngspice found, see make_reference.py. */
namespace reference {

inline constexpr std::array<double, 16> kHz { 80, 110, 150, 200, 280, 400, 560, 800, 1000, 1400, 2000, 2800, 4000, 5000, 6300, 8000 };
using Levels = std::array<double, 16>;    ///< dB, volts out for each volt in, at kHz
using Harmonics = std::array<double, 7>;  ///< volts, the note first

/** amp: 0 American Clean, 1 British Crunch, 2 British Chime, 3 British Lead, 4 Bass. Knobs in the order of AmpKnob. Behind the master volume, and at the jack. */
struct AmpResponse { int amp; std::array<double, 7> knobs; Levels grid, jack; };
struct AmpTone { int amp; std::array<double, 7> knobs; double hz, volts; Harmonics grid, jack; };

/** Drive, Tone, Tight. */
struct GreenResponse { std::array<double, 3> knobs; Levels out; };
struct GreenTone { std::array<double, 3> knobs; double hz, volts; Harmonics out; };

/** The other modes: the knobs in the order of the pedal's row, without Level, and 0 for those it doesn't have. */
struct PedalResponse { std::array<double, 4> knobs; Levels out; };
struct PedalTone { std::array<double, 4> knobs; double hz, volts; Harmonics out; };

} // namespace reference
