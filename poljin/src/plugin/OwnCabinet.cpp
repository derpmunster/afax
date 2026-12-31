// From Takatalvi's plugins/OwnCabinet.cpp at 38f3e2b, changed for Poljin.
#include "OwnCabinet.h"
#include <cmath>
#include <utility>
#include <juce_audio_formats/juce_audio_formats.h>

namespace poljin {

static constexpr double fullScale = 8388607.0;
static constexpr std::size_t bytesPerSample = 3;

juce::String OwnCabinet::load (const juce::File& file)
{
    auto stream = file.createInputStream();
    if (stream == nullptr)
        return "The file cannot be opened.";
    return load (std::move (stream), file.getFileNameWithoutExtension());
}

juce::String OwnCabinet::load (std::unique_ptr<juce::InputStream> stream, const juce::String& name)
{
    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (stream.release(), true));
    if (reader == nullptr)
        return "This is not a WAV file.";
    if (reader->sampleRate < 8000 || reader->sampleRate > 400000 || reader->numChannels < 1 || reader->numChannels > 64)
        return "This WAV file has a strange sample rate or number of channels.";

    // A recording of a cabinet starts within the first seconds, or it is something else.
    const int channels = juce::jmin (2, static_cast<int> (reader->numChannels));
    const int length = static_cast<int> (juce::jmin (reader->lengthInSamples, static_cast<juce::int64> (10 * reader->sampleRate)));
    juce::AudioBuffer<float> audio (channels, juce::jmax (1, length));
    audio.clear();
    if (length > 0 && ! reader->read (&audio, 0, length, 0, true, channels > 1))
        return "The file ends too early.";
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < length; ++i)
            if (! std::isfinite (audio.getSample (c, i)))
                return "The file has numbers in it that are no sound.";

    const float peak = audio.getMagnitude (0, audio.getNumSamples());
    if (peak < 1.0e-6f)
        return "There is only silence in it.";

    // From just before the first sample that is louder than -60 dB of the loudest.
    int from = 0;
    while (audio.getMagnitude (from, 1) < 0.001f * peak) ++from;
    from = juce::jmax (0, from - static_cast<int> (0.00025 * reader->sampleRate));
    const int most = static_cast<int> (maxSeconds * reader->sampleRate), left = length - from, kept = juce::jmin (left, most);
    if (left > most) // no hard end
        audio.applyGainRamp (from + kept - most / 10, most / 10, 1.0f, 0.0f);

    juce::MemoryBlock bytes (static_cast<std::size_t> (kept * channels) * bytesPerSample);
    auto* to = static_cast<juce::uint8*> (bytes.getData());
    for (int i = 0; i < kept; ++i)
        for (int c = 0; c < channels; ++c, to += bytesPerSample)
            juce::ByteOrder::littleEndian24BitToChars (static_cast<int> (std::lround (static_cast<double> (audio.getSample (c, from + i) / peak) * fullScale)), to);
    {
        const std::scoped_lock l (lock_);
        audio_ = std::move (bytes);
        channels_ = channels;
        rate_ = reader->sampleRate;
        name_ = name;
        play();
    }
    sendChangeMessage();
    tellHost (processor_);
    return {};
}

void OwnCabinet::clear()
{
    {
        const std::scoped_lock l (lock_);
        if (audio_.isEmpty())
            return;
        audio_.reset();
        name_.clear();
        play();
    }
    sendChangeMessage();
    tellHost (processor_);
}

/** With the lock held. */
tkt::Impulse OwnCabinet::impulse() const
{
    tkt::Impulse i;
    i.rate = rate_;
    const auto count = audio_.getSize() / bytesPerSample / static_cast<std::size_t> (channels_);
    const auto* from = static_cast<const juce::uint8*> (audio_.getData());
    for (std::size_t k = 0; k < count; ++k)
        for (int c = 0; c < channels_; ++c, from += bytesPerSample)
            (c == 0 ? i.l : i.r).push_back (static_cast<float> (juce::ByteOrder::littleEndian24Bit (from) / fullScale));
    return i;
}
void OwnCabinet::play() { engine_.change ([this] (poljin::Engine& e) { e.setOwnCabinet (impulse()); }); }

void OwnCabinet::save (juce::ValueTree& state) const
{
    const std::scoped_lock l (lock_);
    if (audio_.isEmpty())
    {
        for (const auto* p : { "cabinet_name", "cabinet_rate", "cabinet_channels", "cabinet_audio" }) state.removeProperty (p, nullptr);
        return;
    }
    state.setProperty ("cabinet_name", name_, nullptr);
    state.setProperty ("cabinet_rate", rate_, nullptr);
    state.setProperty ("cabinet_channels", channels_, nullptr);
    state.setProperty ("cabinet_audio", juce::Base64::toBase64 (audio_.getData(), audio_.getSize()), nullptr);
}

void OwnCabinet::open (const juce::ValueTree& state)
{
    juce::MemoryOutputStream bytes;
    const int channels = state.getProperty ("cabinet_channels", 1);
    const double rate = state.getProperty ("cabinet_rate", 0.0);
    const bool good = state.hasProperty ("cabinet_audio") && juce::Base64::convertFromBase64 (bytes, state.getProperty ("cabinet_audio").toString())
                      && (channels == 1 || channels == 2) && rate >= 8000 && rate <= 400000
                      && bytes.getDataSize() <= static_cast<std::size_t> (2 * maxSeconds * rate + 2) * bytesPerSample;
    {
        const std::scoped_lock l (lock_);
        const auto next = good ? bytes.getMemoryBlock() : juce::MemoryBlock();
        const bool same = next == audio_ && (next.isEmpty() || (channels == channels_ && juce::exactlyEqual (rate, rate_)));
        name_ = good ? state.getProperty ("cabinet_name").toString() : juce::String();
        if (same)
            return;
        audio_ = next;
        channels_ = channels == 2 ? 2 : 1;
        rate_ = good ? rate : 48000;
        play();
    }
    sendChangeMessage();
}

} // namespace poljin
