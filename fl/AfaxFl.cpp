// Native FL Studio version of the plugin: a thin adapter between the FL SDK and AfaxProcessor.
// The engine, editor, presets and saved state are exactly those of the VST3.
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include "fp_plugclass.h"

#include "FlParamOrder.h"
#include "PluginProcessor.h"

#include <cstring>

namespace
{

constexpr int flScale = 65536; // FL's integer parameter range (FromMIDI_Max)
constexpr std::int32_t maxStateBytes = 16 << 20;

/** FL's text calls take plain 8-bit strings, so Finnish letters lose their dots here. */
juce::String toAscii (const juce::String& s)
{
    juce::String out;
    for (auto c : s)
    {
        switch ((int) c)
        {
            case 0xe4: case 0xe5: out << 'a'; break;
            case 0xc4: case 0xc5: out << 'A'; break;
            case 0xf6: out << 'o'; break;
            case 0xd6: out << 'O'; break;
            case 0x221e: out << "inf"; break;
            default: if (c < 128) out << c; break;
        }
    }
    return out;
}

class AfaxFl final : public TFruityPlug,
                     private juce::AudioProcessorListener,
                     private juce::AudioPlayHead,
                     private juce::AsyncUpdater,
                     private juce::ComponentListener,
                     private juce::AudioProcessorEditorHostContext
{
public:
    AfaxFl (TFruityPlugHost* h, TPluginTag tag) : fl (h)
    {
        params = afax::flParameterOrder (processor);
        flIndexOf.resize (params.size());
        for (size_t i = 0; i < params.size(); ++i)
            flIndexOf[(size_t) params[i]->getParameterIndex()] = (int) i;
        changed = std::vector<std::atomic<bool>> (params.size());

        // The info block is shared by all instances and must outlive them.
        static TFruityPlugInfo info {};
        static char name[] = "AfAX";
        info.SDKVersion = CurrentSDKVersion;
        info.LongName = info.ShortName = name;
        // Smart disable would cut delay and reverb tails once the input goes silent.
        info.Flags = FPF_Type_Effect | FPF_CantSmartDisable;
        info.NumParams = (int) params.size();

        HostTag = tag;
        Info = &info;

        processor.enableAllBuses(); // main + sidechain
        processor.setPlayHead (this);
        processor.addListener (this);
        processor.getLastWindowSize().setFile (afax::LastWindowSize::sharedFile());
        prepare();

        tell (FHD_SetThreadSafe, 0, 1); // instances share nothing, so FL may render them in parallel
    }

    ~AfaxFl() override
    {
        closeEditor();
        cancelPendingUpdate();
        processor.removeListener (this);
        processor.setPlayHead (nullptr);
    }

    //==============================================================================
    // Calls from FL
    intptr_t _stdcall Dispatcher (intptr_t id, intptr_t index, intptr_t value) override
    {
        switch (id)
        {
            case FPD_ShowEditor:
                if (value != 0) openEditor ((void*) value); else closeEditor();
                break;

            case FPD_SetSampleRate:
                if (value > 0 && (double) value != sampleRate) { sampleRate = (double) value; prepare(); }
                break;

            case FPD_SetBlockSize:
                if (value > 0 && (int) value != blockSize) { blockSize = (int) value; prepare(); }
                break;

            case FPD_ProcessMode:
                processor.setNonRealtime ((value & PM_IsRendering) != 0);
                break;

            case FPD_Flush:
            {
                const juce::ScopedLock lock (processor.getCallbackLock());
                processor.getStack().flush();
                break;
            }

            case FPD_SetTimeSig:
                if (const auto* sig = (const TTimeSigInfo*) value; sig != nullptr && sig->StepsPerBar > 0 && sig->StepsPerBeat > 0)
                {
                    stepsPerBar = sig->StepsPerBar;
                    stepsPerBeat = sig->StepsPerBeat;
                }
                break;

            case FPD_SetPlaying:
                playing = value != 0;
                break;

            case FPD_GetParamInfo:
                if (auto* p = param (index))
                    return (p->isDiscrete() ? PI_CantInterpolate : 0)
                         | (std::abs (p->getDefaultValue() - 0.5f) < 1.0e-4f ? PI_Centered : 0);
                break;

            default: break;
        }
        return 0;
    }

    void _stdcall Idle_Public() override {}

    void _stdcall SaveRestoreState (IStream* stream, BOOL save) override
    {
        if (save)
        {
            juce::MemoryBlock data;
            processor.getStateInformation (data);
            const auto size = (std::int32_t) data.getSize();
            ULONG done = 0;
            stream->Write (&size, sizeof (size), &done);
            stream->Write (data.getData(), (ULONG) size, &done);
            return;
        }

        std::int32_t size = 0;
        if (! readAll (stream, &size, sizeof (size)) || size <= 0 || size > maxStateBytes)
            return;
        juce::MemoryBlock data ((size_t) size);
        if (! readAll (stream, data.getData(), (ULONG) size))
            return;
        const juce::ScopedValueSetter<bool> guard (fromHost, true);
        processor.setStateInformation (data.getData(), size);
    }

    void _stdcall GetName (int section, int index, int value, char* name) override
    {
        if (name == nullptr)
            return;
        name[0] = 0;
        if (auto* p = param (index))
        {
            if (section == FPN_Param)
                copyText (toAscii (p->getName (100)), name);
            else if (section == FPN_ParamValue)
                copyText (toAscii (textFor (*p, (float) value / (float) flScale)), name);
        }
    }

    int _stdcall ProcessEvent (int id, int value, int) override
    {
        if (id == FPE_Tempo)
        {
            float t = 0.0f;
            std::memcpy (&t, &value, sizeof (t));
            if (t > 0.0f)
                bpm = t;
        }
        return 0;
    }

    int _stdcall ProcessParam (int index, int value, int flags) override
    {
        auto* p = param (index);
        if (p == nullptr)
            return 0;

        if ((flags & REC_UpdateValue) != 0)
        {
            const juce::ScopedValueSetter<bool> guard (fromHost, true); // don't echo it back to FL
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) value / (float) flScale));
        }
        else if ((flags & REC_GetValue) != 0)
        {
            value = toFl (*p);
        }

        if ((flags & REC_ShowHint) != 0)
            hint (*p);
        return value;
    }

    void _stdcall Eff_Render (PWAV32FS source, PWAV32FS dest, int length) override
    {
        const auto* in = reinterpret_cast<const float*> (source);
        auto* out = reinterpret_cast<float*> (dest);

        TIOBuffer key {};
        fl->GetInBuffer (HostTag, 1, &key); // the first mixer track sidechained to ours
        const auto* sc = (key.Flags & IO_Filled) != 0 ? static_cast<const float*> (key.Buffer) : nullptr;

        const juce::ScopedLock lock (processor.getCallbackLock());
        TFPTime time { -1.0, 0.0 }; // left alone when FL has no answer
        tell (FHD_GetMixingTime, 0, (intptr_t) &time); // 0: in beats
        const double beatsPerSample = bpm.load() / (60.0 * juce::jmax (1.0, processor.getSampleRate()));
        const int capacity = scratch.getNumSamples();
        for (int pos = 0; pos < length; pos += capacity)
        {
            const int n = juce::jmin (capacity, length - pos);
            juce::AudioBuffer<float> block (scratch.getArrayOfWritePointers(), scratch.getNumChannels(), n);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* main = block.getWritePointer (ch);
                auto* side = block.getWritePointer (2 + ch);
                for (int i = 0; i < n; ++i)
                {
                    main[i] = in[2 * (pos + i) + ch];
                    side[i] = sc != nullptr ? sc[2 * (pos + i) + ch] : 0.0f;
                }
            }

            songBeats = time.t < 0.0 ? -1.0 : time.t + pos * beatsPerSample;
            processor.processBlock (block, midi);

            for (int ch = 0; ch < 2; ++ch)
            {
                const auto* main = block.getReadPointer (ch);
                for (int i = 0; i < n; ++i)
                    out[2 * (pos + i) + ch] = main[i];
            }
        }
    }

    // Generator, voice and MIDI calls: not used by an effect.
    void _stdcall Gen_Render (PWAV32FS, int&) override {}
    TVoiceHandle _stdcall TriggerVoice (PVoiceParams, intptr_t) override { return FVH_Null; }
    void _stdcall Voice_Release (TVoiceHandle) override {}
    void _stdcall Voice_Kill (TVoiceHandle) override {}
    int _stdcall Voice_ProcessEvent (TVoiceHandle, int, int, int) override { return 0; }
    int _stdcall Voice_Render (TVoiceHandle, PWAV32FS, int&) override { return FVR_NoMoreData; }
    void _stdcall NewTick() override {}
    void _stdcall MIDITick() override {}
    void _stdcall MIDIIn (int&) override {}
    void _stdcall MsgIn (intptr_t) override {}
    int _stdcall OutputVoice_ProcessEvent (TOutVoiceHandle, int, int, int) override { return 0; }
    void _stdcall OutputVoice_Kill (TVoiceHandle) override {}

private:
    //==============================================================================
    // Changes made in our window, reported to FL on its own (message) thread
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override
    {
        if (fromHost)
            return;
        const auto i = flIndexOf[(size_t) index];
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            reportChange (i);
            return;
        }
        changed[(size_t) i] = true;
        triggerAsyncUpdate();
    }

    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.parameterInfoChanged) // a Stack Control has taken another control's name
            namesChanged = true;
        if (details.latencyChanged || details.parameterInfoChanged)
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override
    {
        for (size_t i = 0; i < changed.size(); ++i)
            if (changed[i].exchange (false))
                reportChange ((int) i);
        if (namesChanged.exchange (false))
            tell (FHD_NamesChanged, 0, FPN_Param);

        const int latency = processor.getLatencySamples();
        if (latency != reportedLatency)
        {
            reportedLatency = latency;
            tell (FHD_SetLatency, 0, latency);
        }
    }

    void reportChange (int i)
    {
        auto& p = *params[(size_t) i];
        fl->OnParamChanged (HostTag, i, toFl (p));
        hint (p);
    }

    void hint (juce::AudioProcessorParameter& p)
    {
        char text[256];
        copyText (toAscii (p.getName (100) + ": " + textFor (p, p.getValue())), text);
        fl->OnHint (HostTag, text);
    }

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm ((double) bpm.load());
        info.setIsPlaying (playing.load());
        if (songBeats >= 0.0)
            info.setPpqPosition (songBeats);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { stepsPerBar.load(), 4 * stepsPerBeat.load() }); // FL counts in steps
        return info;
    }

    //==============================================================================
    // FL's own right-click entries (automation clip, link to controller, ...)
    struct FlMenu final : juce::HostProvidedContextMenu
    {
        FlMenu (const AfaxFl& o, int p) : owner (o), index (p) {}

        juce::PopupMenu getEquivalentPopupMenu() const override
        {
            juce::PopupMenu menu;
            for (int n = 0; n < 100; ++n)
            {
                const auto* e = (const TParamMenuEntry*) owner.tell (FHD_GetParamMenuEntry, index, n);
                if (e == nullptr || e->Name == nullptr)
                    break;
                const auto text = juce::String (e->Name);
                if (text == "-")
                    menu.addSeparator();
                else
                    menu.addItem (text, (e->Flags & FHP_Disabled) == 0, (e->Flags & FHP_Checked) != 0,
                                  [o = &owner, i = index, n] { o->tell (FHD_ParamMenu, i, n); });
            }
            return menu;
        }

        void showNativeMenu (juce::Point<int>) const override
        {
            if (owner.editor != nullptr) // the menu goes away with the window, and so never outlives us
                getEquivalentPopupMenu().showMenuAsync (juce::PopupMenu::Options().withMousePosition()
                                                            .withDeletionCheck (*owner.editor));
        }

        const AfaxFl& owner;
        int index;
    };

    std::unique_ptr<juce::HostProvidedContextMenu> getContextMenuForParameter (const juce::AudioProcessorParameter* p) const override
    {
        return p != nullptr ? std::make_unique<FlMenu> (*this, flIndexOf[(size_t) p->getParameterIndex()]) : nullptr;
    }

    //==============================================================================
    void openEditor (void* parent)
    {
        closeEditor();
        editor.reset (processor.createEditorAndMakeActive());
        if (editor == nullptr)
            return;
        editor->setHostContext (this);
        editor->setTopLeftPosition (0, 0);
        editor->setOpaque (true); // a see-through window would show nothing inside FL's
        editor->addToDesktop (0, parent);
        editor->setVisible (true);
        EditorHandle = (HWND) editor->getWindowHandle();
        editor->addComponentListener (this);
    }

    void closeEditor()
    {
        if (editor != nullptr)
        {
            juce::PopupMenu::dismissAllActiveMenus();
            editor->removeComponentListener (this);
            processor.editorBeingDeleted (editor.get()); // or JUCE refuses to make the next one
            editor.reset();
        }
        EditorHandle = nullptr;
    }

    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized)
            tell (FHD_EditorResized, 0, 0);
    }

    //==============================================================================
    void prepare()
    {
        const juce::ScopedLock lock (processor.getCallbackLock());
        scratch.setSize (4, blockSize);
        processor.setRateAndBufferSizeDetails (sampleRate, blockSize);
        processor.prepareToPlay (sampleRate, blockSize);
    }

    intptr_t tell (intptr_t id, intptr_t index, intptr_t value) const { return fl->Dispatcher (HostTag, id, index, value); }

    juce::AudioProcessorParameter* param (intptr_t i) const
    {
        return i >= 0 && i < (intptr_t) params.size() ? params[(size_t) i] : nullptr;
    }

    static int toFl (const juce::AudioProcessorParameter& p) { return juce::roundToInt (p.getValue() * (float) flScale); }

    static juce::String textFor (const juce::AudioProcessorParameter& p, float value)
    {
        return p.getText (juce::jlimit (0.0f, 1.0f, value), 64);
    }

    static void copyText (const juce::String& s, char* dest) { s.copyToUTF8 (dest, 256); }

    static bool readAll (IStream* stream, void* dest, ULONG size)
    {
        auto* d = static_cast<char*> (dest);
        while (size > 0)
        {
            ULONG n = 0;
            if (FAILED (stream->Read (d, size, &n)) || n == 0)
                return false;
            d += n;
            size -= n;
        }
        return true;
    }

    juce::ScopedJuceInitialiser_GUI juceInit; // first: everything below needs JUCE running
    TFruityPlugHost* fl;
    afax::AfaxProcessor processor;

    std::vector<juce::AudioProcessorParameter*> params; // in FL order
    std::vector<int> flIndexOf;                         // JUCE parameter index -> FL index
    std::vector<std::atomic<bool>> changed;             // set off the message thread, reported on it
    std::atomic<bool> namesChanged { false };
    static thread_local bool fromHost;                  // FL is the source of the current change

    double sampleRate = 44100.0;
    int blockSize = 1024;
    juce::AudioBuffer<float> scratch; // main L/R, sidechain L/R
    juce::MidiBuffer midi;
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> playing { false };
    std::atomic<int> stepsPerBar { 16 }, stepsPerBeat { 4 };
    double songBeats = -1.0; // where the block being processed starts; audio thread only
    int reportedLatency = 0;

    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

thread_local bool AfaxFl::fromHost = false;

} // namespace

extern "C" __declspec (dllexport) TFruityPlug* _stdcall CreatePlugInstance (TFruityPlugHost* host, TPluginTag tag)
{
    return new AfaxFl (host, tag);
}

BOOL WINAPI DllMain (HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        juce::Process::setCurrentModuleInstanceHandle (instance);
    return TRUE;
}
