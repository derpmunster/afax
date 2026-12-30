#pragma once
#include <tkt/Processor.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace poljin::drive {

/** Lets an amp rest once nothing goes in and nothing has come out for a second. All that it remembers stays as it is, so
    the first sample that is not silence finds it as if it had run all the time. By then every bias and supply voltage has
    settled: the slowest of them takes a twentieth of that. It decides sample by sample, whatever the blocks are. */
class Rest
{
public:
    void prepare (double sampleRate) noexcept { needs_ = static_cast<int> (sampleRate); wake(); knobs_.fill (-1); }
    void wake() noexcept { quiet_ = 0; }
    bool resting() const noexcept { return quiet_ >= needs_; }
    /** For a knob that may be set again and again to where it already is. */
    void turned (int index, float to) noexcept
    {
        auto& last = knobs_[static_cast<std::size_t> (index) % knobs_.size()];
        if (last != to) wake();
        last = to;
    }
    /** `amp` is called like process(), for the parts of a block where it is awake. */
    template <typename F> void operator() (float* l, float* r, int n, const tkt::Context& c, F&& amp) noexcept
    {
        int at = 0;
        while (at < n)
        {
            if (resting())
            {
                for (; at < n && silent (l[at], r[at], kIn); ++at) l[at] = r[at] = 0;
                if (at == n) return;
                wake();
            }
            const int m = std::min (n - at, needs_ - quiet_);
            int loud = -1;
            for (int i = 0; i < m; ++i) if (! silent (l[at + i], r[at + i], kIn)) loud = i;
            tkt::Context part = c;
            if (c.clean != nullptr) part.clean = c.clean + at;
            part.beat += at * c.bpm / (60 * c.sampleRate);
            amp (l + at, r + at, m, part);
            for (int i = m - 1; i > loud; --i) if (! silent (l[at + i], r[at + i], kOut)) loud = i;
            quiet_ = loud < 0 ? quiet_ + m : m - 1 - loud;
            at += m;
        }
    }

private:
    static constexpr float kIn = 1e-7f, kOut = 1e-5f;   ///< -140 dBFS goes in, -100 dBFS comes out
    static bool silent (float l, float r, float limit) noexcept { return std::abs (l) <= limit && std::abs (r) <= limit; } // not a number is not silence
    int quiet_ = 0, needs_ = 48000;
    std::array<float, 16> knobs_ {};
};

} // namespace poljin::drive
