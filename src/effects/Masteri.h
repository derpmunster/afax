#pragma once

#include "EffectBase.h"
#include "Limitteri.h"
#include "MaisteriAnalysis.h"
#include "dsp/Dynamics.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

namespace afax
{

/** Maisteri — mastering suite.

    A fixed chain, in the order most mastering engineers work:
    clean-up (DC + sub filter) -> EQ (Natural or Linear phase, per-band stereo/mid/side)
    -> dynamic EQ (2 bands) -> glue (single or 3-band) -> warmth -> imager (per-band width,
    24 dB/oct mono bass) -> loudness + maximizer (true peak) -> dither.

    Around it: loudness-matched Compare, a reference track, full loudness metering, a
    tonal-balance view against genre targets, and an Assistant that listens and proposes
    changes with plain-words reasons (it never applies them by itself). */
class Masteri final : public EffectBase
{
public:
    Masteri() : EffectBase (EffectId::masteri) {}
    ~Masteri() override { stopLoader(); }

    // Parameter indices: the first 13 are from v0.1 and never move; the rest are appended.
    enum P { loudness, intensity, tone, glue, width, target, assistant,
             bass, air, warmth, monoBass, ceiling, releaseMs,
             compare, genre, reference, subFilter, eqMode,
             b1freq, b1gain, b1q, b1ms, b2freq, b2gain, b2q, b2ms,
             b3freq, b3gain, b3q, b3ms, b4freq, b4gain, b4q, b4ms,
             d1on, d1freq, d1thresh, d1range, d2on, d2freq, d2thresh, d2range, dListen,
             glueRatio, glueAttack, glueRelease, glueAuto, glueHp, glueMix, glueMulti, xLow, xHigh,
             warmBand, quality, widthLow, widthMid, widthHigh, limStyle, lookahead, dither, ditherShape,
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        // v0.1 parameters (IDs, ranges and defaults frozen).
        setGroup ("Main");
        addFloat (g, "loudness", "Loudness", 0.0f, 24.0f, 3.0f, Unit::dB, true);
        addFloat (g, "intensity", "Intensity", 0.0f, 100.0f, 60.0f, Unit::percent, true);
        addFloat (g, "tone", "Tone", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "glue", "Glue", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "width", "Width", 0.0f, 200.0f, 100.0f, Unit::percent, true);
        addChoice (g, "target", "Target", Limitteri::targetNames(), 1, true);
        setGroup ("Listen");
        addBool (g, "assistant", "Assistant", false, true);
        setGroup ("Tone");
        addFloat (g, "bass", "Bass", -6.0f, 6.0f, 0.0f, Unit::dB, false);
        addFloat (g, "air", "Air", -6.0f, 6.0f, 0.0f, Unit::dB, false);
        setGroup ("Warmth");
        addFloat (g, "warmth", "Warmth", 0.0f, 100.0f, 15.0f, Unit::percent, false);
        setGroup ("Imager");
        addFloat (g, "monobass", "Mono Bass", 20.0f, 300.0f, 120.0f, Unit::Hz, false, 100.0f);
        setGroup ("Maximizer");
        addFloat (g, "ceiling", "Ceiling", -3.0f, 0.0f, -1.0f, Unit::dB, false);
        addFloat (g, "release", "Release", 10.0f, 500.0f, 60.0f, Unit::ms, false, 80.0f);

        // v0.4 parameters.
        setGroup ("Listen");
        addBool (g, "compare", "Compare", false, true);
        addChoice (g, "genre", "Genre", maisteri::genreNames(), 0, true);
        addBool (g, "reference", "Reference", false, true);
        setGroup ("Tone");
        addChoice (g, "subfilter", "Sub Filter", { "Off", "20 Hz", "25 Hz", "30 Hz" }, 0, false);
        addChoice (g, "eqmode", "EQ Phase", { "Natural", "Linear" }, 0, false);
        const char* bandGroups[] { "Band 1 (low shelf)", "Band 2 (bell)", "Band 3 (bell)", "Band 4 (high shelf)" };
        const float bandFreqs[] { 80.0f, 300.0f, 2500.0f, 12000.0f };
        for (int b = 0; b < 4; ++b)
        {
            setGroup (bandGroups[b]);
            const juce::String n = "b" + juce::String (b + 1), l = "B" + juce::String (b + 1) + " ";
            addFloat (g, n + "freq", l + "Freq", 20.0f, 20000.0f, bandFreqs[b], Unit::Hz, false, 1000.0f);
            addFloat (g, n + "gain", l + "Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
            addFloat (g, n + "q", l + "Q", 0.3f, 2.0f, 0.7f, Unit::none, false, 0.8f);
            addChoice (g, n + "ms", l + "Channels", { "Stereo", "Mid", "Side" }, 0, false);
        }
        const float dynFreqs[] { 300.0f, 3500.0f };
        for (int b = 0; b < 2; ++b)
        {
            setGroup (b == 0 ? "Dynamic EQ 1" : "Dynamic EQ 2");
            const juce::String n = "d" + juce::String (b + 1), l = "D" + juce::String (b + 1) + " ";
            addBool (g, n + "on", l + "On", false, false);
            addFloat (g, n + "freq", l + "Freq", 100.0f, 12000.0f, dynFreqs[b], Unit::Hz, false, 1000.0f);
            addFloat (g, n + "thresh", l + "Threshold", 0.0f, 12.0f, 4.0f, Unit::dB, false);
            addFloat (g, n + "range", l + "Range", 0.0f, 6.0f, 3.0f, Unit::dB, false);
        }
        addChoice (g, "dlisten", "Listen", { "Off", "Band 1", "Band 2" }, 0, false);
        setGroup ("Glue");
        addChoice (g, "glueratio", "Ratio", { "Auto", "1.5:1", "2:1", "3:1", "4:1" }, 0, false);
        addFloat (g, "glueattack", "Attack", 0.1f, 100.0f, 15.0f, Unit::ms, false, 10.0f);
        addFloat (g, "gluerelease", "Release", 20.0f, 1000.0f, 150.0f, Unit::ms, false, 150.0f);
        addBool (g, "glueauto", "Auto Release", true, false);
        addFloat (g, "gluehp", "Sidechain HP", 20.0f, 300.0f, 20.0f, Unit::Hz, false, 80.0f); // 20 = off (v0.1 sound)
        addFloat (g, "gluemix", "Glue Mix", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        setGroup ("Multiband glue");
        addBool (g, "gluemulti", "Multiband", false, false);
        addFloat (g, "xlow", "Low Split", 60.0f, 500.0f, 150.0f, Unit::Hz, false, 150.0f);
        addFloat (g, "xhigh", "High Split", 1500.0f, 10000.0f, 4000.0f, Unit::Hz, false, 4000.0f);
        setGroup ("Warmth");
        addChoice (g, "warmband", "Warmth Band", { "Full", "Low", "High" }, 0, false);
        addChoice (g, "quality", "Quality", { "Eco", "High (2x)" }, 0, false);
        setGroup ("Imager");
        addFloat (g, "widthlow", "Low Width", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        addFloat (g, "widthmid", "Mid Width", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "widthhigh", "High Width", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        setGroup ("Maximizer");
        addChoice (g, "limstyle", "Style", { "Transparent", "Punchy", "Loud", "Safe" }, 0, false);
        addFloat (g, "lookahead", "Lookahead", 0.5f, 5.0f, 1.5f, Unit::ms, false);
        setGroup ("Output");
        addChoice (g, "dither", "Dither", { "Off", "16-bit", "24-bit" }, 0, false);
        addChoice (g, "dithershape", "Dither Shape", { "Flat", "Shaped" }, 0, false);

        orderUiGroups ({ "Main", "Listen", "Tone", "Band 1 (low shelf)", "Band 2 (bell)", "Band 3 (bell)", "Band 4 (high shelf)",
                         "Dynamic EQ 1", "Dynamic EQ 2", "Glue", "Multiband glue", "Warmth", "Imager", "Maximizer", "Output" });
    }

    //==========================================================================
    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        maxBlock = (int) spec.maximumBlockSize;
        const int nch = (int) std::min<juce::uint32> (2, spec.numChannels);

        glueComp.prepare (sr);
        for (auto& c : bandComp)
            c.prepare (sr);
        limiter.prepare (sr, 5.0f, nch);
        loud.prepare (sr);
        inLoud.prepare (sr);
        msBuffer.setSize (2, maxBlock);
        juce::dsp::ProcessSpec mono { sr, spec.maximumBlockSize, 1 };
        juce::dsp::ProcessSpec stereo { sr, spec.maximumBlockSize, 2 };
        for (auto* f : { &monoAp, &monoHp })
            f->prepare (mono);
        monoAp.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        monoHp.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
        for (auto* f : { &split1, &split2, &splitAp })
            f->prepare (stereo);
        splitAp.setType (juce::dsp::LinkwitzRileyFilterType::allpass);

        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing (spec.maximumBlockSize);

        // Linear phase: an odd-length FIR of about 42.7 ms (2047 taps at 48 kHz), so its
        // latency is about 21 ms. Uniform head partitions keep the convolution itself at 0.
        linTaps = (int) std::round (sr * 2047.0 / 48000.0) | 1;
        convolution = std::make_unique<juce::dsp::Convolution> (juce::dsp::Convolution::NonUniform { 256 });
        convolution->prepare (stereo);

        // Compare and reference monitoring: input delayed to line up with the output.
        inDelay.setSize (2, (int) std::ceil (sr * 0.12) + maxBlock);
        inDelay.clear();
        inDelayPos = 0;

        outRing.allocate (maisteri::BandAnalyser::size + 4096);
        inMidRing.allocate (maisteri::BandAnalyser::size + 4096);
        analyser.prepare (sr);
        loaderPool = std::make_unique<juce::ThreadPool> (juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Maisteri reference"));

        kernelSignature.clear();
        wasLinear = pi (eqMode) == 1;
        sinceKernelCheck = 0;
        if (wasLinear)
            designKernelNow (true);
        reset();
    }

    void release() override
    {
        stopLoader();
        convolution.reset();
        oversampler.reset();
        outRing.release();
        inMidRing.release();
        analyser.release();
        msBuffer.setSize (0, 0);
        inDelay.setSize (0, 0);
        activeRef.store (nullptr);
        refs.clear();
        loadedRefPath.clear();
    }

    void reset() override
    {
        dcBlock.reset(); subHp.reset();
        for (auto& f : eqMid) f.reset();
        for (auto& f : eqSide) f.reset();
        for (auto& d : dyn) d.reset();
        glueComp.reset(); glueScHp.reset();
        for (auto& c : bandComp) c.reset();
        split1.reset(); split2.reset(); splitAp.reset();
        warm.reset(); warmLp.reset(); warmHp.reset();
        monoAp.reset(); monoHp.reset(); sideLo.reset(); sideHi.reset();
        limiter.reset(); loud.reset(); inLoud.reset();
        for (auto& t : tpOut) t.reset();
        if (oversampler != nullptr) oversampler->reset();
        if (convolution != nullptr) convolution->reset();
        acc = {};
        lraHist.fill (0);
        lraCount = 0;
        tpMax.store (-100.0f);
        lastLoudness = -1.0f;
        compareGainDb = 0.0f;
        monitorSource = 0;
        ditherErr = {};
    }

    //==========================================================================
    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        if (n == 0)
            return;

        if (meterReset.exchange (false))
            resetMeters();
        if (analysisReset.exchange (false))
        {
            acc = {};
            inLoud.reset();
        }

        // Input side: keep a delayed copy for Compare, feed the Assistant's analysis.
        float inPeak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            inPeak = std::max (inPeak, std::max (std::abs (l), std::abs (r)));
            inMidRing.push (0.5f * (l + r));
        }
        inputPeak.store (std::max (inputPeak.load(), inPeak));
        inLoud.process (b, n);
        accumulateInput (b, n, nch);
        updateSilence (inPeak, n);

        const int latency = currentLatency();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* src = b.getReadPointer (std::min (ch, nch - 1));
            for (int i = 0; i < n; ++i)
                inDelay.setSample (ch, (inDelayPos + i) % inDelay.getNumSamples(), src[i]);
        }

        const float I = p (intensity) / 100.0f * 1.25f; // v0.1 macro curve, kept so old sessions sound the same

        cleanUp (b, n, nch);
        const bool linear = pi (eqMode) == 1;
        if (c.nonRealtime && linear)
            offlineKernel (n);
        wasLinear = linear;
        if (linear)
            linearEq (b, n, nch, I);
        else
            naturalEq (b, n, nch, I);
        const bool soloing = dynamicEq (b, n, nch);
        if (! soloing)
        {
            glueStage (b, n, nch, I);
            warmthStage (b, n, nch, I);
            imagerStage (b, n, nch, I);
            maximizer (b, n);
            ditherStage (b, n, nch);
        }
        else
        {
            for (int ch = 0; ch < nch; ++ch)
                juce::FloatVectorOperations::clip (b.getWritePointer (ch), b.getReadPointer (ch), -1.0f, 1.0f, n);
        }

        meterOutput (b, n, nch);
        monitor (b, n, nch, latency);
        inDelayPos = (inDelayPos + n) % inDelay.getNumSamples();
    }

    //==========================================================================
    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        stateRef = &state;
        pickUpLoadedReference (state);
        designKernelNow (false);
        tonalTick();
        assistantTick (state);
        if (++graveTicks > 60)
        {
            graveyard.clear(); // retired reference buffers, long out of the audio thread's hands
            graveTicks = 0;
        }
    }

    int getLatencySamples() const override { return currentLatency(); }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }

    juce::String getStatusText() const override
    {
        if (listening)
            return "Listening, " + juce::String (activeTicks / 20) + " s";
        if (trimming)
            return "Checking loudness";
        if (! suggestions.empty())
            return "Assistant: " + juce::String ((int) suggestions.size()) + " suggestions";
        if (assistantNote.isNotEmpty())
            return assistantNote;
        juce::String s = lufsText (shortTerm.load()) + " LUFS";
        if (tpMax.load() > -99.0f)
            s << ", true peak " << juce::String (tpMax.load(), 1) << " dB";
        return s;
    }

    bool isWarning() const override { return ! codecWarning().isEmpty(); }

    bool hasResponseCurve() const override { return true; }
    float getResponseDb (float freq) const override
    {
        // The mid channel's EQ (what most of the music goes through).
        const float I = p (intensity) / 100.0f * 1.25f;
        std::array<dsp::Svf, 7> f;
        setupEq (f, I, true);
        float mag = 1.0f;
        for (auto& x : f)
            mag *= x.magnitude (sr, freq);
        if (pi (subFilter) > 0)
        {
            dsp::CutFilter cut;
            cut.setup (true, sr, subFilterHz(), 4);
            mag *= cut.magnitude (sr, freq);
        }
        return dsp::gainToDb (mag);
    }

    bool getTonalBalance (TonalBalance& t) const override
    {
        std::lock_guard<std::mutex> lock (tonalMutex);
        t = tonal;
        return true;
    }

    //==========================================================================
    // Meters and monitoring for the Maisteri strip in the editor (message thread).
    struct Meters
    {
        float momentary = -70, shortTerm = -70, integrated = -70, lra = 0, truePeak = -100, plr = 0, correlation = 0;
        bool haveLra = false;
    };
    Meters getMeters() const
    {
        Meters m;
        m.momentary = momentaryLufs.load();
        m.shortTerm = shortTerm.load();
        m.integrated = integrated.load();
        m.lra = lra.load();
        m.haveLra = lraValid.load();
        m.truePeak = tpMax.load();
        m.plr = m.integrated > -69.0f && m.truePeak > -99.0f ? m.truePeak - m.integrated : 0.0f;
        m.correlation = correlation.load();
        return m;
    }
    void requestMeterReset() { meterReset = true; }

    /** "Spotify will turn this down 3.2 dB", or empty when there is nothing to say. */
    juce::String playbackNote() const
    {
        const float lufs = integrated.load();
        if (lufs < -60.0f)
            return {};
        const auto& t = Limitteri::targetInfo (pi (target));
        if (t.lufs < -20.0f) // broadcast: say how far from the spec we are
        {
            const float diff = lufs - t.lufs;
            return juce::String (std::abs (diff), 1) + " LU " + (diff >= 0 ? "above " : "below ") + t.name;
        }
        const auto& ref = juce::String (t.playback).isEmpty() ? Limitteri::targetInfo (1) : t;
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
        const float tp = tpMax.load(), lufs = integrated.load();
        const auto& t = Limitteri::targetInfo (pi (target));
        if (lufs > -11.0f && tp > -1.0f && juce::String (t.playback).isNotEmpty())
            return "Loud master with peaks above -1 dBTP: streaming codecs may distort it. Try Ceiling -1 dB or lower.";
        if (tp > t.maxTruePeak + 0.05f && lufs > -60.0f)
            return "Peaks reach " + juce::String (tp, 1) + " dBTP; " + juce::String (t.name) + " asks for " + juce::String (t.maxTruePeak, 1) + " or lower.";
        return {};
    }

    // Reference track -------------------------------------------------------
    /** Loads a reference in the background; the path is saved with the session. */
    void loadReference (const juce::File& file)
    {
        if (stateRef != nullptr)
            stateRef->state.setProperty (referenceProperty, file.getFullPathName(), nullptr);
        startLoad (file);
    }
    void clearReference()
    {
        if (stateRef != nullptr)
            stateRef->state.setProperty (referenceProperty, juce::String(), nullptr);
        retireActiveReference();
        loadedRefPath.clear();
        refStatus = {};
    }
    /** "Song.wav (-9.1 LUFS)", "Loading Song.wav...", an error, or empty. */
    juce::String getReferenceStatus() const { return refStatus; }
    bool hasReference() const { return activeRef.load() != nullptr; }

    // Assistant -------------------------------------------------------------
    struct Suggestion
    {
        juce::String param;  // parameter name inside Maisteri ("b2gain")
        float value = 0;     // plain value
        juce::String text;   // what and why, in plain words
    };
    const std::vector<Suggestion>& getSuggestions() const { return suggestions; }
    int getSuggestionRevision() const { return suggestionRevision; }

    /** After the Assistant's loudness is applied: listen to the result and trim Loudness
        until the output sits on the target (up to two passes of about 8 s). */
    void startLoudnessTrim()
    {
        if (Limitteri::targetLufs (pi (target)) >= 0.0f)
            return;
        trimPasses = 0;
        trimTicks = 0;
        trimming = true;
        meterReset = true;
        assistantNote = "Checking loudness";
    }
    bool isTrimming() const { return trimming; }
    void clearSuggestions()
    {
        suggestions.clear();
        ++suggestionRevision;
    }
    juce::String paramId (const juce::String& name) const { return pid (name); }

    static constexpr const char* referenceProperty = "maisteriReference";

private:
    //==========================================================================
    // Chain stages (audio thread).

    float subFilterHz() const noexcept { static const float f[] { 0.0f, 20.0f, 25.0f, 30.0f }; return f[juce::jlimit (0, 3, pi (subFilter))]; }

    void cleanUp (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        dcBlock.setCutoff (sr, 5.0f);
        const bool sub = pi (subFilter) > 0;
        if (sub)
            subHp.setup (true, sr, subFilterHz(), 4);
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* x = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                float v = dcBlock.highPass (x[i], ch);
                if (sub)
                    v = subHp.process (v, ch);
                x[i] = v;
            }
        }
    }

    /** Sections 0-2: Bass shelf, Air shelf and Tone tilt (both channels); 3-6: bands 1-4.
        For `mid`, bands set to Side are flat; otherwise bands set to Mid are flat. */
    void setupEq (std::array<dsp::Svf, 7>& f, float I, bool mid) const noexcept
    {
        const float t = p (tone) / 100.0f * I;
        f[0].setup (dsp::Svf::Type::lowShelf, sr, 120.0f, 0.6f, p (bass) - 3.0f * t);
        f[1].setup (dsp::Svf::Type::highShelf, sr, 6000.0f, 0.6f, p (air) + 3.0f * t);
        f[2].setup (dsp::Svf::Type::bell, sr, 1000.0f, 0.7f, 0.0f);
        for (int k = 0; k < 4; ++k)
        {
            const int base = b1freq + 4 * k;
            const int ms = pi (base + 3);
            const bool active = ms == 0 || (ms == 1) == mid;
            const auto type = k == 0 ? dsp::Svf::Type::lowShelf : (k == 3 ? dsp::Svf::Type::highShelf : dsp::Svf::Type::bell);
            f[(size_t) (3 + k)].setup (type, sr, p (base), p (base + 2), active ? p (base + 1) : 0.0f);
        }
    }

    void naturalEq (juce::AudioBuffer<float>& b, int n, int nch, float I) noexcept
    {
        setupEq (eqMid, I, true);
        setupEq (eqSide, I, false);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            float m = 0.5f * (l + r), s = 0.5f * (l - r);
            for (auto& f : eqMid)
                m = f.process (m, 0);
            if (nch > 1)
                for (auto& f : eqSide)
                    s = f.process (s, 0);
            b.getWritePointer (0)[i] = m + s;
            if (nch > 1)
                b.getWritePointer (1)[i] = m - s;
        }
    }

    /** Offline render: no timer is guaranteed to run and nothing has to be on time, so build
        the kernel right here when Linear is switched on, and follow later EQ changes. */
    void offlineKernel (int n)
    {
        sinceKernelCheck += n;
        if (! wasLinear)
            designKernelNow (true);
        else if (sinceKernelCheck >= (int) (sr * 0.05))
            designKernelNow (false);
        else
            return;
        sinceKernelCheck = 0;
    }

    void linearEq (juce::AudioBuffer<float>& b, int n, int nch, float I) noexcept
    {
        if (convolution == nullptr)
            return;
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            msBuffer.setSample (0, i, 0.5f * (l + r));
            msBuffer.setSample (1, i, 0.5f * (l - r));
        }
        juce::dsp::AudioBlock<float> block (msBuffer.getArrayOfWritePointers(), 2, (size_t) n);
        convolution->process (juce::dsp::ProcessContextReplacing<float> (block)); // also installs a newly built kernel
        if (convolution->getCurrentIRSize() != linTaps)
        {
            naturalEq (b, n, nch, I); // just switched to Linear: the kernel is still being built
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float m = msBuffer.getSample (0, i), s = msBuffer.getSample (1, i);
            b.getWritePointer (0)[i] = m + s;
            if (nch > 1)
                b.getWritePointer (1)[i] = m - s;
        }
    }

    struct DynBand
    {
        dsp::Svf detector, cut;
        float fast = 0.0f, slow = 0.0f, gainDb = 0.0f;
        void reset() { detector.reset(); cut.reset(); fast = slow = gainDb = 0.0f; }
    };

    /** Returns true when a band is being soloed (Listen). */
    bool dynamicEq (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        const int listen = pi (dListen);
        const bool any = pb (d1on) || pb (d2on) || listen > 0;
        if (! any)
            return false;
        const float att = dsp::msToCoeff (5.0f, sr), rel = dsp::msToCoeff (120.0f, sr), slowC = dsp::msToCoeff (1500.0f, sr);
        for (int k = 0; k < 2; ++k)
        {
            auto& d = dyn[(size_t) k];
            const int base = d1on + 4 * k;
            const bool on = pb (base);
            const bool solo = listen == k + 1;
            if (! on && ! solo)
            {
                d.gainDb = 0.0f;
                continue;
            }
            const float freq = p (base + 1), thresh = p (base + 2), range = p (base + 3);
            d.detector.setup (dsp::Svf::Type::bandPass, sr, freq, 1.4f);
            for (int i0 = 0; i0 < n; i0 += 16)
            {
                const int i1 = std::min (n, i0 + 16);
                for (int i = i0; i < i1; ++i)
                {
                    const float l = b.getReadPointer (0)[i];
                    const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
                    const float bp = d.detector.process (0.5f * (l + r), 0);
                    const float e = bp * bp;
                    d.fast = e + (e > d.fast ? att : rel) * (d.fast - e);
                    d.slow = e + slowC * (d.slow - e);
                    if (solo)
                    {
                        b.getWritePointer (0)[i] = bp;
                        if (nch > 1)
                            b.getWritePointer (1)[i] = bp;
                    }
                }
                if (solo || ! on)
                    continue;
                // Cut only when the band jumps above its own recent average by more than Threshold.
                const float over = 10.0f * std::log10 ((d.fast + 1.0e-12f) / (d.slow + 1.0e-12f)) - thresh;
                const float want = juce::jlimit (0.0f, range, over * 0.6f);
                d.gainDb += 0.3f * (want - d.gainDb);
                d.cut.setup (dsp::Svf::Type::bell, sr, freq, 1.4f, -d.gainDb);
                for (int ch = 0; ch < nch; ++ch)
                {
                    auto* x = b.getWritePointer (ch);
                    for (int i = i0; i < i1; ++i)
                        x[i] = d.cut.process (x[i], ch);
                }
            }
            if (solo)
                return true;
        }
        return false;
    }

    void glueStage (juce::AudioBuffer<float>& b, int n, int nch, float I) noexcept
    {
        const float gl = p (glue) / 100.0f * I;
        dsp::Compressor::Settings cs;
        cs.threshold = -8.0f - 22.0f * gl;
        static const float ratios[] { 0.0f, 1.5f, 2.0f, 3.0f, 4.0f };
        const int rIdx = pi (glueRatio);
        cs.ratio = rIdx == 0 ? 1.5f + 1.0f * gl : ratios[juce::jlimit (1, 4, rIdx)];
        cs.knee = 10.0f;
        cs.attackMs = p (glueAttack);
        cs.releaseMs = p (glueRelease);
        cs.rmsBlend = 0.7f;
        cs.autoRelease = pb (glueAuto);
        const float makeup = dsp::dbToGain (0.6f * dsp::Compressor::autoMakeupDb (cs));
        const float mix = p (glueMix) / 100.0f;
        const bool hp = p (glueHp) > 21.0f;
        glueScHp.setup (dsp::Svf::Type::highPass, sr, p (glueHp), 0.707f);

        if (! pb (glueMulti))
        {
            glueComp.setSettings (cs);
            for (int i = 0; i < n; ++i)
            {
                const float l = b.getReadPointer (0)[i];
                const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
                const float dl = hp ? glueScHp.process (l, 0) : l;
                const float dr = hp ? glueScHp.process (r, 1) : r;
                float g0, g1;
                glueComp.process (dl, dr, g0, g1, nch);
                b.getWritePointer (0)[i] = l + mix * (l * g0 * makeup - l);
                if (nch > 1)
                    b.getWritePointer (1)[i] = r + mix * (r * g1 * makeup - r);
            }
            grGlue = glueComp.takeGainReduction();
            return;
        }

        // Three bands, Linkwitz-Riley 24 dB/oct, the low band all-passed at the high split
        // so the bands sum back flat.
        for (auto& c : bandComp)
            c.setSettings (cs);
        const float xl = p (xLow), xh = std::max (p (xHigh), xl * 2.0f);
        if (std::abs (xl - lastXl) > 0.01f) { split1.setCutoffFrequency (xl); lastXl = xl; }
        if (std::abs (xh - lastXh) > 0.01f) { split2.setCutoffFrequency (xh); splitAp.setCutoffFrequency (xh); lastXh = xh; }
        for (int i = 0; i < n; ++i)
        {
            float band[3][2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = b.getReadPointer (std::min (ch, nch - 1))[i];
                float lo, rest, mid, hi;
                split1.processSample (ch, x, lo, rest);
                split2.processSample (ch, rest, mid, hi);
                lo = splitAp.processSample (ch, lo);
                band[0][ch] = lo; band[1][ch] = mid; band[2][ch] = hi;
            }
            float out[2] { 0.0f, 0.0f };
            for (int k = 0; k < 3; ++k)
            {
                float g0, g1;
                bandComp[(size_t) k].process (band[k][0], band[k][1], g0, g1, nch);
                out[0] += band[k][0] * g0;
                out[1] += band[k][1] * g1;
            }
            // Dry is phase-matched through the same filters: the band sum.
            const float sum0 = band[0][0] + band[1][0] + band[2][0], sum1 = band[0][1] + band[1][1] + band[2][1];
            b.getWritePointer (0)[i] = sum0 + mix * (out[0] * makeup - sum0);
            if (nch > 1)
                b.getWritePointer (1)[i] = sum1 + mix * (out[1] * makeup - sum1);
        }
        grGlue = std::max ({ bandComp[0].takeGainReduction(), bandComp[1].takeGainReduction(), bandComp[2].takeGainReduction() });
    }

    void warmthStage (juce::AudioBuffer<float>& b, int n, int nch, float I) noexcept
    {
        const float warmAmt = p (warmth) / 100.0f * I;
        const bool high = pi (quality) == 1 && oversampler != nullptr;
        if (warmAmt <= 0.001f && ! high)
            return;
        const int band = pi (warmBand);
        const float drive = 1.0f + 2.0f * warmAmt;
        warm.stepInEarly (high);

        auto run = [&] (float* const* data, int channels, int num, double rate)
        {
            warmLp.setCutoff (rate, 250.0f);
            warmHp.setCutoff (rate, 3000.0f);
            if (warmAmt <= 0.001f)
                return;
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < num; ++i)
                {
                    const float x = data[ch][i];
                    const float part = band == 1 ? warmLp.lowPass (x, ch) : (band == 2 ? warmHp.highPass (x, ch) : x);
                    data[ch][i] = x + warmAmt * (warm.process (part * drive, ch) / drive - part);
                }
        };

        if (! high)
        {
            run (b.getArrayOfWritePointers(), nch, n, sr);
            return;
        }
        juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        auto up = oversampler->processSamplesUp (block);
        float* ptrs[2] { up.getChannelPointer (0), nch > 1 ? up.getChannelPointer (1) : up.getChannelPointer (0) };
        run (ptrs, nch, (int) up.getNumSamples(), sr * 2.0);
        oversampler->processSamplesDown (block);
    }

    void imagerStage (juce::AudioBuffer<float>& b, int n, int nch, float I) noexcept
    {
        if (nch < 2)
            return;
        const float sideGain = 1.0f + (p (width) / 100.0f - 1.0f) * std::min (1.0f, I);
        const float gLo = std::min (1.0f, sideGain * p (widthLow) / 100.0f);
        const float gMid = sideGain * p (widthMid) / 100.0f;
        const float gHi = sideGain * p (widthHigh) / 100.0f;
        const bool split = std::abs (gLo - gMid) > 1.0e-4f || std::abs (gHi - gMid) > 1.0e-4f;
        sideLo.setup (dsp::Svf::Type::lowPass, sr, 250.0f, 0.707f);
        sideHi.setup (dsp::Svf::Type::highPass, sr, 4000.0f, 0.707f);
        const float mono = p (monoBass);
        const bool monoOn = mono > 21.0f;
        if (monoOn && std::abs (mono - lastMono) > 0.01f)
        {
            monoAp.setCutoffFrequency (mono);
            monoHp.setCutoffFrequency (mono);
            lastMono = mono;
        }
        auto* L = b.getWritePointer (0);
        auto* R = b.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            float m = 0.5f * (L[i] + R[i]);
            float s = 0.5f * (L[i] - R[i]);
            if (monoOn)
            {
                // 24 dB/oct: no stereo below the mono-bass frequency. The mid gets the matching
                // all-pass so mid and side stay in phase above it.
                m = monoAp.processSample (0, m);
                s = monoHp.processSample (0, s);
            }
            if (split)
            {
                const float lo = sideLo.process (s, 0), hi = sideHi.process (s, 0);
                s = gLo * lo + gMid * (s - lo - hi) + gHi * hi;
            }
            else
                s *= gMid;
            L[i] = m + s;
            R[i] = m - s;
        }
    }

    void maximizer (juce::AudioBuffer<float>& b, int n) noexcept
    {
        const float g = dsp::dbToGain (p (loudness));
        b.applyGainRamp (0, n, lastLoudness < 0.0f ? g : lastLoudness, g); // ramped, so automation has no steps
        lastLoudness = g;
        const int st = pi (limStyle);
        float rel = p (releaseMs), ceil = p (ceiling), la = p (lookahead);
        if (st == 1) { rel *= 0.6f; la = std::max (la, 1.0f); }
        if (st == 2) rel *= 0.5f;
        if (st == 3) { rel *= 1.6f; ceil -= 0.3f; la = std::max (la, 3.0f); }
        limiter.setLookahead (la);
        limiter.setParams (ceil - 0.1f, rel, true); // 0.1 dB safety for meters that read inter-sample peaks differently
        limiter.process (b, n);
        grNow.store (std::max (limiter.takeGainReduction(), 0.0f));
    }

    void ditherStage (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        const int d = pi (dither);
        if (d == 0)
            return;
        const float lsb = d == 1 ? 1.0f / 32768.0f : 1.0f / 8388608.0f;
        const bool shaped = pi (ditherShape) == 1;
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* x = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                // TPDF dither; Shaped feeds the quantisation error back (first order), moving
                // the noise up towards the top octave where hearing is least sensitive.
                const float v = x[i] - (shaped ? ditherErr[(size_t) ch] : 0.0f);
                const float y = std::round ((v + (noise.next() + noise.next()) * 0.5f * lsb) / lsb) * lsb;
                ditherErr[(size_t) ch] = y - v;
                x[i] = y;
            }
        }
    }

    //==========================================================================
    // Metering and monitoring (audio thread).

    void meterOutput (const juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        loud.process (b, n);
        momentaryLufs.store (loud.momentary);
        shortTerm.store (loud.shortTerm);
        integrated.store (loud.integrated);

        float tp = 0.0f;
        const float corrC = dsp::msToCoeff (300.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            tp = std::max ({ tp, tpOut[0].process (l, 0), tpOut[1].process (r, 1) });
            corrLR = l * r + corrC * (corrLR - l * r);
            corrLL = l * l + corrC * (corrLL - l * l);
            corrRR = r * r + corrC * (corrRR - r * r);
            outRing.push (0.5f * (l + r));
        }
        if (tp > 1.0e-6f)
            tpMax.store (std::max (tpMax.load(), dsp::gainToDb (tp)));
        const float denom = std::sqrt (corrLL * corrRR);
        correlation.store (denom > 1.0e-9f ? juce::jlimit (-1.0f, 1.0f, corrLR / denom) : 0.0f);

        // Loudness range: short-term values every 100 ms, EBU Tech 3342 gating.
        lraSamples += n;
        const int step = (int) (sr * 0.1);
        while (lraSamples >= step)
        {
            lraSamples -= step;
            if (++lraSteps < 30 || loud.shortTerm <= -70.0f)
                continue;
            ++lraHist[(size_t) juce::jlimit (0, 799, (int) ((loud.shortTerm + 70.0f) * 10.0f))];
            if (++lraCount % 10 == 0)
                updateLra();
        }
    }

    void updateLra() noexcept
    {
        const auto& power = dsp::LoudnessMeter::binPowers();
        double sum = 0.0;
        long count = 0;
        for (int i = 0; i < 800; ++i)
            if (lraHist[(size_t) i] > 0)
            {
                sum += lraHist[(size_t) i] * power[(size_t) i];
                count += lraHist[(size_t) i];
            }
        if (count < 10)
            return;
        const double gate = -0.691 + 10.0 * std::log10 (sum / count) - 20.0;
        const int start = juce::jlimit (0, 799, (int) ((gate + 70.0) * 10.0));
        long gated = 0;
        for (int i = start; i < 800; ++i)
            gated += lraHist[(size_t) i];
        if (gated < 10)
            return;
        auto percentile = [&] (double q)
        {
            long seen = 0;
            const long want = (long) std::ceil (q * (double) gated);
            for (int i = start; i < 800; ++i)
            {
                seen += lraHist[(size_t) i];
                if (seen >= want)
                    return (i + 0.5f) / 10.0f - 70.0f;
            }
            return 10.0f;
        };
        lra.store (std::max (0.0f, percentile (0.95) - percentile (0.10)));
        lraValid.store (true);
    }

    void resetMeters() noexcept
    {
        loud.reset();
        lraHist.fill (0);
        lraCount = lraSteps = lraSamples = 0;
        lra.store (0.0f);
        lraValid.store (false);
        tpMax.store (-100.0f);
    }

    /** New playback after two seconds of silence starts fresh meters. */
    void updateSilence (float peak, int n) noexcept
    {
        if (peak < 1.0e-5f)
            silentSamples += n;
        else
        {
            if (silentSamples > (long) (sr * 2.0))
                resetMeters();
            silentSamples = 0;
        }
    }

    void accumulateInput (const juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        lowSplit.setCutoff (sr, 150.0f);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            const float m = 0.5f * (l + r), s = 0.5f * (l - r);
            const float mLo = lowSplit.lowPass (m, 0), sLo = lowSplit.lowPass (s, 1);
            acc.mid2 += m * m; acc.side2 += s * s;
            acc.midLow2 += mLo * mLo; acc.sideLow2 += sLo * sLo;
            acc.peak = std::max (acc.peak, (double) std::max (std::abs (l), std::abs (r)));
            ++acc.samples;
        }
        const auto db = [] (double v, long count) { return 10.0f * (float) std::log10 (std::max (1.0e-12, v / std::max (1L, count))); };
        snapSide.store (db (acc.side2, acc.samples) - db (acc.mid2, acc.samples));
        snapSideLow.store (db (acc.sideLow2, acc.samples) - db (acc.midLow2, acc.samples));
        const float rmsDb = db (acc.mid2 + acc.side2, acc.samples);
        snapCrest.store (20.0f * std::log10 ((float) std::max (1.0e-6, acc.peak)) - rmsDb);
        snapLufs.store (inLoud.integrated);
        snapSeconds.store ((float) acc.samples / (float) sr);
    }

    int currentLatency() const noexcept
    {
        int l = limiter.getLatency();
        if (pi (eqMode) == 1)
            l += linTaps / 2;
        if (pi (quality) == 1 && oversampler != nullptr)
            l += (int) oversampler->getLatencyInSamples();
        return l;
    }

    /** Output what the user asked to hear: the master, the input (Compare) or the reference,
        each at the master's loudness. Switches crossfade over one block. */
    void monitor (juce::AudioBuffer<float>& b, int n, int nch, int latency) noexcept
    {
        auto* ref = activeRef.load();
        const int want = (pb (reference) && ref != nullptr) ? 2 : (pb (compare) ? 1 : 0);

        // Compare gain follows the loudness difference slowly so it never pumps.
        if (loud.shortTerm > -60.0f && inLoud.shortTerm > -60.0f)
        {
            const float wantDb = juce::jlimit (-24.0f, 24.0f, loud.shortTerm - inLoud.shortTerm);
            compareGainDb += (wantDb - compareGainDb) * std::min (1.0f, (float) n / (float) (sr * 0.5));
        }
        const float masterLufs = loud.integrated > -60.0f ? loud.integrated : loud.shortTerm;
        const float refGain = ref != nullptr && masterLufs > -60.0f ? dsp::dbToGain (juce::jlimit (-30.0f, 30.0f, masterLufs - ref->lufs)) : 1.0f;
        const float cmpGain = dsp::dbToGain (compareGainDb);

        if (want == 0 && monitorSource == 0)
            return;

        const int dSize = inDelay.getNumSamples();
        const int refLen = ref != nullptr ? ref->audio.getNumSamples() : 0;
        auto sourceSample = [&] (int source, int ch, int i, int pos) -> float
        {
            if (source == 1)
                return cmpGain * inDelay.getSample (ch, (inDelayPos + i - latency + 2 * dSize) % dSize);
            if (source == 2 && refLen > 0)
                return refGain * ref->audio.getSample (std::min (ch, ref->audio.getNumChannels() - 1), (pos + i) % refLen);
            return b.getSample (ch, i);
        };
        const int from = monitorSource;
        for (int i = 0; i < n; ++i)
        {
            const float t = from == want ? 1.0f : (float) (i + 1) / (float) n;
            for (int ch = 0; ch < nch; ++ch)
            {
                const float a = from == want ? 0.0f : sourceSample (from, ch, i, refPos);
                const float c = sourceSample (want, ch, i, refPos);
                b.setSample (ch, i, a + t * (c - a));
            }
        }
        if ((want == 2 || from == 2) && refLen > 0)
            refPos = (refPos + n) % refLen;
        monitorSource = want;
    }

    //==========================================================================
    // Linear-phase kernel (message thread, or the render thread when rendering offline).

    void designKernelNow (bool force)
    {
        const std::lock_guard<std::mutex> lock (kernelMutex); // never taken by a realtime audio thread
        if (! force && (convolution == nullptr || pi (eqMode) != 1))
            return;
        // Rebuild only when something that shapes the EQ changed.
        std::vector<float> sig { p (intensity), p (tone), p (bass), p (air), (float) sr };
        for (int k = b1freq; k <= b4ms; ++k)
            sig.push_back (p (k));
        if (! force && sig == kernelSignature)
            return;
        kernelSignature = sig;
        if (convolution == nullptr)
            return;

        const int taps = linTaps, half = taps / 2;
        int order = 1;
        while ((1 << order) < taps * 4)
            ++order;
        const int size = 1 << order;
        juce::dsp::FFT fft (order);
        juce::AudioBuffer<float> kernel (2, taps);
        const float I = p (intensity) / 100.0f * 1.25f;
        std::vector<float> work ((size_t) size * 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            std::array<dsp::Svf, 7> f;
            setupEq (f, I, ch == 0);
            std::fill (work.begin(), work.end(), 0.0f);
            // Zero-phase spectrum (real, even), interleaved complex for the inverse FFT.
            for (int k = 0; k <= size / 2; ++k)
            {
                const float freq = std::max (1.0f, (float) k * (float) sr / (float) size);
                float mag = 1.0f;
                for (auto& x : f)
                    mag *= x.magnitude (sr, std::min (freq, (float) sr * 0.49f));
                work[(size_t) (2 * k)] = mag;
                if (k > 0 && k < size / 2)
                    work[(size_t) (2 * (size - k))] = mag;
            }
            fft.performRealOnlyInverseTransform (work.data());
            // The impulse is centred on sample 0 (wrapped); take ±half around it, with a
            // short taper only at the very ends so the low-frequency detail survives.
            for (int i = -half; i <= half; ++i)
            {
                const float h = work[(size_t) ((i + size) % size)];
                const float edge = (float) (half - std::abs (i)) / (float) (half * 0.15f);
                const float w = edge >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos (dsp::pi * edge);
                kernel.setSample (ch, i + half, h * w);
            }
        }
        convolution->loadImpulseResponse (std::move (kernel), sr, juce::dsp::Convolution::Stereo::yes,
                                          juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        if (force)
        {
            // At prepare time nothing is playing yet: preparing again builds the kernel right
            // here, so an offline render starts with the right EQ.
            convolution->prepare ({ sr, (juce::uint32) maxBlock, 2 });
            convolution->reset();
        }
    }

    //==========================================================================
    // Tonal balance (message thread).

    void tonalTick()
    {
        if (! analyser.isPrepared() || ! outRing.isAllocated())
            return;
        std::array<float, TonalBalance::numBands> centre {}, tol {};
        const int g = pi (genre);
        maisteri::genreTarget (g, centre, tol);

        frame.resize ((size_t) maisteri::BandAnalyser::size);
        outRing.copyLatest (frame.data(), maisteri::BandAnalyser::size);
        maisteri::BandAnalyser::Bands power {};
        const float ms = analyser.analyse (frame.data(), power);
        if (ms > 1.0e-7f) // skip silence
        {
            const float a = masterAvgFrames < 120 ? 1.0f / (float) (masterAvgFrames + 1) : 1.0f / 120.0f; // ~6 s memory
            for (size_t k = 0; k < power.size(); ++k)
                masterAvg[k] += a * (power[k] / ms - masterAvg[k]);
            ++masterAvgFrames;
        }

        std::lock_guard<std::mutex> lock (tonalMutex);
        tonal.targetName = maisteri::genreNames()[g];
        for (int k = 0; k < TonalBalance::numBands; ++k)
        {
            tonal.targetLow[(size_t) k] = centre[(size_t) k] - tol[(size_t) k];
            tonal.targetHigh[(size_t) k] = centre[(size_t) k] + tol[(size_t) k];
        }
        tonal.haveTarget = true;
        if (masterAvgFrames > 4)
        {
            maisteri::BandAnalyser::toRelativeDb (masterAvg, tonal.master);
            tonal.haveMaster = true;
        }
        if (auto* r = activeRef.load())
        {
            tonal.reference = r->balance;
            tonal.haveReference = true;
        }
        else
            tonal.haveReference = false;
    }

    //==========================================================================
    // Assistant (message thread).

    void assistantTick (juce::AudioProcessorValueTreeState& state)
    {
        const bool on = pb (assistant);
        if (on && ! wasOn)
        {
            listening = true;
            activeTicks = silentTicks = 0;
            listenFrames = 0;
            inAvg.fill (0.0f);
            harsh.clear(); mud.clear();
            harsh.reserve (1000); mud.reserve (1000);
            suggestions.clear();
            ++suggestionRevision;
            assistantNote = {};
            analysisReset = true;
            meterReset = true;
        }
        if (! on && wasOn && listening)
        {
            // Stopped by hand: use what we heard if it is enough.
            wasOn = on;
            listening = false;
            if (activeTicks >= 60)
                propose();
            else
                assistantNote = "Need more audio";
            return;
        }
        wasOn = on;
        if (trimming)
            trimTick (state);
        if (! listening)
            return;

        const float peak = inputPeak.exchange (0.0f);
        if (peak > 1.0e-3f)
        {
            ++activeTicks;
            silentTicks = 0;
            listenFrame();
        }
        else
            ++silentTicks;

        // Listen until playback stops (after at least 10 s), or 45 s at most.
        if ((activeTicks >= 200 && silentTicks >= 30) || activeTicks >= 900)
        {
            listening = false;
            propose();
            setParam (state, "assistant", 0.0f);
            wasOn = false;
        }
    }

    void trimTick (juce::AudioProcessorValueTreeState& state)
    {
        if (inputPeak.exchange (0.0f) > 1.0e-3f)
            ++trimTicks;
        if (trimTicks < 160 || integrated.load() < -60.0f)
            return;
        const float want = Limitteri::targetLufs (pi (target));
        const float diff = want - integrated.load();
        if (std::abs (diff) > 0.2f && trimPasses < 2)
        {
            setParam (state, "loudness", juce::jlimit (0.0f, 24.0f, p (loudness) + diff));
            ++trimPasses;
            trimTicks = 0;
            meterReset = true;
            return;
        }
        trimming = false;
        assistantNote = {};
    }

    void listenFrame()
    {
        frame.resize ((size_t) maisteri::BandAnalyser::size);
        inMidRing.copyLatest (frame.data(), maisteri::BandAnalyser::size);
        maisteri::BandAnalyser::Bands power {};
        const float ms = analyser.analyse (frame.data(), power);
        if (ms < 1.0e-7f)
            return;
        double total = 0.0, h = 0.0, m = 0.0;
        for (int k = 0; k < TonalBalance::numBands; ++k)
        {
            const float f = TonalBalance::bandFrequency (k);
            inAvg[(size_t) k] += power[(size_t) k] / ms;
            total += power[(size_t) k];
            if (f >= 2000.0f && f <= 6500.0f) h += power[(size_t) k];
            if (f >= 200.0f && f <= 500.0f) m += power[(size_t) k];
        }
        harsh.push_back (10.0f * (float) std::log10 ((h + 1.0e-20) / (total + 1.0e-20)));
        mud.push_back (10.0f * (float) std::log10 ((m + 1.0e-20) / (total + 1.0e-20)));
        ++listenFrames;
    }

    /** How far a band's level jumps above its typical level (95th percentile - median). */
    static float jumpiness (std::vector<float> v)
    {
        if (v.size() < 20)
            return 0.0f;
        std::sort (v.begin(), v.end());
        return v[(size_t) (0.95 * (double) (v.size() - 1))] - v[v.size() / 2];
    }

    void propose()
    {
        suggestions.clear();
        ++suggestionRevision;
        if (listenFrames < 10)
        {
            assistantNote = "Need more audio";
            return;
        }
        const float scale = p (intensity) / 100.0f; // honest 0..100 %
        const int g = pi (genre);
        const auto genreName = maisteri::genreNames()[g];
        std::array<float, TonalBalance::numBands> measured {}, centre {}, tol {};
        maisteri::BandAnalyser::toRelativeDb (inAvg, measured);
        maisteri::genreTarget (g, centre, tol);
        std::array<float, TonalBalance::numBands> dev {};
        for (int k = 0; k < TonalBalance::numBands; ++k)
            dev[(size_t) k] = measured[(size_t) k] - centre[(size_t) k];
        auto avgDev = [&] (float f0, float f1)
        {
            double s = 0.0; int c = 0;
            for (int k = 0; k < TonalBalance::numBands; ++k)
                if (TonalBalance::bandFrequency (k) >= f0 && TonalBalance::bandFrequency (k) <= f1) { s += dev[(size_t) k]; ++c; }
            return c > 0 ? (float) (s / c) : 0.0f;
        };
        auto add = [this] (const juce::String& param, float value, const juce::String& text)
        {
            suggestions.push_back ({ param, value, text });
        };
        auto db1 = [] (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };

        // Low end and top end: the Bass and Air shelves.
        const float low = avgDev (40.0f, 110.0f);
        const float bassSet = juce::jlimit (-4.0f, 4.0f, -0.7f * low * scale);
        if (std::abs (bassSet) >= 0.5f)
            add ("bass", bassSet, "Bass " + db1 (bassSet) + ": the low end is " + juce::String (std::abs (low), 1)
                                  + " dB " + (low > 0 ? "heavier" : "lighter") + " than most " + genreName + " masters.");
        const float top = avgDev (7000.0f, 14000.0f);
        const float airSet = juce::jlimit (-4.0f, 4.0f, -0.7f * top * scale);
        if (std::abs (airSet) >= 0.5f)
            add ("air", airSet, "Air " + db1 (airSet) + ": the top end is " + juce::String (std::abs (top), 1)
                                + " dB " + (top > 0 ? "brighter" : "duller") + " than most " + genreName + " masters.");

        // Two bells where the middle strays furthest from the target (smoothed over 3 bands).
        std::array<float, TonalBalance::numBands> sm {};
        for (int k = 0; k < TonalBalance::numBands; ++k)
        {
            float s = 0.0f; int c = 0;
            for (int j = k - 1; j <= k + 1; ++j)
                if (j >= 0 && j < TonalBalance::numBands) { s += dev[(size_t) j]; ++c; }
            sm[(size_t) k] = s / (float) c;
        }
        int used = -100;
        for (int bell = 0; bell < 2; ++bell)
        {
            int best = -1;
            float bestAbs = 1.5f;
            for (int k = 0; k < TonalBalance::numBands; ++k)
            {
                const float f = TonalBalance::bandFrequency (k);
                if (f < 150.0f || f > 6500.0f || std::abs (k - used) < 3)
                    continue;
                if (std::abs (sm[(size_t) k]) > bestAbs)
                {
                    bestAbs = std::abs (sm[(size_t) k]);
                    best = k;
                }
            }
            if (best < 0)
                break;
            used = best;
            const float f = TonalBalance::bandFrequency (best);
            const float gain = juce::jlimit (-4.0f, 4.0f, -0.6f * sm[(size_t) best] * scale);
            if (std::abs (gain) < 0.5f)
                continue;
            const juce::String n = bell == 0 ? "b2" : "b3";
            add (n + "freq", f, {});
            add (n + "q", 1.0f, {});
            add (n + "ms", 0.0f, {});
            add (n + "gain", gain, "Band " + juce::String (bell + 2) + " " + db1 (gain) + " at " + format (f, Unit::Hz) + ": "
                                  + (sm[(size_t) best] > 0 ? "this area sticks out" : "this area is thin") + " compared with most "
                                  + genreName + " masters.");
        }

        // Dynamic EQ when harshness or mud comes and goes.
        const float hj = jumpiness (harsh), mj = jumpiness (mud);
        if (hj > 6.0f)
        {
            add ("d2freq", 3500.0f, {});
            add ("d2thresh", 4.0f, {});
            add ("d2range", juce::jlimit (1.0f, 6.0f, 3.0f * std::max (0.3f, scale) * 1.4f), {});
            add ("d2on", 1.0f, "Dynamic EQ 2 on at 3.5 kHz: harsh moments jump " + juce::String (hj, 1) + " dB above the usual level, so it cuts only then.");
        }
        if (mj > 6.0f)
        {
            add ("d1freq", 300.0f, {});
            add ("d1thresh", 4.0f, {});
            add ("d1range", juce::jlimit (1.0f, 6.0f, 3.0f * std::max (0.3f, scale) * 1.4f), {});
            add ("d1on", 1.0f, "Dynamic EQ 1 on at 300 Hz: the low mids build up now and then (" + juce::String (mj, 1) + " dB jumps).");
        }

        // Glue from how punchy the mix is.
        const float crest = snapCrest.load();
        const float glueSet = crest > 16.0f ? 45.0f : (crest > 12.0f ? 30.0f : 15.0f);
        add ("glue", glueSet, "Glue " + juce::String ((int) glueSet) + "%: peaks are " + juce::String (crest, 1)
                              + " dB above the average, " + (crest > 16.0f ? "a very punchy mix that can take more glue."
                                                                         : crest > 12.0f ? "a normal amount of punch." : "already dense, so only a little."));

        if (p (glueHp) < 21.0f && avgDev (40.0f, 110.0f) > -1.0f)
            add ("gluehp", 100.0f, "Glue sidechain high-pass 100 Hz: the kick and bass stop pumping the glue, so it reacts to the music instead.");

        // Width and mono bass.
        const float side = snapSide.load(), sideLow = snapSideLow.load();
        const float widthSet = side < -20.0f ? 125.0f : (side > -8.0f ? 90.0f : 110.0f);
        add ("width", widthSet, "Width " + juce::String ((int) widthSet) + "%: " + (side < -20.0f ? "the mix is narrow." : side > -8.0f ? "the mix is very wide; this keeps it mono-safe." : "a touch of extra space."));
        if (sideLow > -15.0f)
            add ("monobass", 150.0f, "Mono Bass 150 Hz: there is stereo in the bass (" + juce::String (sideLow, 1)
                                     + " dB side), which can vanish on mono club systems.");

        // Loudness for the target.
        const int t = pi (target);
        const float inL = snapLufs.load();
        if (t > 0 && inL > -60.0f)
        {
            const auto& ti = Limitteri::targetInfo (t);
            const float loudSet = juce::jlimit (0.0f, 18.0f, ti.lufs - inL + 1.0f); // +1: glue/limiter losses
            add ("loudness", loudSet, "Loudness +" + juce::String (loudSet, 1) + " dB: the mix plays at " + juce::String (inL, 1)
                                      + " LUFS; " + ti.name + " wants " + juce::String (ti.lufs, 0) + ".");
            if (p (ceiling) > ti.maxTruePeak)
                add ("ceiling", ti.maxTruePeak, "Ceiling " + juce::String (ti.maxTruePeak, 1) + " dB: " + ti.name + " asks for peaks at or below that.");
        }
        assistantNote = {};
    }

    //==========================================================================
    // Reference loading.

    struct RefData
    {
        juce::AudioBuffer<float> audio;
        float lufs = -70.0f;
        std::array<float, TonalBalance::numBands> balance {};
        juce::String name, path;
    };

    void startLoad (const juce::File& file)
    {
        if (loaderPool == nullptr)
            return;
        refStatus = "Loading " + file.getFileName() + "...";
        loadedRefPath = file.getFullPathName();
        const double rate = sr;
        loaderPool->addJob ([this, file, rate]
        {
            auto result = decodeReference (file, rate);
            std::lock_guard<std::mutex> lock (pendingMutex);
            pendingRef = std::move (result.first);
            pendingError = result.second;
            pendingReady = true;
        });
    }

    static std::pair<std::unique_ptr<RefData>, juce::String> decodeReference (const juce::File& file, double rate)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr)
            return { nullptr, "Can't read " + file.getFileName() };
        // Up to 4 minutes is plenty to compare against, and keeps memory in check.
        const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 240.0));
        if (len < (int) (reader->sampleRate * 2.0))
            return { nullptr, file.getFileName() + " is too short" };
        juce::AudioBuffer<float> raw (2, len);
        reader->read (&raw, 0, len, 0, true, true);
        auto data = std::make_unique<RefData>();
        data->name = file.getFileName();
        data->path = file.getFullPathName();
        if (std::abs (reader->sampleRate - rate) > 1.0)
        {
            const double ratio = reader->sampleRate / rate;
            const int outLen = (int) ((double) len / ratio) - 4;
            data->audio.setSize (2, outLen);
            for (int ch = 0; ch < 2; ++ch)
            {
                juce::LagrangeInterpolator interp;
                interp.process (ratio, raw.getReadPointer (ch), data->audio.getWritePointer (ch), outLen);
            }
        }
        else
            data->audio = std::move (raw);

        dsp::LoudnessMeter meter;
        meter.prepare (rate);
        meter.process (data->audio, data->audio.getNumSamples());
        data->lufs = meter.integrated;

        maisteri::BandAnalyser an;
        an.prepare (rate);
        maisteri::BandAnalyser::Bands sum {}, power {};
        std::vector<float> mono ((size_t) maisteri::BandAnalyser::size);
        int frames = 0;
        for (int pos = 0; pos + maisteri::BandAnalyser::size <= data->audio.getNumSamples(); pos += maisteri::BandAnalyser::size / 2)
        {
            for (int i = 0; i < maisteri::BandAnalyser::size; ++i)
                mono[(size_t) i] = 0.5f * (data->audio.getSample (0, pos + i) + data->audio.getSample (1, pos + i));
            const float ms = an.analyse (mono.data(), power);
            if (ms < 1.0e-7f)
                continue;
            for (size_t k = 0; k < sum.size(); ++k)
                sum[k] += power[k] / ms;
            ++frames;
        }
        if (frames > 0)
            maisteri::BandAnalyser::toRelativeDb (sum, data->balance);
        return { std::move (data), juce::String() };
    }

    void pickUpLoadedReference (juce::AudioProcessorValueTreeState& state)
    {
        // A session or preset may name a reference: load it if it isn't the one we have.
        const auto wanted = state.state.getProperty (referenceProperty).toString();
        if (wanted != loadedRefPath && loaderPool != nullptr)
        {
            if (wanted.isEmpty())
            {
                retireActiveReference();
                loadedRefPath.clear();
                refStatus = {};
            }
            else if (juce::File::isAbsolutePath (wanted) && juce::File (wanted).existsAsFile())
                startLoad (juce::File (wanted));
            else
            {
                loadedRefPath = wanted;
                refStatus = "Reference not found: " + juce::File (wanted).getFileName();
            }
        }

        std::unique_ptr<RefData> ready;
        juce::String error;
        {
            std::lock_guard<std::mutex> lock (pendingMutex);
            if (! pendingReady)
                return;
            pendingReady = false;
            ready = std::move (pendingRef);
            error = pendingError;
        }
        if (ready == nullptr)
        {
            refStatus = error;
            return;
        }
        if (ready->path != loadedRefPath)
            return; // a newer load was started meanwhile
        refStatus = ready->name + " (" + juce::String (ready->lufs, 1) + " LUFS)";
        retireActiveReference();
        refs.push_back (std::move (ready));
        activeRef.store (refs.back().get());
    }

    void retireActiveReference()
    {
        auto* old = activeRef.exchange (nullptr);
        for (auto it = refs.begin(); it != refs.end(); ++it)
            if (it->get() == old)
            {
                graveyard.push_back (std::move (*it));
                refs.erase (it);
                graveTicks = 0;
                break;
            }
    }

    void stopLoader()
    {
        if (loaderPool != nullptr)
        {
            loaderPool->removeAllJobs (true, 10000);
            loaderPool.reset();
        }
    }

    //==========================================================================
    double sr = 44100.0;
    int maxBlock = 512;

    dsp::OnePole dcBlock;
    dsp::CutFilter subHp;
    std::array<dsp::Svf, 7> eqMid, eqSide;
    juce::AudioBuffer<float> msBuffer;
    std::unique_ptr<juce::dsp::Convolution> convolution;
    int linTaps = 2047;
    std::mutex kernelMutex;
    std::vector<float> kernelSignature;
    bool wasLinear = false;
    int sinceKernelCheck = 0;
    std::array<DynBand, 2> dyn;

    dsp::Compressor glueComp;
    dsp::Svf glueScHp;
    std::array<dsp::Compressor, 3> bandComp;
    juce::dsp::LinkwitzRileyFilter<float> split1, split2, splitAp;
    float lastXl = -1.0f, lastXh = -1.0f;
    float grGlue = 0.0f;

    dsp::Adaa<dsp::shapers::Tanh> warm;
    dsp::OnePole warmLp, warmHp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    juce::dsp::LinkwitzRileyFilter<float> monoAp, monoHp;
    float lastMono = -1.0f;
    dsp::Svf sideLo, sideHi;

    dsp::Limiter limiter;
    float lastLoudness = -1.0f; // below 0 after a reset
    dsp::Noise noise;
    std::array<float, 2> ditherErr {};

    // Meters.
    dsp::LoudnessMeter loud, inLoud;
    std::array<dsp::TruePeakDetector, 2> tpOut;
    float corrLR = 0, corrLL = 0, corrRR = 0;
    std::array<int, 800> lraHist {};
    int lraCount = 0, lraSteps = 0, lraSamples = 0;
    long silentSamples = 0;
    std::atomic<float> grNow { 0.0f }, momentaryLufs { -70.0f }, shortTerm { -70.0f }, integrated { -70.0f },
        lra { 0.0f }, tpMax { -100.0f }, correlation { 0.0f };
    std::atomic<bool> lraValid { false }, meterReset { false };

    // Monitoring.
    juce::AudioBuffer<float> inDelay;
    int inDelayPos = 0;
    float compareGainDb = 0.0f;
    int monitorSource = 0;
    int refPos = 0;
    std::atomic<RefData*> activeRef { nullptr };
    std::vector<std::unique_ptr<RefData>> refs, graveyard;
    int graveTicks = 0;
    std::unique_ptr<juce::ThreadPool> loaderPool;
    std::mutex pendingMutex;
    std::unique_ptr<RefData> pendingRef;
    juce::String pendingError;
    bool pendingReady = false;
    juce::String loadedRefPath, refStatus;
    juce::AudioProcessorValueTreeState* stateRef = nullptr;

    // Analysis.
    maisteri::SampleRing outRing, inMidRing;
    maisteri::BandAnalyser analyser;
    std::vector<float> frame;
    maisteri::BandAnalyser::Bands masterAvg {};
    int masterAvgFrames = 0;
    mutable std::mutex tonalMutex;
    TonalBalance tonal;

    struct Accum { double mid2 = 0, side2 = 0, midLow2 = 0, sideLow2 = 0, peak = 0; long samples = 0; };
    Accum acc;
    dsp::OnePole lowSplit;
    std::atomic<float> snapSide { -100 }, snapSideLow { -100 }, snapCrest { 0 }, snapLufs { -70 }, snapSeconds { 0 };
    std::atomic<bool> analysisReset { false };
    std::atomic<float> inputPeak { 0.0f };

    // Assistant.
    bool wasOn = false, listening = false, trimming = false;
    int trimTicks = 0, trimPasses = 0;
    int activeTicks = 0, silentTicks = 0, listenFrames = 0;
    maisteri::BandAnalyser::Bands inAvg {};
    std::vector<float> harsh, mud;
    std::vector<Suggestion> suggestions;
    int suggestionRevision = 0;
    juce::String assistantNote;
};

} // namespace afax
