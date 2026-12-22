#pragma once

#include "dsp/MasterMeter.h"

namespace afax
{

/** What Maisteri and Kuri-Kalle share: loudness targets, the figures of the finished sound, and what
    streaming services will do with it. */
class MasterMetered
{
public:
    virtual ~MasterMetered() = default;

    struct TargetInfo
    {
        const char* name;
        float lufs;        // integrated loudness to aim for (0 = no target)
        float maxTruePeak; // recommended ceiling in dBTP
        const char* playback; // who normalises playback to this level ("" = nobody)
    };
    /** The choices of both effects' Target. Items are only ever appended. */
    static const std::vector<TargetInfo>& targets()
    {
        static const std::vector<TargetInfo> t {
            { "Off", 0.0f, -1.0f, "" },
            { "Streaming -14", -14.0f, -1.0f, "Spotify" },
            { "Apple Music -16", -16.0f, -1.0f, "Apple Music" },
            { "Podcast -16", -16.0f, -1.0f, "Podcast apps" },
            { "CD -9", -9.0f, -0.3f, "" },
            { "Club -8", -8.0f, -0.3f, "" },
            { "YouTube -14", -14.0f, -1.0f, "YouTube" },
            { "Amazon Music -14", -14.0f, -2.0f, "Amazon Music" },
            { "Deezer -15", -15.0f, -1.0f, "Deezer" },
            { "Broadcast EBU R128 -23", -23.0f, -1.0f, "" },
            { "Broadcast ATSC A/85 -24", -24.0f, -2.0f, "" },
        };
        return t;
    }
    static const TargetInfo& targetInfo (int index)
    {
        return targets()[(size_t) juce::jlimit (0, (int) targets().size() - 1, index)];
    }
    static const juce::StringArray& targetNames()
    {
        static const juce::StringArray t = []
        {
            juce::StringArray names;
            for (const auto& x : targets())
                names.add (x.name);
            return names;
        }();
        return t;
    }
    static float targetLufs (int index) { return targetInfo (index).lufs; }

    dsp::MasterMeter::Figures getMeters() const { return meter.get(); }
    void requestMeterReset() { meter.restart(); }

    /** "Spotify will turn this down 3.2 dB", or empty when there is nothing to say. */
    juce::String playbackNote() const
    {
        const float lufs = meter.get().integrated;
        if (lufs < -60.0f)
            return {};
        const auto& t = targetInfo (getTarget());
        if (t.lufs < -20.0f) // broadcast: say how far from the spec we are
        {
            const float diff = lufs - t.lufs;
            return juce::String (std::abs (diff), 1) + " LU " + (diff >= 0 ? "above " : "below ") + t.name;
        }
        const auto& ref = juce::String (t.playback).isEmpty() ? targetInfo (1) : t;
        const float down = lufs - ref.lufs;
        if (down > 0.2f)
            return juce::String (ref.playback) + " will turn this down " + juce::String (down, 1) + " dB";
        if (down < -0.2f)
            return juce::String (ref.playback) + " plays this " + juce::String (-down, 1) + " dB quieter than " + juce::String (ref.lufs, 0) + " LUFS";
        return juce::String (ref.playback) + " plays this as it is";
    }

    /** Plain-words warning when a loud master's peaks will distort on lossy codecs. */
    juce::String codecWarning() const
    {
        const auto m = meter.get();
        const auto& t = targetInfo (getTarget());
        constexpr float close = 0.05f; // what the figures round away
        if (m.integrated > -11.0f && m.truePeak > -1.0f + close && juce::String (t.playback).isNotEmpty())
            return "Peaks over -1 dBTP can distort when streamed. Set Ceiling to -1 dB.";
        if (m.truePeak > t.maxTruePeak + close && m.integrated > -60.0f)
            return "Peaks reach " + juce::String (m.truePeak, 1) + " dBTP; " + juce::String (t.name) + " asks for " + juce::String (t.maxTruePeak, 1) + " or lower.";
        return {};
    }

protected:
    /** The chosen item of targets(). */
    virtual int getTarget() const = 0;

    dsp::MasterMeter meter;
};

} // namespace afax
