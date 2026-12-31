// The app of its own, with audio devices that are made up here: none is needed on the machine that runs this.
#include "../AllocationCounter.h"
#include "../Test.h"
#include "app/View.h"
#include "plugin/PluginProcessor.h"
#include "plugin/StateText.h"
#include <cmath>

using namespace poljin;

namespace {

/** What is plugged in. Two inputs and four outputs on the interface, one input on the laptop. */
struct Desk
{
    juce::StringArray ins { "Laptop Microphone", "Red Interface" }, outs { "Laptop Speakers", "Red Interface" };
    bool broken = false; ///< "Red Interface" is there and doesn't open
    juce::AudioIODevice* playing = nullptr;
};

class Device final : public juce::AudioIODevice
{
public:
    Device (Desk& d, const juce::String& out, const juce::String& in) : AudioIODevice (out + " + " + in, "Test"), desk_ (d), out_ (out), in_ (in) {}
    ~Device() override { close(); }
    juce::StringArray getOutputChannelNames() override { return out_.isEmpty() ? juce::StringArray() : out_.contains ("Red") ? juce::StringArray { "1", "2", "Phones L", "Phones R" } : juce::StringArray { "Left", "Right" }; }
    juce::StringArray getInputChannelNames() override { return in_.isEmpty() ? juce::StringArray() : in_.contains ("Red") ? juce::StringArray { "Input 1", "Input 2" } : juce::StringArray { "Built-in" }; }
    juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0, 96000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 32, 64, 128, 256, 512 }; }
    int getDefaultBufferSize() override { return 512; }
    juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double rate, int block) override
    {
        close();
        if (desk_.broken && (in_ + out_).contains ("Red")) return error_ = "It doesn't open";
        inputs_ = in; outputs_ = out; rate_ = rate; block_ = block; open_ = true;
        inputs_.setRange (getInputChannelNames().size(), 64, false);
        outputs_.setRange (getOutputChannelNames().size(), 64, false);
        return {};
    }
    void close() override { stop(); open_ = false; }
    bool isOpen() override { return open_; }
    void start (juce::AudioIODeviceCallback* c) override
    {
        stop();
        if (c != nullptr) c->audioDeviceAboutToStart (this);
        callback_ = c;
        desk_.playing = this;
    }
    void stop() override
    {
        if (desk_.playing == this) desk_.playing = nullptr;
        if (auto* c = std::exchange (callback_, nullptr)) c->audioDeviceStopped();
    }
    bool isPlaying() override { return callback_ != nullptr; }
    juce::String getLastError() override { return error_; }
    int getCurrentBufferSizeSamples() override { return block_; }
    double getCurrentSampleRate() override { return rate_; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outputs_; }
    juce::BigInteger getActiveInputChannels() const override { return inputs_; }
    int getOutputLatencyInSamples() override { return block_ + 40; }
    int getInputLatencyInSamples() override { return block_ + 40; }

    /** Plays `x` into the jack with that number, from 0, and gives what leaves every output that is open. */
    std::vector<std::vector<float>> play (const std::vector<float>& x, int jack)
    {
        const int ins = inputs_.countNumberOfSetBits(), outs = outputs_.countNumberOfSetBits();
        std::vector<std::vector<float>> all (static_cast<std::size_t> (outs), x);
        const std::vector<float> none (x.size());
        for (std::size_t at = 0; at < x.size(); at += static_cast<std::size_t> (block_))
        {
            const int n = juce::jmin (block_, static_cast<int> (x.size() - at));
            std::vector<const float*> in;
            std::vector<float*> out;
            for (int c = 0; c < 64; ++c) if (inputs_[c]) in.push_back ((c == jack ? x : none).data() + at);
            for (auto& o : all) out.push_back (o.data() + at);
            const AllocationCounter counter;
            callback_->audioDeviceIOCallbackWithContext (in.data(), ins, out.data(), outs, n, {});
            allocations += counter.count();
        }
        return all;
    }
    int allocations = 0;

private:
    Desk& desk_;
    const juce::String out_, in_;
    juce::String error_;
    juce::BigInteger inputs_, outputs_;
    double rate_ = 48000;
    int block_ = 512;
    bool open_ = false;
    juce::AudioIODeviceCallback* callback_ = nullptr;
};

class Type final : public juce::AudioIODeviceType
{
public:
    explicit Type (Desk& d) : AudioIODeviceType ("Test"), desk_ (d) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool input) const override { return input ? desk_.ins : desk_.outs; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice*, bool) const override { return 0; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String& in) override { return new Device (desk_, out, in); }
    void changed() { callDeviceChangeListeners(); }

private:
    Desk& desk_;
};

class TestDevices final : public juce::AudioDeviceManager
{
public:
    explicit TestDevices (Desk& d) : desk_ (d) {}
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& list) override { list.add (type = new Type (desk_)); }
    Type* type = nullptr;

private:
    Desk& desk_;
};

struct Folder
{
    Folder() { where.createDirectory(); }
    ~Folder() { where.deleteRecursively(); }
    juce::File where = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("poljin-app-test", {}, false);
};

/** The app from its start to its end, on a desk and with a folder of its own. */
struct Started
{
    Started (Desk& d, const Folder& f) : desk (d), kept (f.where.getChildFile ("Poljin.settings"), {})
    {
        auto made = std::make_unique<TestDevices> (d);
        devices = made.get();
        session = std::make_unique<app::Session> (kept, std::move (made));
        window = std::make_unique<app::AppWindow> (*session, false);
        window->setVisible (true);
    }
    ~Started() { window = nullptr; session = nullptr; }

    app::Sound& sound() { return session->sound(); }
    app::View& view() { return window->view(); }
    PluginProcessor& poljin() { return dynamic_cast<PluginProcessor&> (session->processor()); }
    Device& device() { return *dynamic_cast<Device*> (sound().device()); }
    void plug (const juce::StringArray& ins, const juce::StringArray& outs)
    {
        desk.ins = ins;
        desk.outs = outs;
        devices->type->changed();
        for (int i = 0; i < 4; ++i) devices->dispatchPendingMessages();
    }
    void choose (const juce::String& in, const juce::String& out, int jack = 0)
    {
        CHECK (sound().change ([&] (app::Sound::Setup& s)
        {
            s.inputDeviceName = in; s.outputDeviceName = out;
            s.useDefaultInputChannels = false; s.inputChannels.clear(); s.inputChannels.setBit (jack);
        }).isEmpty());
    }
    /** The board does nothing, so what goes in comes out. */
    void wire()
    {
        auto* p = poljin().parameters().getParameter ("bypass");
        p->setValueNotifyingHost (1);
        device().play (std::vector<float> (9600), 0);
    }
    Desk& desk;
    juce::PropertiesFile kept;
    TestDevices* devices = nullptr;
    std::unique_ptr<app::Session> session;
    std::unique_ptr<app::AppWindow> window;
};

std::vector<float> tone (int n = 9600)
{
    std::vector<float> x (static_cast<std::size_t> (n));
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.2f * static_cast<float> (std::sin (0.03 * static_cast<double> (i)));
    return x;
}
float loudest (const std::vector<float>& x, std::size_t from = 0) { float m = 0; for (std::size_t i = from; i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return m; }

const juce::String red = "Red Interface";

void picture (juce::Component& c, const char* name)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", "");
    if (folder.isEmpty()) return;
    const auto file = juce::File (folder).getChildFile (name);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds()), stream);
}

} // namespace

TEST ("app", "one input is heard on both sides, two are left and right")
{
    const std::vector<float> a { 1, 2, 3, 4 }, b { 5, 6, 7, 8 }, none (4);
    std::vector<float> l (4, 9.0f), r (4, 9.0f);
    const float* both[] { a.data(), b.data() };
    const float* missing[] { nullptr, b.data() };
    app::route (both, 1, l.data(), r.data(), 4);
    CHECK (l == a && r == a);
    app::route (both, 2, l.data(), r.data(), 4);
    CHECK (l == a && r == b);
    app::route (missing, 2, l.data(), r.data(), 4);
    CHECK (l == none && r == b);
    app::route (nullptr, 0, l.data(), r.data(), 4);
    CHECK (l == none && r == none);

    std::vector<std::vector<float>> out (4, std::vector<float> (4, 9.0f));
    float* outs[] { out[0].data(), out[1].data(), nullptr, out[3].data() };
    app::deliver (a.data(), b.data(), outs, 4, 4, 1, 1);
    CHECK (out[0] == a && out[1] == b && out[3] == none);
    app::deliver (a.data(), b.data(), outs, 1, 4, 1, 1);
    CHECK ((out[0] == std::vector<float> { 3, 4, 5, 6 }));
    app::deliver (a.data(), b.data(), outs, 2, 4, 0, 0);
    CHECK (out[0] == none && out[1] == none);
}

TEST ("app", "a guitar in jack 1 or jack 2 reaches both ears, through the whole app")
{
    for (const int jack : { 0, 1 })
    {
        Desk desk;
        const Folder folder;
        Started s (desk, folder);
        s.choose (red, red, jack);
        s.sound().setOn (true);
        s.wire();
        const auto x = tone();
        s.device().allocations = 0; // JUCE's own come with the first block
        const auto out = s.device().play (x, jack), other = s.device().play (x, 1 - jack);
        CHECK (out.size() == 2 && out[0] == out[1]);
        CHECK_NEAR ("jack " + std::to_string (jack + 1) + ", as loud as it went in", loudest (out[0], 4800), 0.2, 0.0005);
        CHECK (loudest (other[0], 4800) == 0.0f && loudest (other[1], 4800) == 0.0f);
        CHECK (s.device().allocations == 0);
    }
}

TEST ("app", "nothing is heard before the sound is turned on, and the guitar is seen all the same")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    CHECK (! s.sound().isOn() && s.view().soundButton().getButtonText() == "Turn sound on");
    CHECK (s.device().getCurrentBufferSizeSamples() == 128); // not the device's own 512
    s.wire();
    const auto silent = s.device().play (tone(), 0);
    CHECK (loudest (silent[0]) == 0.0f && loudest (silent[1]) == 0.0f);
    CHECK_NEAR ("what comes in", s.sound().takePeak(), 0.2, 0.001);
    s.view().soundButton().clicked();
    CHECK (s.sound().isOn() && s.view().soundButton().getButtonText() == "Turn sound off");
    const auto heard = s.device().play (tone(), 0);
    CHECK (loudest (heard[0], 4800) > 0.19f);
    float step = 0;
    for (std::size_t i = 1; i < heard[0].size(); ++i) step = std::max (step, std::abs (heard[0][i] - heard[0][i - 1]));
    CHECK_NEAR ("it fades in: the largest step", step, 0.006, 0.0012);
}

TEST ("app", "another device is silent until it is agreed to, and the first one comes back by itself")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    s.choose (red, red, 1);
    s.sound().setOn (true);
    CHECK (s.sound().isOn());
    CHECK (s.sound().change ([] (app::Sound::Setup& d) { d.bufferSize = 256; }).isEmpty() && s.sound().isOn()); // the same devices
    s.plug ({ "Laptop Microphone" }, { "Laptop Speakers" });
    CHECK (s.sound().setup().inputDeviceName == "Laptop Microphone" && ! s.sound().isOn());
    s.wire();
    CHECK (loudest (s.device().play (tone(), 0)[0]) == 0.0f);
    s.plug ({ "Laptop Microphone", red }, { "Laptop Speakers", red });
    CHECK (s.sound().setup().inputDeviceName == red && s.sound().setup().inputChannels[1] && ! s.sound().setup().inputChannels[0]);
    CHECK (s.sound().isOn() && s.device().getCurrentBufferSizeSamples() == 256);
    s.choose ("Laptop Microphone", red);
    CHECK (! s.sound().isOn());
}

TEST ("app", "a device that doesn't open leaves the one before it playing")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    desk.broken = true;
    CHECK (s.sound().change ([] (app::Sound::Setup& d) { d.inputDeviceName = red; }).contains ("open"));
    CHECK (s.sound().setup().inputDeviceName == "Laptop Microphone" && s.device().isPlaying());
}

TEST ("app", "the board, the devices and the sound are there again after a restart")
{
    Desk desk;
    const Folder folder;
    {
        Started s (desk, folder);
        std::string why;
        s.poljin().board().setOrder (*parseBoard ("ahjo.1 | usva.1", why));
        auto* gain = s.poljin().parameters().getParameter ("ped_ahjo_1_gain");
        gain->setValueNotifyingHost (0.83f);
        s.choose (red, red, 1);
        CHECK (s.sound().change ([] (app::Sound::Setup& d) { d.sampleRate = 96000; d.bufferSize = 64; }).isEmpty());
        s.sound().setOn (true);
        s.view().showCard (false);
    }
    {
        Started s (desk, folder);
        std::string why;
        CHECK (s.poljin().board().order() == *parseBoard ("ahjo.1 | usva.1", why));
        CHECK_NEAR ("the knob", static_cast<juce::AudioProcessorParameter*> (s.poljin().parameters().getParameter ("ped_ahjo_1_gain"))->getValue(), 0.83, 1e-5);
        const auto d = s.sound().setup();
        CHECK (d.inputDeviceName == red && d.outputDeviceName == red && d.inputChannels.toInteger() == 2 && d.bufferSize == 64 && juce::exactlyEqual (d.sampleRate, 96000.0));
        CHECK (s.sound().isOn() && ! s.view().card().isVisible());
        s.view().soundButton().clicked(); // off
    }
    {
        Started s (desk, folder);
        CHECK (! s.sound().isOn());
    }
    desk.ins = { "Laptop Microphone" };
    desk.outs = { "Laptop Speakers" };
    {
        Started s (desk, folder); // the interface stays at home
        CHECK (s.sound().device() != nullptr && ! s.sound().isOn());
    }
    desk.ins.add (red);
    desk.outs.add (red);
    Started s (desk, folder);
    CHECK (s.sound().setup().inputDeviceName == red);
}

TEST ("app", "a board goes into a file and comes back, and another file is refused")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    std::string why;
    const auto file = folder.where.getChildFile ("One.poljin"), junk = folder.where.getChildFile ("Two.poljin");
    s.poljin().board().setOrder (*parseBoard ("halla.1 | kaiku.1", why));
    CHECK (s.session->save (file).isEmpty() && file.getSize() > 1000);
    s.poljin().board().setOrder (*parseBoard ("|", why));
    CHECK (s.session->open (file).isEmpty() && s.poljin().board().order() == *parseBoard ("halla.1 | kaiku.1", why));
    junk.replaceWithText ("nothing of ours");
    CHECK (s.session->open (junk).isNotEmpty() && s.session->open (folder.where.getChildFile ("Three.poljin")).isNotEmpty());
    CHECK (s.poljin().board().order() == *parseBoard ("halla.1 | kaiku.1", why));
    CHECK (s.session->save (file.getChildFile ("Four.poljin")).isNotEmpty()); // a file is no folder
}

TEST ("app", "with no audio device it starts, says so, and takes one that is plugged in")
{
    Desk desk { {}, {} };
    const Folder folder;
    Started s (desk, folder);
    CHECK (s.sound().device() == nullptr && ! s.view().soundButton().isEnabled());
    CHECK (s.view().status().contains ("No audio device") && s.view().card().warning().contains ("No audio device"));
    s.sound().setOn (true);
    CHECK (! s.sound().isOn());
    picture (*s.window->getContentComponent(), "app-no-device.png");
    s.plug ({ "Laptop Microphone" }, { "Laptop Speakers" });
    CHECK (s.sound().device() != nullptr && ! s.sound().isOn());
    CHECK (s.view().card().warning().contains ("headphones"));
}

TEST ("app", "the first start shows where the guitar goes, and no text is cut off at any size")
{
    Desk desk;
    const Folder folder;
    std::vector<ui::Written> all;
    for (const auto& [w, h] : { std::pair { app::View::width, app::View::height }, std::pair { 900, 600 }, std::pair { 1800, 900 } })
    {
        Started s (desk, folder);
        auto& card = s.view().card();
        if (w == app::View::width) CHECK (card.isVisible() && card.getTitle().contains ("Welcome"));
        else CHECK (! card.isVisible());
        s.view().showCard (true);
        s.window->setContentComponentSize (w, h);
        CHECK (s.view().getWidth() == w && s.view().getHeight() == h);
        CHECK (s.view().getLocalBounds().contains (s.view().getLocalArea (&card, card.getLocalBounds())));
        ui::written = &all;
        const auto name = "app-" + juce::String (w);
        picture (s.view(), (name + "-start.png").toRawUTF8());
        s.view().createComponentSnapshot (s.view().getLocalBounds());
        // A jack is chosen on the card, as a hand does it.
        for (const auto row : { app::SoundCard::Input, app::SoundCard::Output })
            for (const auto& p : card.row (row).places()) if (p.name == red) { const auto pick = p.pick; pick(); break; }
        CHECK (card.row (app::SoundCard::Channel).places().size() == 3 && card.row (app::SoundCard::Channel).index() == 0);
        const auto pick = card.row (app::SoundCard::Channel).places()[1].pick;
        pick();
        CHECK (card.row (app::SoundCard::Channel).shown() == "Input 2" && s.sound().setup().inputChannels.toInteger() == 2 && s.sound().setup().outputChannels.toInteger() == 3);
        CHECK (card.row (app::SoundCard::Outputs).isVisible() && card.warning().isEmpty() && ! card.row (app::SoundCard::Driver).isVisible());
        s.device().play (tone(), 1);
        card.update();
        picture (s.view(), (name + "-chosen.png").toRawUTF8());
        s.view().createComponentSnapshot (s.view().getLocalBounds());
        std::vector<juce::Component*> parts;
        for (auto* c : card.getChildren()) if (c->isVisible()) parts.push_back (c);
        for (std::size_t i = 0; i < parts.size(); ++i)
        {
            CHECK (card.getLocalBounds().contains (parts[i]->getBounds()) && (parts[i]->getTitle().isNotEmpty() || dynamic_cast<ui::TextButton*> (parts[i]) != nullptr));
            for (std::size_t k = 0; k < i; ++k) CHECK (! parts[i]->getBounds().intersects (parts[k]->getBounds()));
        }
        s.sound().takePeak();
        for (int i = 0; i < 200; ++i) card.update();
        CHECK (card.warning().contains ("Nothing comes in"));
        s.view().createComponentSnapshot (s.view().getLocalBounds());
        s.sound().setOn (true);
        s.view().update();
        CHECK (s.view().status() == "Red Interface, input 2");
        CHECK (card.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! card.isVisible());
        s.view().createComponentSnapshot (s.view().getLocalBounds());
        picture (s.view(), (name + "-playing.png").toRawUTF8());
        ui::written = nullptr;
        s.choose ("Laptop Microphone", "Laptop Speakers");
    }
    CHECK (all.size() > 100);
    for (const auto& t : all)
    {
        if (t.needed > t.room + 0.01f) std::cout << "    cut off: " << t.text << "\n";
        CHECK (t.needed <= t.room + 0.01f && t.size >= 13);
    }
}

TEST ("app", "opening a file asks when something would be lost, and only then")
{
    Desk desk;
    const Folder folder;
    std::string why;
    const auto file = folder.where.getChildFile ("One.poljin"), junk = folder.where.getChildFile ("Two.poljin");
    const auto one = *parseBoard ("halla.1 | kaiku.1", why), two = *parseBoard ("isku.1 |", why);
    junk.replaceWithText ("nothing of ours");
    {
        Started s (desk, folder);
        auto& ask = s.view().question();
        CHECK (! s.session->isUnsaved());
        s.poljin().board().setOrder (one);
        CHECK (s.session->isUnsaved() && s.session->save (file).isEmpty() && ! s.session->isUnsaved());
        s.poljin().parameters().getParameter ("tuner")->setValueNotifyingHost (1);
        CHECK (! s.session->isUnsaved());
        s.poljin().parameters().getParameter ("tuner")->setValueNotifyingHost (0);
        s.poljin().parameters().getParameter ("amp_gain")->setValueNotifyingHost (0.123f);
        CHECK (s.session->isUnsaved());
        s.poljin().board().setOrder (two);
        s.view().open (file);
        CHECK (ask.isVisible() && ask.title().contains ("One") && ask.hasRoom() && s.poljin().board().order() == two && ! s.view().card().isVisible() && ! s.view().editor().isEnabled());
        picture (s.view(), "app-open.png");
        CHECK (s.view().keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ask.isVisible() && s.poljin().board().order() == two && s.view().editor().isEnabled());
        s.view().open (file);
        ask.yesButton().onClick();
        CHECK (! ask.isVisible() && s.poljin().board().order() == one && ! s.session->isUnsaved());
        s.view().open (file); // nothing to lose
        CHECK (! ask.isVisible());
        s.poljin().board().setOrder (two);
    }
    {
        Started s (desk, folder); // it is still in no file
        CHECK (s.session->isUnsaved() && app::Session::check (junk).isNotEmpty() && app::Session::check (file).isEmpty());
        CHECK (s.session->open (file).isEmpty() && ! s.session->isUnsaved());
    }
    Started s (desk, folder);
    CHECK (! s.session->isUnsaved());
}

TEST ("app", "with the audio card open the keys stay on it, and Esc closes it from anywhere")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    auto& v = s.view();
    const auto under = [&] { int n = 0; for (auto* c : v.createKeyboardFocusTraverser()->getAllComponents (&v)) n += c == &v.editor() || v.editor().isParentOf (c); return n; };
    v.showCard (true);
    CHECK (under() == 0);
    const auto on = v.card().createKeyboardFocusTraverser()->getAllComponents (&v.card());
    CHECK (on.size() > 5);
    for (auto* c : on) CHECK (v.card().isParentOf (c));
    CHECK (v.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! v.card().isVisible() && under() > 5);
}

namespace {
/** What a host is to the plugin. */
struct Song final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); return p; }
    double bpm = 120;
};
juce::MouseEvent hand (juce::Component& c, juce::Point<float> at, juce::Point<float> from, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 0, 0, 0, 0, 0, &c, &c, {}, from, {}, 1, at != from };
}
const auto shift = juce::ModifierKeys::shiftModifier;
}

TEST ("app", "the tempo is dragged, typed and set with the keys, within its limits")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    using juce::KeyPress;
    auto& box = s.view().tempo();
    const auto is = [&] (double bpm) { return std::abs (box.getValue() - bpm) < 1e-6 && std::abs (s.sound().tempo() - bpm) < 1e-6; };
    CHECK (is (120) && box.getTitle() == "Tempo" && box.getTextFromValue (box.getValue()) == "120 beats per minute" && box.getHelpText().isNotEmpty() && box.getWantsKeyboardFocus());
    CHECK (box.getHeight() >= 28 && box.getWidth() >= 28 && s.view().tapButton().getHeight() >= 28 && s.view().tapButton().getWidth() >= 28);
    CHECK (box.keyPressed (KeyPress (KeyPress::upKey)) && is (121));
    CHECK (box.keyPressed (KeyPress (KeyPress::downKey, shift, 0)) && is (120.9) && app::Tempo::shown (box.getValue()) == "120.9");
    CHECK (box.keyPressed (KeyPress (KeyPress::rightKey)) && is (122));
    CHECK (box.keyPressed (KeyPress (KeyPress::pageDownKey)) && is (112));
    CHECK (box.keyPressed (KeyPress (KeyPress::endKey)) && is (240) && box.keyPressed (KeyPress (KeyPress::upKey)) && is (240));
    CHECK (box.keyPressed (KeyPress (KeyPress::homeKey)) && is (40) && box.keyPressed (KeyPress (KeyPress::downKey)) && is (40));
    CHECK (box.keyPressed (KeyPress (KeyPress::deleteKey)) && is (120));
    CHECK (! box.keyPressed (KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) && ! box.keyPressed (KeyPress (KeyPress::tabKey)));

    box.mouseDown (hand (box, { 10, 10 }, { 10, 10 }));
    box.mouseDrag (hand (box, { 10, -30 }, { 10, 10 })); // 40 up
    CHECK (is (140));
    box.mouseDrag (hand (box, { 10, -10 }, { 10, 10 }, juce::ModifierKeys::leftButtonModifier | shift)); // 20 down, in tenths
    CHECK (is (139));
    box.mouseDrag (hand (box, { 10, 5000 }, { 10, 10 }));
    box.mouseUp (hand (box, { 10, 5000 }, { 10, 10 }));
    CHECK (is (40) && ! box.isTyping());

    const auto type = [&] (const juce::String& words, int key) { box.field().setText (words); CHECK (box.field().keyPressed (KeyPress (key)) && ! box.isTyping()); };
    box.mouseDown (hand (box, { 10, 10 }, { 10, 10 }));
    box.mouseUp (hand (box, { 10, 10 }, { 10, 10 })); // a click
    CHECK (box.isTyping() && box.field().getText() == "40" && box.field().getTitle().isNotEmpty());
    box.field().setText ("86.5");
    picture (*s.window->getContentComponent(), "app-tempo.png");
    type ("86.5", KeyPress::returnKey);
    CHECK (is (86.5));
    CHECK (box.keyPressed (KeyPress ('9', {}, '9')) && box.isTyping() && box.field().getText() == "9");
    type ("97,3", KeyPress::returnKey);
    CHECK (is (97.3));
    for (const auto& [words, bpm] : { std::pair { "999", 240.0 }, { "3", 40.0 }, { "", 40.0 }, { ".,", 40.0 }, { "0", 40.0 } })
    {
        CHECK (box.keyPressed (KeyPress (KeyPress::returnKey)));
        type (words, KeyPress::returnKey);
        CHECK (is (bpm));
    }
    box.type();
    type ("200", KeyPress::escapeKey);
    CHECK (is (40));
    s.sound().setTempo (77);
    s.view().update();
    CHECK (is (77));
}

TEST ("app", "tapping along finds the tempo, and a pause starts anew")
{
    app::Taps taps;
    CHECK (! taps.tap (1000) && std::abs (*taps.tap (1500) - 120) < 1e-9);
    CHECK (std::abs (*taps.tap (2100) - 109) < 1e-9); // 1100 ms for two
    CHECK (! taps.tap (2150));                        // a finger that bounced
    CHECK (! taps.tap (4200));                        // more than two seconds later
    CHECK (std::abs (*taps.tap (4200 + 1500) - 40) < 1e-9 && std::abs (*taps.tap (4200 + 3400) - 40) < 1e-9);
    double at = 20000, last = 0;
    for (int i = 0; i < 20; ++i) if (const auto bpm = taps.tap (at += i < 10 ? 500 : 600 + (i % 2 == 0 ? 15 : -15))) last = *bpm;
    CHECK_NEAR ("a hand that is 15 ms off, some bars after another tempo", last, 100, 2);
    at += 3000;
    for (int i = 0; i < 4; ++i) if (const auto bpm = taps.tap (at += 150)) last = *bpm;
    CHECK (std::abs (last - 240) < 1e-9);

    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    auto& tap = s.view().tapButton();
    double now = 1000;
    tap.clock = [&] { return now; };
    CHECK (tap.getTitle() == "Tap tempo" && tap.getHelpText().isNotEmpty() && tap.getTriggeredOnMouseDown());
    tap.clicked();
    now += 400;
    tap.clicked();
    CHECK (std::abs (s.sound().tempo() - 150) < 1e-9 && std::abs (s.view().tempo().getValue() - 150) < 1e-9);
    now += 5000;
    const juce::KeyPress space (juce::KeyPress::spaceKey);
    CHECK (tap.keyPressed (space));
    now += 500;
    CHECK (tap.keyPressed (space)); // still held, so it says it again
    CHECK (std::abs (s.sound().tempo() - 150) < 1e-9);
    tap.keyStateChanged (false);
    now += 100;
    CHECK (tap.keyPressed (space));
    CHECK (std::abs (s.sound().tempo() - 100) < 1e-9);
}

TEST ("app", "the tempo is there after a restart and in the file, an older file has 120, and a host takes no notice")
{
    Desk desk;
    const Folder folder;
    const auto file = folder.where.getChildFile ("One.poljin"), old = folder.where.getChildFile ("Old.poljin");
    const auto is = [] (double a, double b) { return std::abs (a - b) < 1e-9; };
    {
        Started s (desk, folder);
        CHECK (! s.session->isUnsaved());
        juce::MemoryBlock plain; // as the app wrote it before it had a tempo
        s.poljin().getStateInformation (plain);
        CHECK (old.replaceWithData (plain.getData(), plain.getSize()));
        s.sound().setTempo (86.5);
        CHECK (s.session->isUnsaved() && s.session->save (file).isEmpty() && ! s.session->isUnsaved());
        s.sound().setTempo (99);
        CHECK (s.session->isUnsaved());
    }
    {
        Started s (desk, folder);
        CHECK (is (s.sound().tempo(), 99) && is (s.view().tempo().getValue(), 99) && s.session->isUnsaved());
        CHECK (s.session->open (file).isEmpty() && is (s.sound().tempo(), 86.5) && ! s.session->isUnsaved());
        s.view().open (old); // nothing to lose
        CHECK (is (s.sound().tempo(), 120) && is (s.view().tempo().getValue(), 120) && ! s.session->isUnsaved());
        juce::MemoryBlock block;
        CHECK (file.loadFileAsData (block));
        for (const auto& [words, bpm] : { std::pair { "nan", 120.0 }, { "loud", 120.0 }, { "-5", 120.0 }, { "1e9", 240.0 }, { "1", 40.0 } })
        {
            auto xml = readState (block.getData(), static_cast<int> (block.getSize()));
            CHECK (xml != nullptr && is (xml->getDoubleAttribute ("app_tempo"), 86.5));
            xml->setAttribute ("app_tempo", words);
            juce::MemoryBlock bad;
            juce::AudioProcessor::copyXmlToBinary (*xml, bad);
            CHECK (old.replaceWithData (bad.getData(), bad.getSize()) && s.session->open (old).isEmpty() && is (s.sound().tempo(), bpm));
        }

        PluginProcessor host;
        host.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
        const auto news = host.board().takeNews();
        CHECK (news.title.isEmpty() && news.words.isEmpty() && host.board().order() == s.poljin().board().order());
        for (auto* p : host.getParameters()) CHECK (! p->getName (64).containsIgnoreCase ("tempo"));
    }
    Started s (desk, folder);
    CHECK (is (s.sound().tempo(), 40));
}

TEST ("app", "echoes keep the app's tempo, and a change while they ring sounds as in a host")
{
    Desk desk;
    const Folder folder;
    Started s (desk, folder);
    PluginProcessor host;
    Song song;
    std::string why;
    for (auto* p : { &s.poljin(), &host })
    {
        p->board().setOrder (*parseBoard ("| kaiku.1", why));
        for (const auto& [id, v] : { std::pair { "amp_on", 0.0f }, { "cab_on", 0.0f }, { "ped_kaiku_1_blend", 0.6f }, { "ped_kaiku_1_repeats", 0.6f } })
            p->parameters().getParameter (id)->setValueNotifyingHost (v);
    }
    s.choose (red, red);
    s.sound().setOn (true);
    const int block = s.device().getCurrentBufferSizeSamples();
    host.setPlayHead (&song);
    host.setRateAndBufferSizeDetails (48000, block);
    host.prepareToPlay (48000, block);
    const auto inHost = [&] (std::vector<float> x)
    {
        juce::MidiBuffer none;
        for (int at = 0; at < static_cast<int> (x.size()); at += block)
        {
            const int n = juce::jmin (block, static_cast<int> (x.size()) - at);
            juce::AudioBuffer<float> part (2, n);
            for (int c = 0; c < 2; ++c) part.copyFrom (c, 0, x.data() + at, n);
            host.processBlock (part, none);
            std::copy_n (part.getReadPointer (0), n, x.data() + at);
        }
        return x;
    };
    const std::vector<float> rest (static_cast<std::size_t> (block * 750)); // two seconds
    auto pluck = rest;
    for (std::size_t i = 0; i < 960; ++i) pluck[i] = 0.3f * static_cast<float> (std::sin (0.05 * static_cast<double> (i)) * std::sin (juce::MathConstants<double>::pi * static_cast<double> (i) / 960));
    const auto step = [] (const std::vector<float>& x) { float m = 0; for (std::size_t i = 1; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - x[i - 1])); return m; };
    /** Where the first echo is loudest, in ms after the pluck, which is loudest at 10. */
    const auto echo = [] (const std::vector<float>& x)
    {
        std::size_t best = 4800;
        for (std::size_t i = best; i < x.size(); ++i) if (std::abs (x[i]) > std::abs (x[best])) best = i;
        return static_cast<double> (best) / 48 - 10;
    };
    s.device().play (rest, 0);
    inHost (rest);
    s.device().allocations = 0;
    double first = 0;
    float still = 0, moved = 0;
    for (const double bpm : { 120.0, 80.0, 82.0, 40.0 })
    {
        // The change comes while the last pluck still rings.
        s.view().tempo().setValue (bpm, juce::sendNotificationSync);
        song.bpm = bpm;
        const auto tail = s.device().play (rest, 0)[0];
        CHECK (tail == inHost (rest));
        if (bpm > 120.5 || bpm < 119.5) { CHECK (loudest (tail) > 0.001f); moved = std::max (moved, step (tail)); }
        for (int i = 0; i < 8; ++i) CHECK (s.device().play (rest, 0)[0] == inHost (rest));
        const auto rings = s.device().play (pluck, 0)[0];
        CHECK (rings == inHost (pluck));
        still = std::max (still, step (rings));
        if (first <= 0) first = echo (rings);
        else if (bpm < 100 && bpm > 50) CHECK_NEAR ("at " + std::to_string (bpm) + " the echo comes later by", echo (rings) / first, 120 / bpm, 0.02);
    }
    CHECK_NEAR ("the largest step after a change, against the plucks'", moved / still, 0.5, 0.5);
    CHECK (s.device().allocations == 0);
    host.setPlayHead (nullptr);
}

TEST ("app", "a microphone is known by its name")
{
    for (const auto* name : { "Laptop Microphone", "Built-in Input", "Microphone Array (Realtek)", "HD Webcam", "Desk Mic" }) CHECK (app::looksLikeMicrophone (name));
    for (const auto* name : { "Red Interface", "Line (USB Audio)", "Dynamic Duo 2i2", "Analogue 1 + 2" }) CHECK (! app::looksLikeMicrophone (name));
}

#if JUCE_LINUX
TEST ("app", "the true program starts and quits cleanly without a sound card, twice, and forgets neither the board nor its place")
{
    const Folder home;
    const auto file = home.where.getChildFile (".config/Poljin/Poljin.settings");
    std::string why;
    Desk none { {}, {} };
    {
        juce::PropertiesFile kept (file, {});
        app::Session s (kept, std::make_unique<TestDevices> (none));
        dynamic_cast<PluginProcessor&> (s.processor()).board().setOrder (*parseBoard ("isku.1 halla.2 | tuisku.1", why));
    }
    for (int start = 0; start < 2; ++start)
    {
        CHECK (file.existsAsFile());
        {
            juce::PropertiesFile kept (file, {});
            kept.setValue ("window", start == 0 ? "" : "60 50 1000 640");
            CHECK (kept.save());
        }
        juce::ChildProcess app;
        // SIGINT after four seconds is Ctrl+C: JUCE ends the program as the user would. Its own exit code comes back.
        CHECK (app.start (juce::StringArray { "env", "HOME=" + home.where.getFullPathName(), "timeout", "--preserve-status", "-s", "INT", "-k", "20", "4", POLJIN_APP }));
        const auto said = app.readAllProcessOutput();
        CHECK (app.waitForProcessToFinish (30000));
        if (app.getExitCode() != 0) std::cout << "    " << said << "\n";
        CHECK_NEAR ("exit code", app.getExitCode(), 0, 0);
        juce::PropertiesFile kept (file, {});
        CHECK (kept.getValue ("window").startsWith (start == 0 ? "" : "60 50 1000 640") && kept.getValue ("window").isNotEmpty());
        app::Session s (kept, std::make_unique<TestDevices> (none));
        CHECK (dynamic_cast<PluginProcessor&> (s.processor()).board().order() == *parseBoard ("isku.1 halla.2 | tuisku.1", why));
    }
}
#endif
