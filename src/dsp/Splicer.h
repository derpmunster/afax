#pragma once

#include "SoundMemory.h"

namespace afax::dsp
{

/** A head that reads a SoundMemory faster or slower than it was recorded, which is what changes the pitch.

    A head that is too fast catches up with the sound that is still coming in, and one that is too slow falls further and
    further behind. So now and then it has to jump. The first pitch shifters of the 1970s jumped wherever they
    happened to be, and every jump was a click. A few years later their successors compared the sound first and jumped
    to a place where the wave goes on in the same way. `age` goes from the one to the other: at 0 the head looks for the
    best place, even a little early if there is a good one, and fades across; at 1 it lands beside it, abruptly.

    In between two jumps this is a plain delay, so a few cents of detune come out without any wobble. */
class Splicer
{
public:
    static constexpr int step = 16;                                     // samples between two decisions
    static constexpr double nearest = SoundMemory::reach + 1;           // the head can't read any closer to the newest sample
    static constexpr float longestWindowMs = 120.0f, compareMs = 10.0f;

    struct Wish
    {
        double speed = 1.0;
        double delay = 0.0;  // samples, the middle of the stretch in which the head moves
        double window = 0.0; // samples, the length of that stretch
        float age = 0.0f;    // 0..1
        int side = 0;        // whose sound is compared: 0 left, 1 right, 2 both
        float quiet = 0.0f;  // what is below this counts as a pause
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        coarse = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        apart = std::max (1, juce::roundToInt (sampleRate / 48000.0));
        const auto most = (size_t) std::ceil (0.001 * (longestWindowMs + 2.0f * compareMs) * sampleRate) + 256;
        sound.assign (most, 0.0f);
        blurred.assign (most / (size_t) coarse + 64, 0.0f);
        piece.assign ((size_t) std::ceil (0.001 * compareMs * sampleRate) + 64, 0.0f);
    }
    void release() { sound = {}; blurred = {}; piece = {}; }

    /** Goes on from where another one is. */
    void takeOver (const Splicer& other) noexcept
    {
        behind = other.behind;
        behindOld = other.behindOld;
        speed = other.speed;
        filter = other.filter;
        fadeLeft = other.fadeLeft;
        fadeLength = other.fadeLength;
        alike = other.alike;
        started = other.started;
    }

    void reset (std::uint32_t seed) noexcept
    {
        rng.state = seed;
        started = false;
        fadeLeft = 0;
        jumps = 0;
        behind = behindOld = nearest;
        speed = 1.0;
        filter = 0;
    }

    /** Once every `step` samples, before the first of them is read. `memory.now()` is the place of the sample that comes next. */
    void plan (const SoundMemory& memory, const Wish& w, bool look) noexcept
    {
        speed = w.speed;
        filter = SoundMemory::filterFor (speed);
        const bool still = std::abs (speed - 1.0) < 1.0e-7;
        const int fade = juce::roundToInt (0.010 * sr * std::exp (-2.3 * w.age));
        const double closest = nearest + std::max (0.0, speed - 1.0) * (fade + 2 * step);
        const double wanted = std::max (w.delay, closest);
        if (! started)
        {
            started = true;
            behind = wanted;
        }
        if (fadeLeft > 0)
            return;
        if (still)
        {
            if (std::abs (behind - std::round (wanted)) > 1.0e-3)
                jump (std::round (wanted), juce::roundToInt (0.010 * sr), 0.0f);
            return;
        }

        const double low = std::max (closest, w.delay - 0.5 * w.window), high = low + w.window, middle = std::max (low, std::min (high, wanted));
        // In a pause it goes back to where it should be, so that the next hit is in time and has room on both sides.
        if (look && std::abs (behind - middle) > 0.1 * w.window && isQuiet (memory, behind, w) && isQuiet (memory, middle, w))
        {
            jump (middle, std::min (fade, juce::roundToInt (0.003 * sr)), 0.0f);
            return;
        }
        const bool faster = speed > 1.0;
        const double way = (faster ? high - behind : behind - low) / w.window; // 0 where it lands, 1 at the end
        const bool must = way >= 1.0 || way < -0.15;                           // below 0: the delay was moved
        if (! must && (way < 0.6 || ! look))
            return;
        double from = faster ? low + 0.4 * w.window : low, to = faster ? high : low + 0.6 * w.window;
        const auto best = search (memory, w, from, to, low);
        if (! must && best.likeness < 0.998f - 0.6f * juce::square ((float) ((way - 0.6) / 0.4)))
            return; // there may be a better moment
        const float worse = w.age * w.age * w.age, beside = worse * rng.next(); // a slow start: a fraction of a millisecond is already heard on a high note
        jump (juce::jlimit (low, high + 0.1 * w.window, best.behind + beside * std::min (0.006 * sr, 0.2 * w.window)), fade, best.likeness * std::max (0.0f, 1.0f - 4.0f * worse));
    }

    /** The sound `i` samples after plan(), left and right. */
    Four read (const SoundMemory& memory, std::int64_t planned, int i) const noexcept
    {
        const double moved = (double) i * (1.0 - speed), now = (double) (planned + i);
        const Four y = memory.read (now - std::max (nearest, behind + moved), filter);
        if (i >= fadeLeft)
            return y;
        const float in = 1.0f - (float) (fadeLeft - i) / (float) fadeLength, out = 1.0f - in;
        const float even = 1.0f / std::sqrt (in * in + out * out + 2.0f * alike * in * out); // different sounds lose level in a fade, the same ones don't
        return even * (in * y + out * memory.read (now - std::max (nearest, behindOld + moved), filter));
    }

    void advance (int n) noexcept
    {
        const double moved = (double) n * (1.0 - speed);
        behind += moved;
        behindOld += moved;
        fadeLeft = std::max (0, fadeLeft - n);
    }

    double getDelay() const noexcept { return behind; }
    /** For the tests. */
    int getJumps() const noexcept { return jumps; }

private:
    struct Place { double behind; float likeness; };

    void jump (double to, int length, float likeness) noexcept
    {
        behindOld = behind;
        behind = to;
        fadeLength = fadeLeft = std::max (1, length);
        alike = juce::jlimit (0.0f, 1.0f, likeness);
        ++jumps;
    }

    float at (const SoundMemory& m, int side, std::int64_t place) const noexcept { return side == 2 ? m.mono (place) : m.at (side, place); }

    /** Nothing to hear around this place, nor in the next few milliseconds as far as they are known. */
    bool isQuiet (const SoundMemory& m, double from, const Wish& w) const noexcept
    {
        const auto place = m.now() - (std::int64_t) from;
        const auto end = std::min (m.now(), place + (std::int64_t) (0.012 * sr));
        for (auto k = place - (std::int64_t) (0.002 * sr); k < end; k += apart)
            if (std::abs (at (m, w.side, k)) > w.quiet)
                return false;
        return true;
    }

    /** Where between `from` and `to` behind the newest sample the sound is most like the one that plays now. A louder or
        softer copy counts as different, so that no attack is played twice if it can be helped. */
    Place search (const SoundMemory& m, const Wish& w, double from, double to, double low) noexcept
    {
        const int length = juce::roundToInt (0.001 * compareMs * sr) / coarse * coarse;
        const int after = std::min (length / 2, std::max (0, (int) std::min (low, behind) - (int) nearest)); // how much of what comes next is known
        const auto now = m.now(), here = now - (std::int64_t) std::floor (behind);
        const double part = behind - std::floor (behind);
        const auto first = now - (std::int64_t) to; // the earliest place to land on
        const int range = std::max (coarse, (int) (to - from));

        // Roughly, at about 8 kHz.
        const int wide = length / coarse, places = range / coarse + 1, rowLength = wide + places + 16;
        jassert ((size_t) rowLength <= blurred.size() && (size_t) wide <= piece.size());
        const auto pieceFrom = here - (length - after), rowFrom = first - (length - after);
        auto blur = [&] (std::int64_t place, float* dest, int n)
        {
            for (int k = 0; k < n; ++k)
            {
                float sum = 0.0f;
                for (int j = 0; j < coarse; ++j, ++place)
                    sum += place < now ? at (m, w.side, place) : 0.0f;
                dest[k] = sum;
            }
        };
        blur (pieceFrom, piece.data(), wide);
        blur (rowFrom, blurred.data(), rowLength);
        float power = 1.0e-9f;
        for (int k = 0; k < wide; ++k)
            power += piece[(size_t) k] * piece[(size_t) k];
        int best = 0;
        float most = -10.0f;
        for (int k = 0; k < places; k += Slide::steps)
        {
            const Slide s (piece.data(), blurred.data() + k, wide);
            for (int j = 0; j < Slide::steps && k + j < places; ++j)
            {
                const float along = (float) (k + j) / (float) places, far = speed > 1.0 ? 1.0f - along : along; // a longer jump lasts longer
                const float score = 2.0f * s.cross[(size_t) j] / (power + s.own[(size_t) j]) + 0.03f * far;
                if (score > most)
                {
                    most = score;
                    best = k + j;
                }
            }
        }

        // Then exactly.
        const int around = 2 * coarse + 3, n = length / apart;
        const auto fineFrom = first + (std::int64_t) best * coarse - coarse - 1;
        for (int k = 0; k < n; ++k)
            piece[(size_t) k] = at (m, w.side, pieceFrom + (std::int64_t) k * apart);
        for (int k = 0; k < length + around + Slide::steps; ++k)
        {
            const auto place = fineFrom - (length - after) + k;
            sound[(size_t) k] = place < now ? at (m, w.side, place) : 0.0f;
        }
        power = 1.0e-9f;
        for (int k = 0; k < n; ++k)
            power += piece[(size_t) k] * piece[(size_t) k];
        most = -10.0f;
        best = 0;
        float scores[128];
        jassert (around + Slide::steps <= (int) std::size (scores));
        for (int k = 0; k < around; k += Slide::steps)
        {
            const Slide s (piece.data(), sound.data() + k, n, apart);
            for (int j = 0; j < Slide::steps; ++j)
                scores[k + j] = 2.0f * s.cross[(size_t) j] / (power + s.own[(size_t) j]);
        }
        for (int k = 0; k < around; ++k)
            if (scores[k] > most)
            {
                most = scores[k];
                best = k;
            }
        const float between = best > 0 && best < around - 1 ? peakBetween (scores[best - 1], scores[best], scores[best + 1]) : 0.0f;
        return { (double) (now - fineFrom - best) + part - between, std::max (0.0f, most) };
    }

    double sr = 48000.0;
    int coarse = 6, apart = 1;
    std::vector<float> sound, blurred, piece;
    double behind = nearest, behindOld = nearest; // samples behind the one that comes next
    double speed = 1.0;
    int filter = 0, fadeLeft = 0, fadeLength = 1, jumps = 0;
    float alike = 0.0f;
    bool started = false;
    Noise rng;
};

} // namespace afax::dsp
