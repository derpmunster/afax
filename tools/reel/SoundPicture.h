#pragma once

#include "ReelAudio.h"
#include "effects/MaisteriAnalysis.h"
#include "ui/Type.h"
#include <juce_graphics/juce_graphics.h>

namespace afax::reel
{

/** A mix's balance from low to high at every moment of a scene, on Maisteri's own yardstick: how far each
    third of an octave lies from the middle of where finished songs lie. A third is taken together with its
    two neighbours, so one long note of the bass doesn't count as boom. The source counts as a whole, and
    what the effect does to it right now is added, so the balance moves with the controls, not with the tune. */
class Balance
{
public:
    static constexpr int bands = 25, firstBand = 2; // 50 Hz .. 12.7 kHz
    using Offsets = std::array<float, (size_t) bands>; // in dB, 0 = the middle of the range

    /** `on`: for every video frame, whether the effect is heard. */
    Balance (const Stereo& before, const Stereo& after, const std::vector<char>& on)
    {
        Bands source {}, was {}, is {};
        std::vector<Bands> gains;
        Spectrum b (13), a (13);
        const float follow = 1.0f - std::exp (-1.0f / (0.35f * (float) fps));
        for (int f = 0, since = 0; f < before.size() / frameSamples; ++f, ++since)
        {
            if (f > 0 && on[(size_t) f] != on[(size_t) f - 1])
                since = 0;
            // Off and on show at once, as soon as the window holds nothing of the time before. A turning control shows calmly.
            const float pace = since < 5 ? 1.0f : std::max (follow, 1.0f / (float) (since - 3));
            const int centre = f * frameSamples - 2048; // looking back only: it moves when the ear hears it
            b.read (before, centre);
            a.read (after, centre);
            Bands gain {};
            for (int k = 0; k < all; ++k)
            {
                const auto i = (size_t) k;
                const float hz = TonalBalance::bandFrequency (k), low = hz * 0.8909f, high = std::min (hz * 1.1225f, 23000.0f);
                const float now = b.between (low, high) * (high - low);
                source[i] += now;
                was[i] += pace * (now - was[i]);
                is[i] += pace * (a.between (low, high) * (high - low) - is[i]);
                gain[i] = is[i] / std::max (1.0e-12f, was[i]);
            }
            gains.push_back (gain);
        }
        dry = offsets (source);
        for (auto& g : gains)
        {
            for (size_t i = 0; i < g.size(); ++i)
                g[i] *= source[i];
            moments.push_back (offsets (g));
        }
    }

    const Offsets& source() const { return dry; }
    const Offsets& at (int frame) const { return moments[(size_t) juce::jlimit (0, (int) moments.size() - 1, frame)]; }

    /** How far a band may lie from the middle and still sound like a finished song. */
    static float room (int band) { return target().second[(size_t) (band + firstBand)]; }

    static int fitting (const Offsets& o)
    {
        int n = 0;
        for (int k = 0; k < bands; ++k)
            n += std::abs (o[(size_t) k]) <= room (k) ? 1 : 0;
        return n;
    }

private:
    static constexpr int all = TonalBalance::numBands;
    using Bands = std::array<float, (size_t) all>;

    static const std::pair<Bands, Bands>& target()
    {
        static const auto pop = [] { std::pair<Bands, Bands> t; maisteri::genreTarget (0, t.first, t.second); return t; }();
        return pop;
    }

    static Offsets offsets (const Bands& power)
    {
        Bands together {}, db {};
        for (int k = 0; k < all; ++k)
            for (int j = std::max (0, k - 1); j <= std::min (all - 1, k + 1); ++j)
                together[(size_t) k] += power[(size_t) j];
        maisteri::BandAnalyser::toRelativeDb (together, db);
        Offsets o {};
        for (int k = 0; k < bands; ++k)
            o[(size_t) k] = db[(size_t) (k + firstBand)] - target().first[(size_t) (k + firstBand)];
        return o;
    }

    Offsets dry {};
    std::vector<Offsets> moments;
};

/** A picture of a scene's own sound, before and after the effect in one. It is worked out from
    the recorded samples once, and uncovered as the scene plays: what has been heard shows the
    result, what is still to come shows the untouched source. */
class SoundPicture
{
public:
    enum class Kind
    {
        waveform, // level over time
        spectrum, // every pitch over time
        stereo,   // where the sound sits between left and right, over time
        melody,   // the note that is sung over time, on the lines of the key
        change,   // what the effect adds and takes away at every pitch, right now
        balance   // the mix from low to high against where finished songs lie, right now
    };

    struct Colours
    {
        juce::Colour ground, before, after, accent;
        juce::Colour pale() const { return ground.interpolatedWith (before, 0.62f); }
    };

    /** `on`: for every video frame, whether the effect is heard. */
    SoundPicture (Kind k, const Stereo& before, const Stereo& after, const std::vector<char>& on, int w, int h, const Colours& c, float rangeDb = 12.0f)
        : kind (k), colours (c), width (w), height (h), samples (before.size()), range (rangeDb)
    {
        if (kind == Kind::change)
        {
            measureChange (before, after);
            return;
        }
        if (kind == Kind::balance)
        {
            mix = std::make_unique<Balance> (before, after, on);
            return;
        }
        still = juce::Image (juce::Image::RGB, width, height, true);
        played = juce::Image (juce::Image::RGB, width, height, true);
        std::vector<char> onAt ((size_t) width);
        for (int x = 0; x < width; ++x)
            onAt[(size_t) x] = on[(size_t) juce::jlimit (0, (int) on.size() - 1, sampleAt (x + 0.5f) / frameSamples)];
        if (kind == Kind::waveform)      paintWaveform (before, after, onAt);
        else if (kind == Kind::spectrum) paintSpectrum (before, after, onAt);
        else if (kind == Kind::stereo)   paintStereo (before, after, onAt);
        else                             paintMelody (before, after, onAt);
    }

    /** The note that sounds at a moment, in MIDI notes; less than 0 if there is none. One voice only. */
    static float noteAt (const Stereo& s, int at)
    {
        constexpr int every = 4, window = 480, shortest = 12, longest = 150; // at 12 kHz: 80 to 1000 Hz
        std::array<float, window + longest + 2> x {};
        const int first = at - every * (window + longest) / 2;
        if (first < 0 || first + every * (int) x.size() >= s.size())
            return -1.0f;
        for (size_t i = 0; i < x.size(); ++i)
            for (int k = 0; k < every; ++k)
                x[i] += 0.125f * (s.l[(size_t) (first + every * (int) i + k)] + s.r[(size_t) (first + every * (int) i + k)]);
        std::array<float, longest + 2> match {};
        float best = 0.0f;
        for (int shift = shortest - 1; shift <= longest + 1; ++shift)
        {
            float a = 0.0f, b = 0.0f, both = 0.0f;
            for (int i = 0; i < window; ++i)
            {
                const float p = x[(size_t) i], q = x[(size_t) (i + shift)];
                a += p * p;
                b += q * q;
                both += p * q;
            }
            if (a < 1.0e-5f * window) // silence: 50 dB down
                return -1.0f;
            match[(size_t) shift] = both / std::sqrt (a * b + 1.0e-12f);
            if (shift >= shortest && shift <= longest)
                best = std::max (best, match[(size_t) shift]);
        }
        if (best < 0.85f)
            return -1.0f;
        for (int shift = shortest; shift <= longest; ++shift) // the first peak that is nearly the best: not an octave below
        {
            const float l = match[(size_t) shift - 1], m = match[(size_t) shift], r = match[(size_t) shift + 1];
            if (m >= 0.95f * best && m >= l && m >= r)
            {
                const float peak = (float) shift + 0.5f * (l - r) / std::min (-1.0e-6f, l - 2.0f * m + r);
                return 69.0f + 12.0f * std::log2 ((float) sampleRateOf12k / peak / 440.0f);
            }
        }
        return -1.0f;
    }

    Kind getKind() const { return kind; }

    /** A line over the waveform, such as a limiter's ceiling (linear level). */
    void setCeiling (float level) { ceiling = level; }

    void draw (juce::Graphics& g, int x, int y, int sample) const
    {
        if (kind == Kind::change)
        {
            drawChange (g, juce::Rectangle<int> (x, y, width, height).toFloat(), juce::jlimit (0, numFrames() - 1, sample / frameSamples));
            return;
        }
        if (kind == Kind::balance)
        {
            drawBalance (g, juce::Rectangle<int> (x, y, width, height).toFloat(), mix->at (sample / frameSamples));
            return;
        }
        const int at = juce::jlimit (0, width, (int) ((juce::int64) sample * width / juce::jmax (1, samples)));
        g.drawImage (played, x, y, at, height, 0, 0, at, height);
        g.drawImage (still, x + at, y, width - at, height, at, 0, width - at, height);
        if (kind == Kind::waveform && ceiling > 0.0f)
        {
            g.setColour (colours.accent);
            for (float side : { -1.0f, 1.0f })
                g.fillRect ((float) x, (float) y + (float) height * 0.5f + side * ceiling * waveScale - 1.0f, (float) width, 2.0f);
        }
        g.setColour (colours.after);
        g.fillRect (x + at - 1, y - 6, 3, height + 12);
    }

    static constexpr float sampleRateOf12k = 12000.0f;
    static constexpr float lowest = 45.0f, highest = 16000.0f;

private:
    int sampleAt (float x) const { return (int) ((double) x * samples / width); }

    static juce::Colour blend (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }

    //==============================================================================
    void paintWaveform (const Stereo& before, const Stereo& after, const std::vector<char>& on)
    {
        std::vector<float> b ((size_t) width), a ((size_t) width);
        float top = 1.0e-4f;
        for (int x = 0; x < width; ++x)
        {
            for (int i = sampleAt ((float) x); i < sampleAt ((float) x + 1.0f); ++i)
            {
                b[(size_t) x] = std::max ({ b[(size_t) x], std::abs (before.l[(size_t) i]), std::abs (before.r[(size_t) i]) });
                a[(size_t) x] = std::max ({ a[(size_t) x], std::abs (after.l[(size_t) i]), std::abs (after.r[(size_t) i]) });
            }
            top = std::max ({ top, a[(size_t) x], b[(size_t) x] });
        }
        waveScale = (float) height * 0.5f * 0.96f / top;
        juce::Graphics gs (still), gp (played);
        gs.fillAll (colours.ground);
        gp.fillAll (colours.ground);
        const float middle = (float) height * 0.5f;
        auto line = [middle] (juce::Graphics& g, int x, float level) { g.fillRect ((float) x, middle - level, 1.0f, std::max (1.0f, 2.0f * level)); };
        for (int x = 0; x < width; ++x)
        {
            const float lb = b[(size_t) x] * waveScale, la = a[(size_t) x] * waveScale;
            gs.setColour (blend (colours.ground, colours.before, 0.6f));
            line (gs, x, lb);
            if (! on[(size_t) x])
            {
                gp.setColour (colours.before);
                line (gp, x, lb);
                continue;
            }
            if (lb > la) // taken away: the source shows behind the result
            {
                gp.setColour (blend (colours.ground, colours.accent, 0.75f));
                line (gp, x, lb);
            }
            gp.setColour (colours.after);
            line (gp, x, la);
        }
    }

    //==============================================================================
    struct Map // level in dB for every pixel
    {
        int w, h;
        std::vector<float> db;
        Map (int width, int height) : w (width), h (height), db ((size_t) (width * height), -200.0f) {}
        float& at (int x, int y) { return db[(size_t) (y * w + x)]; }
        float at (int x, int y) const { return db[(size_t) (y * w + x)]; }
        float loud (float share) const // the level that only `share` of the pixels exceed
        {
            auto copy = db;
            const auto nth = copy.begin() + (std::ptrdiff_t) ((1.0f - share) * (float) (copy.size() - 1));
            std::nth_element (copy.begin(), nth, copy.end());
            return *nth;
        }
    };

    void paintMaps (const Map& before, const Map& after, const std::vector<char>& on, float rangeOfMap, bool showTaken)
    {
        const float top = std::max (before.loud (0.004f), after.loud (0.004f));
        auto shade = [&] (float db) { return std::pow (juce::jlimit (0.0f, 1.0f, (db - top + rangeOfMap) / rangeOfMap), 1.25f); };
        const juce::Image::BitmapData s (still, juce::Image::BitmapData::writeOnly), p (played, juce::Image::BitmapData::writeOnly);
        const auto faint = colours.pale();
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                const float b = shade (before.at (x, y)), a = shade (after.at (x, y));
                s.setPixelColour (x, y, blend (colours.ground, faint, b));
                if (! on[(size_t) x])
                {
                    p.setPixelColour (x, y, blend (colours.ground, colours.before, b));
                    continue;
                }
                auto c = blend (colours.ground, colours.after, a);
                if (showTaken)
                    c = blend (c, colours.accent, juce::jlimit (0.0f, 1.0f, (before.at (x, y) - after.at (x, y) - 5.0f) / 9.0f) * std::min (1.0f, b * 1.3f) * 0.9f);
                p.setPixelColour (x, y, c);
            }
    }

    void paintSpectrum (const Stereo& before, const Stereo& after, const std::vector<char>& on)
    {
        Map maps[2] { Map (width, height), Map (width, height) };
        const float step = std::pow (lowest / highest, 1.0f / (float) height);
        for (int which = 0; which < 2; ++which)
        {
            Spectrum fine (13), quick (11); // long looks for the lows, short ones for the highs
            for (int x = 0; x < width; ++x)
            {
                const auto& s = which == 0 ? before : after;
                fine.read (s, sampleAt ((float) x + 0.5f));
                quick.read (s, sampleAt ((float) x + 0.5f));
                float f = highest;
                for (int y = 0; y < height; ++y, f *= step)
                {
                    const float low = f * step, share = juce::jlimit (0.0f, 1.0f, std::log2 (f / 350.0f)); // 350 .. 700 Hz: from one to the other
                    const float power = share * quick.between (low, f) * 16.0f + (1.0f - share) * fine.between (low, f);
                    maps[which].at (x, y) = 10.0f * std::log10 (power * f / 1000.0f + 1.0e-12f); // tilted by 3 dB per octave, as ears hear music
                }
            }
        }
        paintMaps (maps[0], maps[1], on, 46.0f, true);
    }

    void paintStereo (const Stereo& before, const Stereo& after, const std::vector<char>& on)
    {
        Map maps[2] { Map (width, height), Map (width, height) };
        for (int which = 0; which < 2; ++which)
        {
            Spectrum spectrum (12);
            std::vector<float> row ((size_t) height);
            for (int x = 0; x < width; ++x)
            {
                spectrum.read (which == 0 ? before : after, sampleAt ((float) x + 0.5f));
                std::fill (row.begin(), row.end(), 0.0f);
                for (int k = 1; k < spectrum.bins(); ++k)
                {
                    const float f = spectrum.frequency (k);
                    if (f < 120.0f || f > 14000.0f)
                        continue;
                    const float l = std::sqrt (spectrum.left (k)), r = std::sqrt (spectrum.right (k));
                    const float place = std::atan2 (r, l) / juce::MathConstants<float>::halfPi; // 0 = left, 1 = right
                    row[(size_t) juce::jlimit (0, height - 1, (int) (place * (float) height))] += (l * l + r * r) * f / 1000.0f;
                }
                for (int y = 0; y < height; ++y)
                {
                    float sum = 0.0f;
                    for (int d = -3; d <= 3; ++d)
                        if (y + d >= 0 && y + d < height)
                            sum += row[(size_t) (y + d)] * (float) (4 - std::abs (d)) / 16.0f;
                    maps[which].at (x, y) = 10.0f * std::log10 (sum + 1.0e-12f);
                }
            }
        }
        paintMaps (maps[0], maps[1], on, 34.0f, false);
    }

    //==============================================================================
    void paintMelody (const Stereo& before, const Stereo& after, const std::vector<char>& on)
    {
        std::vector<float> notes[2];
        float low = 200.0f, high = 0.0f;
        for (int which = 0; which < 2; ++which)
        {
            for (int x = 0; x < width; ++x)
                notes[which].push_back (noteAt (which == 0 ? before : after, sampleAt ((float) x + 0.5f)));
            for (int x = 1; x + 1 < width; ++x) // a single stray one is not a note
                if (const float n = notes[which][(size_t) x]; n > 0.0f && std::abs (n - notes[which][(size_t) x - 1]) < 1.0f && std::abs (n - notes[which][(size_t) x + 1]) < 1.0f)
                {
                    low = std::min (low, n);
                    high = std::max (high, n);
                }
        }
        low = std::floor (low) - 1.0f;
        high = std::ceil (high) + 1.0f;
        const float step = (float) height / (high - low);
        juce::Graphics gs (still), gp (played);
        for (auto* g : { &gs, &gp })
        {
            g->fillAll (colours.ground);
            g->setColour (blend (colours.ground, colours.before, 0.22f));
            for (float n = low + 1.0f; n < high; n += 1.0f)
                g->fillRect (0.0f, (high - n) * step - 0.5f, (float) width, 1.0f);
        }
        const auto line = [&] (juce::Graphics& g, const std::vector<float>& of, juce::Colour c, float thick, bool onlyOn)
        {
            g.setColour (c);
            for (int x = 1; x < width; ++x)
                if (const float a = of[(size_t) x - 1], b = of[(size_t) x]; a > 0.0f && b > 0.0f && std::abs (a - b) < 7.0f && (! onlyOn || on[(size_t) x]))
                    g.drawLine ((float) x - 1.0f, (high - a) * step, (float) x, (high - b) * step, thick);
        };
        line (gs, notes[0], blend (colours.ground, colours.before, 0.6f), 3.0f, false);
        line (gp, notes[0], blend (colours.ground, colours.before, 0.8f), 3.0f, false);
        line (gp, notes[1], colours.after, 5.0f, true);
    }

    //==============================================================================
    static constexpr int perOctave = 6;
    static constexpr float firstBand = 40.0f;
    static constexpr int numBands = 53; // 40 Hz .. 16 kHz
    static float bandCentre (int b) { return firstBand * std::pow (2.0f, (float) b / (float) perOctave); }
    int numFrames() const { return (int) (changeDb.size() / (size_t) numBands); }

    void measureChange (const Stereo& before, const Stereo& after)
    {
        Spectrum b (13), a (13);
        std::vector<float> powerB ((size_t) numBands), powerA ((size_t) numBands);
        const int frames = samples / frameSamples;
        const float follow = 1.0f - std::exp (-1.0f / (0.22f * (float) fps));
        for (int f = 0; f < frames; ++f)
        {
            // Looking back only, so that a bar moves when the ear hears it, not before.
            const int centre = f * frameSamples - 2048;
            b.read (before, centre);
            a.read (after, centre);
            float loudest = 1.0e-9f;
            for (int k = 0; k < numBands; ++k)
            {
                const float low = bandCentre (k) * 0.944f, high = bandCentre (k) * 1.0595f;
                const float now = f == 0 ? 1.0f : follow;
                powerB[(size_t) k] += now * (b.between (low, high) - powerB[(size_t) k]);
                powerA[(size_t) k] += now * (a.between (low, high) - powerA[(size_t) k]);
                loudest = std::max (loudest, powerB[(size_t) k] * bandCentre (k));
            }
            for (int k = 0; k < numBands; ++k)
            {
                const float floor = loudest * 3.0e-6f / bandCentre (k); // where there is nothing, nothing changes
                changeDb.push_back (10.0f * std::log10 ((powerA[(size_t) k] + floor) / (powerB[(size_t) k] + floor)));
            }
        }
    }

    /** The ground, the lines and the names of a picture from low to high; returns where its curve goes. */
    juce::Rectangle<float> drawScale (juce::Graphics& g, juce::Rectangle<float> area, float low, float octaves) const
    {
        g.setColour (colours.ground);
        g.fillRect (area);
        const auto plot = area.withTrimmedLeft (84.0f).withTrimmedBottom (26.0f).withTrimmedTop (6.0f);
        const float middle = plot.getCentreY(), half = plot.getHeight() * 0.5f;
        g.setFont (type::regular (20.0f));
        g.setColour (blend (colours.ground, colours.before, 0.55f));
        for (float db : { -range, -range * 0.5f, range * 0.5f, range })
            g.fillRect (plot.getX(), middle - db / range * half - 0.5f, plot.getWidth(), 1.0f);
        g.setColour (colours.before);
        for (float db : { -range, 0.0f, range })
            g.drawText ((db > 0.0f ? "+" : "") + juce::String (juce::roundToInt (db)) + " dB", juce::Rectangle<float> (area.getX() + 10.0f, middle - db / range * half - 13.0f, 66.0f, 26.0f)
                            .constrainedWithin (area), juce::Justification::centredRight);
        for (auto [hz, name] : { std::pair { 50.0f, "50 Hz" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" }, { 1000.0f, "1 kHz" }, { 2000.0f, "2" }, { 5000.0f, "5" }, { 10000.0f, "10" } })
            g.drawText (name, juce::Rectangle<float> (120.0f, 24.0f).withCentre ({ plot.getX() + plot.getWidth() * std::log2 (hz / low) / octaves, area.getBottom() - 13.0f }), juce::Justification::centred);
        return plot;
    }

    void drawChange (juce::Graphics& g, juce::Rectangle<float> area, int frame) const
    {
        const auto bars = drawScale (g, area, bandCentre (0) / std::pow (2.0f, 0.5f / (float) perOctave), (float) numBands / (float) perOctave);
        const float middle = bars.getCentreY(), half = bars.getHeight() * 0.5f, step = bars.getWidth() / (float) numBands;
        for (int k = 0; k < numBands; ++k)
        {
            const float db = juce::jlimit (-range, range, changeDb[(size_t) (frame * numBands + k)]), length = db / range * half;
            g.setColour (db > 0.0f ? colours.after : colours.accent);
            const float x = bars.getX() + step * (float) k + 2.0f;
            g.fillRect (juce::Rectangle<float> (x, std::min (middle, middle - length), step - 4.0f, std::abs (length)));
        }
        g.setColour (colours.after);
        g.fillRect (bars.getX(), middle - 1.0f, bars.getWidth(), 2.0f);
    }

    //==============================================================================
    void drawBalance (juce::Graphics& g, juce::Rectangle<float> area, const Balance::Offsets& now) const
    {
        constexpr int last = Balance::bands - 1;
        const auto plot = drawScale (g, area, TonalBalance::bandFrequency (Balance::firstBand) * std::pow (2.0f, -1.0f / 6.0f), (float) Balance::bands / 3.0f);
        const float middle = plot.getCentreY(), half = plot.getHeight() * 0.5f;
        auto place = [&] (float band, float db) { return juce::Point<float> (plot.getX() + plot.getWidth() * (band + 0.5f) / (float) Balance::bands, middle - juce::jlimit (-1.0f, 1.0f, db / range) * half); };
        juce::Path curve, beyond, room;
        room.startNewSubPath (place (0.0f, Balance::room (0)));
        for (int k = 1; k <= last; ++k)
            room.lineTo (place ((float) k, Balance::room (k)));
        for (int k = last; k >= 0; --k)
            room.lineTo (place ((float) k, -Balance::room (k)));
        room.closeSubPath();
        auto level = [&now] (float at) // a smooth line through the bands (Catmull-Rom)
        {
            const int k = std::min (last - 1, (int) at);
            auto db = [&now] (int band) { return now[(size_t) juce::jlimit (0, last, band)]; };
            const float t = at - (float) k, p0 = db (k - 1), p1 = db (k), p2 = db (k + 1), p3 = db (k + 2);
            return p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + t * (3.0f * (p1 - p2) + p3 - p0)));
        };
        curve.startNewSubPath (place (0.0f, now[0]));
        for (int i = 1; i <= last * 12; ++i)
            curve.lineTo (place ((float) i / 12.0f, level ((float) i / 12.0f)));
        beyond = curve;
        beyond.lineTo (place ((float) last, 0.0f));
        beyond.lineTo (place (0.0f, 0.0f));
        beyond.closeSubPath();
        g.setColour (colours.accent);
        g.fillPath (beyond);
        g.setColour (colours.pale());
        g.fillPath (room); // over the red, which so shows only what sticks out
        g.setColour (colours.after);
        g.strokePath (curve, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    Kind kind;
    Colours colours;
    int width, height, samples;
    float range, waveScale = 1.0f, ceiling = 0.0f;
    juce::Image still, played;
    std::vector<float> changeDb;
    std::unique_ptr<Balance> mix;
};

} // namespace afax::reel
