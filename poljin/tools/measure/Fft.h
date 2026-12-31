#pragma once
#include <complex>
#include <vector>

namespace tkt::measure {

/** In place, power-of-two length. `inverse` is not scaled. */
void fft (std::vector<std::complex<double>>& data, bool inverse = false);
std::size_t nextPowerOfTwo (std::size_t n) noexcept;

} // namespace tkt::measure
