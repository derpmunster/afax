// How often each note of a key is played is counted in Albrecht and Shanahan's table, taken from ÄfÄX's src/dsp/KeyFinder.h.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace poljin::pitch {

/** Which notes belong to the song, learned from the notes that are played. A major key and its relative minor have the same
    notes, and a harmony needs no more than those, so there are only twelve answers. */
class Key
{
public:
    /** As new, but what was learned is remembered for hold(). */
    void restart() noexcept { heard_.fill (0); root_ = kFirst; }
    /** Stays with the key that was learned, the one from before the last restart() if next to nothing has been played since. */
    void hold() noexcept
    {
        if (learned_ >= 0 && all() < kEnough) root_ = learned_;
        learned_ = root_;
    }
    /** Seconds in which this note was held. */
    void hear (int midi, double seconds) noexcept
    {
        heard_[static_cast<std::size_t> (((midi % 12) + 12) % 12)] += seconds;
        if (all() > 40) for (auto& h : heard_) h *= 0.5; // what was played a while ago counts less
    }
    /** Goes to a key that fits better. */
    void decide() noexcept
    {
        const double heard = all();
        if (heard <= 0) return;
        int best = root_;
        double most = fit (root_) + 0.05 * heard;
        for (int r = 0; r < 12; ++r) if (const double f = fit (r); f > most) { most = f; best = r; }
        root_ = best;
        if (heard >= kEnough) learned_ = root_;
    }
    /** The player has said it. What was heard is forgotten, so that following starts afresh from here. */
    void set (int root) noexcept { heard_.fill (0); root_ = learned_ = root; }
    /** Of the major key, 0 to 11. */
    int root() const noexcept { return root_; }
    bool has (int midi) const noexcept { return degree (midi) >= 0; }
    /** From a played note to the one `steps` places up or down the scale, in semitones. A note outside of the key gets
        the partner of one of its neighbours, so that the harmony stays inside. */
    int interval (int midi, int steps) const noexcept
    {
        const auto from = [&] (int note)
        {
            const int d = degree (note), to = d + steps, octave = to >= 0 ? to / 7 : -((6 - to) / 7);
            return kScale[static_cast<std::size_t> (to - 7 * octave)] + 12 * octave - kScale[static_cast<std::size_t> (d)];
        };
        if (has (midi)) return from (midi);
        const double usual = steps * 12.0 / 7;
        const int a = from (midi - 1) - 1, b = from (midi + 1) + 1;
        return std::abs (a - usual) <= std::abs (b - usual) ? a : b;
    }

private:
    static constexpr int kFirst = 7;         ///< G major and E minor until something is known
    static constexpr double kEnough = 2;     ///< seconds of notes, after which a key counts as learned
    double all() const noexcept { double sum = 0; for (const double h : heard_) sum += h; return sum; }
    static constexpr std::array<int, 7> kScale { 0, 2, 4, 5, 7, 9, 11 };
    int degree (int midi) const noexcept
    {
        const int n = (((midi - root_) % 12) + 12) % 12;
        for (int d = 0; d < 7; ++d) if (kScale[static_cast<std::size_t> (d)] == n) return d;
        return -1;
    }
    double fit (int root) const noexcept
    {
        static constexpr std::array<double, 12> major { 0.238, 0.006, 0.111, 0.006, 0.137, 0.094, 0.016, 0.214, 0.009, 0.080, 0.008, 0.081 },
                                                minor { 0.220, 0.006, 0.104, 0.123, 0.019, 0.103, 0.012, 0.214, 0.062, 0.022, 0.061, 0.052 };
        double a = 0, b = 0;
        for (int n = 0; n < 12; ++n)
        {
            a += heard_[static_cast<std::size_t> ((n + root) % 12)] * std::log (major[static_cast<std::size_t> (n)] + 0.01);
            b += heard_[static_cast<std::size_t> ((n + root + 9) % 12)] * std::log (minor[static_cast<std::size_t> (n)] + 0.01);
        }
        return std::max (a, b);
    }
    std::array<double, 12> heard_ {};
    int root_ = kFirst, learned_ = -1;
};

} // namespace poljin::pitch
