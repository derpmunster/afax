#include "Fft.h"
#include <map>
#include <numbers>
#include <utility>

namespace tkt::measure {

std::size_t nextPowerOfTwo (std::size_t n) noexcept
{
    std::size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

void fft (std::vector<std::complex<double>>& x, bool inverse)
{
    const auto n = x.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        auto bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[i], x[j]);
    }

    static thread_local std::map<std::size_t, std::vector<std::complex<double>>> known; // the same few lengths come again and again
    auto& turn = known[n];
    if (turn.empty())
        for (std::size_t i = 0; i < n / 2; ++i)
            turn.push_back (std::polar (1.0, -2.0 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n)));
    const double sign = inverse ? -1.0 : 1.0;

    for (std::size_t len = 2; len <= n; len <<= 1)
        for (std::size_t start = 0; start < n; start += len)
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const auto t0 = turn[k * (n / len)];
                const std::complex<double> w (t0.real(), sign * t0.imag());
                const auto a = x[start + k], b = x[start + k + len / 2];
                const std::complex<double> t (b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real());
                x[start + k] = a + t;
                x[start + k + len / 2] = a - t;
            }
}

} // namespace tkt::measure
