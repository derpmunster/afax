#include "Sound.h"
#include "Tempo.h"
#include <array>
#include <utility>

namespace poljin::app {

static constexpr const char *kDevices = "audioSetup", *kOnFor = "soundOnFor", *kTempo = "tempo";
static constexpr int kBuffer = 128; ///< 2.7 ms at 48 kHz, which every computer of today can play

void Devices::createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& list)
{
   #if JUCE_WINDOWS
    using Mode = juce::WASAPIDeviceMode;
    for (const auto mode : { Mode::sharedLowLatency, Mode::shared, Mode::exclusive })
        if (auto* type = juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (mode)) list.add (type);
   #else
    AudioDeviceManager::createAudioDeviceTypes (list);
   #endif
}

void route (const float* const* in, int numIn, float* left, float* right, int n) noexcept
{
    using V = juce::FloatVectorOperations;
    const float* l = numIn > 0 ? in[0] : nullptr;
    const float* r = numIn > 1 ? in[1] : l;
    if (l != nullptr) V::copy (left, l, n); else V::clear (left, n);
    if (r != nullptr) V::copy (right, r, n); else V::clear (right, n);
}

void deliver (const float* left, const float* right, float* const* out, int numOut, int n, float from, float to) noexcept
{
    const float step = n > 0 ? (to - from) / static_cast<float> (n) : 0.0f;
    for (int c = 0; c < numOut; ++c)
    {
        if (out[c] == nullptr) continue;
        for (int i = 0; i < n; ++i)
        {
            const float x = c > 1 ? 0.0f : numOut == 1 ? 0.5f * (left[i] + right[i]) : c == 0 ? left[i] : right[i];
            out[c][i] = x * (from + step * static_cast<float> (i + 1));
        }
    }
}

bool looksLikeMicrophone (const juce::String& name)
{
    for (const auto* word : { "microphone", "built-in", "webcam", "camera", "internal", "headset", "airpods" })
        if (name.containsIgnoreCase (word)) return true;
    return name.containsWholeWordIgnoreCase ("mic");
}

//==============================================================================
Sound::Sound (juce::AudioProcessor& p, juce::PropertySet& kept, std::unique_ptr<juce::AudioDeviceManager> devices)
    : processor_ (p), kept_ (kept), devices_ (std::move (devices)), onFor_ (kept.getValue (kOnFor)), tempo_ (Tempo::sane (kept.getDoubleValue (kTempo)))
{
    processor_.setPlayHead (this);
    processor_.disableNonMainBuses();
    devices_->addAudioCallback (this);
    open();
    devices_->addChangeListener (this);
}

Sound::~Sound()
{
    devices_->removeChangeListener (this);
    devices_->removeAudioCallback (this);
    devices_->closeAudioDevice();
    processor_.setPlayHead (nullptr);
}

void Sound::setTempo (double bpm)
{
    bpm = Tempo::sane (bpm);
    if (juce::exactlyEqual (tempo_.exchange (bpm), bpm)) return;
    kept_.setValue (kTempo, bpm);
}

juce::Optional<juce::AudioPlayHead::PositionInfo> Sound::getPosition() const
{
    PositionInfo now;
    now.setBpm (tempo());
    return now;
}

/** What was chosen last or, if that isn't there, what the computer itself uses. */
void Sound::open()
{
    const auto saved = kept_.getXmlValue (kDevices);
    devices_->initialise (1, 2, saved.get(), true);
    if (device() == nullptr) openSomething();
    const auto s = setup();
    if (saved == nullptr || s.inputDeviceName != saved->getStringAttribute ("audioInputDeviceName") || s.outputDeviceName != saved->getStringAttribute ("audioOutputDeviceName"))
        smallBuffer(); // nobody has chosen one for these
    present_ = present();
}

/** The first way to the devices that works. Never one that silences other programs without being asked. */
void Sound::openSomething()
{
    for (auto* type : devices_->getAvailableDeviceTypes())
        if (device() == nullptr && ! type->getTypeName().contains ("Exclusive") && type->getTypeName() != devices_->getCurrentAudioDeviceType())
            devices_->setCurrentAudioDeviceType (type->getTypeName(), false);
}

void Sound::smallBuffer()
{
    auto* d = device();
    if (d == nullptr) return;
    int best = d->getCurrentBufferSizeSamples();
    for (const int size : d->getAvailableBufferSizes())
        if (size >= kBuffer && size < best) best = size;
    if (best == d->getCurrentBufferSizeSamples()) return;
    auto s = setup();
    s.bufferSize = best;
    if (devices_->setAudioDeviceSetup (s, false).isEmpty()) return;
    s.bufferSize = 0;
    devices_->setAudioDeviceSetup (s, false);
}

/** In the words of juce::AudioDeviceManager, which reads it. */
void Sound::keep()
{
    if (device() == nullptr) return;
    const auto s = setup();
    juce::XmlElement xml ("DEVICESETUP");
    xml.setAttribute ("deviceType", devices_->getCurrentAudioDeviceType());
    xml.setAttribute ("audioOutputDeviceName", s.outputDeviceName);
    xml.setAttribute ("audioInputDeviceName", s.inputDeviceName);
    xml.setAttribute ("audioDeviceRate", s.sampleRate);
    xml.setAttribute ("audioDeviceBufferSize", s.bufferSize);
    if (! s.inputChannels.isZero()) xml.setAttribute ("audioDeviceInChans", s.inputChannels.toString (2));
    if (! s.outputChannels.isZero()) xml.setAttribute ("audioDeviceOutChans", s.outputChannels.toString (2));
    kept_.setValue (kDevices, &xml);
}

juce::String Sound::pair() const
{
    const auto s = setup();
    return s.inputDeviceName + "\n" + s.outputDeviceName;
}

juce::String Sound::present() const
{
    juce::StringArray all;
    for (auto* type : devices_->getAvailableDeviceTypes())
        for (const bool input : { true, false })
            for (const auto& name : type->getDeviceNames (input)) all.add (type->getTypeName() + (input ? " < " : " > ") + name);
    return all.joinIntoString ("\n");
}

void Sound::setOn (bool on)
{
    if (on && device() == nullptr) return;
    {
        const juce::ScopedLock l (lock_);
        onFor_ = on ? pair() : juce::String();
    }
    kept_.setValue (kOnFor, onFor_);
    if (on) keep();
    on_ = on;
}

juce::String Sound::change (const std::function<void (Setup&)>& f)
{
    const auto before = setup();
    auto s = before;
    f (s);
    const auto wrong = devices_->setAudioDeviceSetup (s, true);
    if (wrong.isEmpty() && device() != nullptr) { keep(); return {}; }
    if (before.inputDeviceName.isNotEmpty() || before.outputDeviceName.isNotEmpty()) devices_->setAudioDeviceSetup (before, true);
    return wrong.isNotEmpty() ? wrong : juce::String ("This device can't be opened");
}

juce::String Sound::changeType (const juce::String& name)
{
    const auto before = devices_->getCurrentAudioDeviceType();
    if (name == before) return {};
    devices_->setCurrentAudioDeviceType (name, true);
    if (device() != nullptr) { smallBuffer(); keep(); return {}; }
    devices_->setCurrentAudioDeviceType (before, true);
    return "This way to the devices doesn't work here";
}

double Sound::delayMs() const
{
    auto* d = device();
    if (d == nullptr || d->getCurrentSampleRate() <= 0) return 0;
    return 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples() + processor_.getLatencySamples()) / d->getCurrentSampleRate();
}

juce::String Sound::trouble() const
{
    const juce::ScopedLock l (lock_);
    return trouble_;
}

/** A device has come or gone. JUCE goes over to another one when the one that plays is gone, but it doesn't come back by itself. */
void Sound::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto now = present();
    if (now == std::exchange (present_, now)) return;
    const auto saved = kept_.getXmlValue (kDevices);
    if (device() == nullptr) { open(); return; }
    if (saved == nullptr || saved->getStringAttribute ("deviceType") != devices_->getCurrentAudioDeviceType()) return;
    const auto s = setup();
    const auto in = saved->getStringAttribute ("audioInputDeviceName"), out = saved->getStringAttribute ("audioOutputDeviceName");
    if (s.inputDeviceName == in && s.outputDeviceName == out) return;
    const auto* type = devices_->getCurrentDeviceTypeObject();
    if ((in.isEmpty() || type->getDeviceNames (true).contains (in)) && (out.isEmpty() || type->getDeviceNames (false).contains (out))) open();
}

//==============================================================================
/** Before the first sound of a device, so one that wasn't agreed to is never heard, not even for a moment. */
void Sound::audioDeviceAboutToStart (juce::AudioIODevice* d)
{
    const auto now = pair();
    {
        const juce::ScopedLock l (lock_);
        on_ = onFor_.isNotEmpty() && onFor_ == now;
        trouble_.clear();
    }
    const double rate = d->getCurrentSampleRate();
    const int block = juce::jmax (1, d->getCurrentBufferSizeSamples());
    gain_ = 0;
    step_ = static_cast<float> (1 / juce::jmax (1.0, 0.03 * rate));
    audio_.setSize (2, block);
    processor_.setRateAndBufferSizeDetails (rate, block);
    processor_.prepareToPlay (rate, block);
}

void Sound::audioDeviceStopped()
{
    processor_.releaseResources();
    peak_ = 0;
}

void Sound::audioDeviceError (const juce::String& what)
{
    const juce::ScopedLock l (lock_);
    trouble_ = what;
}

void Sound::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    const int most = audio_.getNumSamples();
    std::array<const float*, 2> ins {};
    std::array<float*, 64> outs {};
    numIn = juce::jmin (numIn, 2);
    // More outputs than that are not opened by anything here; they are silent all the same.
    for (int c = 64; c < numOut; ++c) if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], numSamples);
    numOut = juce::jmin (numOut, 64);
    for (int done = 0; done < numSamples;)
    {
        const int n = juce::jmin (most, numSamples - done);
        for (int c = 0; c < numIn; ++c) ins[static_cast<std::size_t> (c)] = in[c] != nullptr ? in[c] + done : nullptr;
        for (int c = 0; c < numOut; ++c) outs[static_cast<std::size_t> (c)] = out[c] != nullptr ? out[c] + done : nullptr;
        juce::AudioBuffer<float> part (audio_.getArrayOfWritePointers(), 2, n);
        route (ins.data(), numIn, part.getWritePointer (0), part.getWritePointer (1), n);
        const float loudest = part.getMagnitude (0, n);
        if (loudest > peak_.load()) peak_ = loudest;
        {
            const juce::ScopedLock l (processor_.getCallbackLock());
            if (processor_.isSuspended()) part.clear();
            else processor_.processBlock (part, noMidi_);
        }
        const float reach = step_ * static_cast<float> (n), to = juce::jlimit (0.0f, 1.0f, on_.load() ? gain_ + reach : gain_ - reach);
        deliver (part.getReadPointer (0), part.getReadPointer (1), outs.data(), numOut, n, gain_, to);
        gain_ = to;
        done += n;
    }
}

} // namespace poljin::app
