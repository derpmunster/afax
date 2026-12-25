#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace afax
{

/** A speaker-cabinet recording (impulse response) the user loaded from a file.

    The path is saved with the session. The file is read and its convolution fully prepared
    on the message thread, then handed to the audio thread through one atomic pointer; the
    old one is kept until the audio thread is long done with it. Nothing is allocated until
    a file is loaded. */
class CabinetFile
{
public:
    static constexpr const char* pathProperty = "rayhaajaCabinetFile";
    static constexpr double maxSeconds = 0.5; // a cabinet rings for a few hundredths; the rest would be a room

    void prepare (const juce::dsp::ProcessSpec& specIn)
    {
        spec = specIn;
        prepared = true;
        rebuild();
    }

    /** Frees the convolution. The recording itself (a few kB) stays, for the next prepare. */
    void release()
    {
        prepared = false;
        active.store (nullptr);
        current.reset();
        retired.clear();
    }

    void reset()
    {
        if (auto* conv = active.load (std::memory_order_acquire))
            conv->reset();
    }

    /** Audio thread. False when no file is loaded, and then nothing was changed. */
    bool process (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        auto* conv = active.load (std::memory_order_acquire);
        if (conv == nullptr || n == 0)
            return false;
        juce::dsp::AudioBlock<float> audio (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        conv->process (juce::dsp::ProcessContextReplacing<float> (audio));
        return true;
    }

    /** Message thread, regularly: follows the path in the session. */
    void tick (juce::AudioProcessorValueTreeState& state)
    {
        stateRef = &state;
        const auto wanted = state.state.getProperty (pathProperty).toString();
        if (wanted != path)
            read (wanted);
        if (! retired.empty() && ++ticksSinceRetired > 60)
            retired.clear();
    }

    void load (const juce::File& file)
    {
        if (stateRef != nullptr)
            stateRef->state.setProperty (pathProperty, file.getFullPathName(), nullptr);
        read (file.getFullPathName());
    }
    void clear()
    {
        if (stateRef != nullptr)
            stateRef->state.setProperty (pathProperty, juce::String(), nullptr);
        read ({});
    }

    bool isLoaded() const noexcept { return active.load() != nullptr; }
    bool hasPath() const { return path.isNotEmpty(); }
    /** The file's name, what went wrong, or empty. */
    juce::String getStatus() const { return status; }

private:
    void read (const juce::String& newPath)
    {
        path = newPath;
        recording.setSize (0, 0);
        status = {};
        if (path.isNotEmpty())
            status = juce::File::isAbsolutePath (path) ? decode (juce::File (path)) : "File not found: " + path;
        rebuild();
    }

    juce::String decode (const juce::File& file)
    {
        const auto name = file.getFileName();
        if (! file.existsAsFile())
            return "File not found: " + name;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
            return "Can't read " + name;
        const auto length = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * maxSeconds));
        if (length < 16)
            return name + " is empty";
        juce::AudioBuffer<float> audio ((int) std::min (2u, reader->numChannels), length);
        reader->read (&audio, 0, length, 0, true, true);
        if (reader->lengthInSamples > length) // a long file ends with a short fade, not a click
            audio.applyGainRamp (length - length / 10, length / 10, 1.0f, 0.0f);

        const float level = averageLevel (audio, reader->sampleRate);
        if (level < 1.0e-6f)
            return name + " is silent";
        audio.applyGain (1.0f / level);
        recordingRate = reader->sampleRate;
        recording = std::move (audio);
        return name;
    }

    /** Average gain of the recording between 80 Hz and 6 kHz, every octave counting the same,
        so that any file plays about as loud as the built-in cabinets. */
    static float averageLevel (const juce::AudioBuffer<float>& audio, double rate)
    {
        constexpr int points = 48;
        double sum = 0.0;
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            for (int k = 0; k < points; ++k)
            {
                const double w = juce::MathConstants<double>::twoPi * 80.0 * std::pow (75.0, k / (points - 1.0)) / rate;
                const std::complex<double> turn (std::cos (w), -std::sin (w));
                std::complex<double> at (1.0, 0.0), total;
                for (int i = 0; i < audio.getNumSamples(); ++i, at *= turn)
                    total += (double) audio.getSample (ch, i) * at;
                sum += std::norm (total);
            }
        return (float) std::sqrt (sum / (points * audio.getNumChannels()));
    }

    void rebuild()
    {
        std::unique_ptr<juce::dsp::Convolution> next;
        if (prepared && recording.getNumSamples() > 0)
        {
            next = std::make_unique<juce::dsp::Convolution> (queue->get());
            auto copy = recording;
            next->loadImpulseResponse (std::move (copy), recordingRate,
                                       recording.getNumChannels() > 1 ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no,
                                       juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
            next->prepare (spec); // finishes the load here, so the first block already has it
        }
        active.store (next.get(), std::memory_order_release);
        if (current != nullptr)
        {
            retired.push_back (std::move (current));
            ticksSinceRetired = 0;
        }
        current = std::move (next);
    }

    /** One background thread for every ÄfÄX in the project, started with the first file. */
    struct LazyQueue
    {
        juce::dsp::ConvolutionMessageQueue& get()
        {
            const juce::ScopedLock sl (lock);
            if (queue == nullptr)
                queue = std::make_unique<juce::dsp::ConvolutionMessageQueue> (256);
            return *queue;
        }
        juce::CriticalSection lock;
        std::unique_ptr<juce::dsp::ConvolutionMessageQueue> queue;
    };
    juce::SharedResourcePointer<LazyQueue> queue;

    juce::AudioProcessorValueTreeState* stateRef = nullptr;
    juce::dsp::ProcessSpec spec {};
    bool prepared = false;
    juce::String path, status;
    juce::AudioBuffer<float> recording;
    double recordingRate = 48000.0;
    std::unique_ptr<juce::dsp::Convolution> current;
    std::vector<std::unique_ptr<juce::dsp::Convolution>> retired;
    std::atomic<juce::dsp::Convolution*> active { nullptr };
    int ticksSinceRetired = 0;
};

} // namespace afax
