// What the manual says about Poljin, read from Poljin itself. The idea is ÄfÄX's tools/ManualDump.cpp; the audio devices that are
// made up here are those of tests/plugin/AppTests.cpp.
//
//     xvfb-run -a poljin_manual_dump <folder>
//
// writes <folder>/manual-data.json (every pedal, knob, menu, amp, cabinet, parameter and ready board, with what the window calls
// them) and <folder>/pictures/ (the window itself, drawn at twice its size). tools/manual/build_manual.py makes the pages of it.
#include "app/View.h"
#include "engine/BoardText.h"
#include "engine/PedalParams.h"
#include "plugin/PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/RailoWords.h"
#include "ui/Remembered.h"
#include "ui/Window.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace poljin;
using ui::text;

namespace {

juce::var object (std::initializer_list<std::pair<const char*, juce::var>> all)
{
    auto* o = new juce::DynamicObject();
    for (const auto& [name, value] : all) o->setProperty (name, value);
    return o;
}

template <typename List, typename Make>
juce::var array (const List& list, Make&& make)
{
    juce::Array<juce::var> out;
    for (const auto& each : list) out.add (make (each));
    return out;
}

//============================================================================== the pictures
juce::File pictures;

/** A part of the window, at twice its size. */
void keep (juce::Component& c, juce::Rectangle<int> part, const juce::String& name)
{
    const auto file = pictures.getChildFile (name + ".jpg");
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::JPEGImageFormat format;
    format.setQuality (0.88f);
    if (! stream.openedOk() || ! format.writeImageToStream (c.createComponentSnapshot (part, true, 2.0f), stream)) throw std::runtime_error ("no picture " + name.toStdString());
}

/** A plugin with its window open, as in the tests. */
struct Opened
{
    explicit Opened (const juce::File& boards)
    {
        p.boards().setFolder (boards); // an empty one: nobody's own boards belong into the manual
        p.setRateAndBufferSizeDetails (48000, 256);
        p.prepareToPlay (48000, 256);
        window.reset (dynamic_cast<ui::Window*> (p.createEditor()));
        window->setVisible (true);
        window->setSize (ui::Window::width, ui::Window::height);
        settle();
    }
    ~Opened() { p.editorBeingDeleted (window.get()); }

    void settle()
    {
        p.board().dispatchPendingMessages();
        for (int i = 0; i < 100; ++i) window->pedals().advance (0.05);
        window->update();
    }
    void set (const char* id, float plain)
    {
        auto* one = p.parameters().getParameter (id);
        if (one == nullptr) throw std::runtime_error (id);
        one->setValueNotifyingHost (one->convertTo0to1 (plain));
    }
    void order (const std::string& board)
    {
        std::string why;
        const auto o = parseBoard (board, why);
        if (! o) throw std::runtime_error (why);
        p.board().setOrder (*o);
        settle();
    }
    void load (const juce::String& name)
    {
        for (const auto& e : p.boards().all()) if (e.name == name) { p.boards().load (e); settle(); return; }
        throw std::runtime_error ("no board " + name.toStdString());
    }
    /** Plays, and lets the window listen as its clocks would. */
    void play (const std::vector<float>& x)
    {
        juce::MidiBuffer none;
        for (std::size_t at = 0; at + 256 <= x.size(); at += 256)
        {
            juce::AudioBuffer<float> part (2, 256);
            for (int c = 0; c < 2; ++c) part.copyFrom (c, 0, x.data() + at, 256);
            p.processBlock (part, none);
            if (at % 1792 != 0) continue;
            window->tuner().update (0.04);
            window->inputPanel().update (0.04);
        }
    }
    void all (const char* name) { keep (*window, window->getLocalBounds(), name); }
    /** A component of the window, with some of what is around it. */
    void around (juce::Component& c, const juce::String& name, int more = 0) { keep (*window, window->getLocalArea (&c, c.getLocalBounds()).expanded (more).getIntersection (window->getLocalBounds()), name); }

    PluginProcessor p;
    std::unique_ptr<ui::Window> window;
};

/** A string that is struck twice a second. */
std::vector<float> strummed (double hz, double seconds, double strokes = 2)
{
    std::vector<float> x (static_cast<std::size_t> (seconds * 48000));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double> (i) / 48000, since = strokes > 0 ? std::fmod (t, 1 / strokes) : 0;
        for (int k = 1; k <= 4; ++k) x[i] += static_cast<float> (0.12 / k * std::exp (-since * 5) * std::sin (2 * juce::MathConstants<double>::pi * hz * k * t));
    }
    return x;
}

//============================================================================== the app, with devices that don't exist
class Device final : public juce::AudioIODevice
{
public:
    Device (const juce::String& out, const juce::String& in, const juce::String& type) : AudioIODevice (out, type), out_ (out), in_ (in) {}
    juce::StringArray getOutputChannelNames() override { return out_.isEmpty() ? juce::StringArray() : juce::StringArray { "1", "2" }; }
    juce::StringArray getInputChannelNames() override { return in_.isEmpty() ? juce::StringArray() : juce::StringArray { "1", "2" }; }
    juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0, 96000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 64, 128, 256, 512 }; }
    int getDefaultBufferSize() override { return 128; }
    juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double rate, int block) override
    {
        inputs_ = in; outputs_ = out; rate_ = rate > 0 ? rate : 48000; block_ = block > 0 ? block : 128; open_ = true;
        inputs_.setRange (getInputChannelNames().size(), 64, false);
        outputs_.setRange (getOutputChannelNames().size(), 64, false);
        return {};
    }
    void close() override { stop(); open_ = false; }
    bool isOpen() override { return open_; }
    void start (juce::AudioIODeviceCallback* c) override { stop(); if (c != nullptr) c->audioDeviceAboutToStart (this); callback_ = c; }
    void stop() override { if (auto* c = std::exchange (callback_, nullptr)) c->audioDeviceStopped(); }
    bool isPlaying() override { return callback_ != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block_; }
    double getCurrentSampleRate() override { return rate_; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outputs_; }
    juce::BigInteger getActiveInputChannels() const override { return inputs_; }
    int getOutputLatencyInSamples() override { return block_ + 40; }
    int getInputLatencyInSamples() override { return block_ + 40; }
    void play (const std::vector<float>& x)
    {
        std::vector<float> l (static_cast<std::size_t> (block_)), r (l);
        float* out[] { l.data(), r.data() };
        const float* in[] { x.data(), x.data() };
        if (callback_ != nullptr && static_cast<int> (x.size()) >= block_)
            callback_->audioDeviceIOCallbackWithContext (in, inputs_.countNumberOfSetBits(), out, outputs_.countNumberOfSetBits(), block_, {});
    }

private:
    const juce::String out_, in_;
    juce::BigInteger inputs_, outputs_;
    double rate_ = 48000;
    int block_ = 128;
    bool open_ = false;
    juce::AudioIODeviceCallback* callback_ = nullptr;
};

struct Type final : juce::AudioIODeviceType
{
    explicit Type (const juce::String& name) : AudioIODeviceType (name) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool) const override { return { "Audio interface" }; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice*, bool) const override { return 0; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String& in) override { return new Device (out, in, getTypeName()); }
};

/** As on Windows, where there are three ways to the same interface: Devices::createAudioDeviceTypes in src/app/Sound.cpp, with JUCE's names. */
struct MadeUp final : juce::AudioDeviceManager
{
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& list) override
    { for (const auto* name : { "Windows Audio (Low Latency Mode)", "Windows Audio", "Windows Audio (Exclusive Mode)" }) list.add (new Type (name)); }
};

juce::var theApp (const juce::File& scratch)
{
    juce::PropertiesFile kept (scratch.getChildFile ("Poljin.settings"), {});
    app::Session session (kept, std::make_unique<MadeUp>());
    app::AppWindow window (session, false);
    window.setVisible (true);
    window.setContentComponentSize (app::View::width, app::View::height);
    auto& view = window.view();
    auto& card = view.card();
    view.showCard (true);
    auto* device = dynamic_cast<Device*> (session.sound().device());
    if (device == nullptr) throw std::runtime_error ("the app has no device");
    const auto x = strummed (110, 0.02, 0);
    device->play (x);
    card.update();
    const auto where = view.getLocalArea (&card, card.getLocalBounds()).expanded (14);
    keep (view, where, "app-welcome");

    const auto names = [] (app::Choice& c) { return array (c.places(), [] (const auto& p) { return juce::var (p.name); }); };
    const auto drivers = names (card.row (app::SoundCard::Driver)), inputs = names (card.row (app::SoundCard::Channel)), buffers = names (card.row (app::SoundCard::Buffer));
    const auto buffer = card.row (app::SoundCard::Buffer).shown();

    view.showCard (false);
    session.sound().setOn (true);
    for (const auto& e : dynamic_cast<PluginProcessor&> (session.processor()).boards().all())
        if (e.name == "First Take") dynamic_cast<PluginProcessor&> (session.processor()).boards().load (e);
    view.update();
    view.editor().update();
    dynamic_cast<PluginProcessor&> (session.processor()).board().dispatchPendingMessages();
    for (int i = 0; i < 100; ++i) view.editor().pedals().advance (0.05);
    keep (view, view.getLocalBounds().withHeight (app::View::stripHeight + ui::Window::barHeight), "app-strip");
    const auto on = view.status();
    session.sound().setOn (false);
    view.update();
    return object ({ { "drivers", drivers }, { "inputs", inputs }, { "buffers", buffers }, { "buffer", buffer }, { "on", on }, { "off", view.status() },
                     { "suffix", app::Session::suffix } });
}

//============================================================================== the lists
juce::var menuOf (const Menu& m)
{
    juce::Array<juce::var> places;
    for (int i = 0; i < m.count; ++i) places.add (text (m.places[static_cast<std::size_t> (i)]));
    return object ({ { "id", text (m.id) }, { "name", text (m.name) }, { "places", places } });
}

juce::var menuOf (ParamId p)
{
    juce::Array<juce::var> places;
    for (int i = 0; i < menuCount (p); ++i) places.add (object ({ { "name", text (menuName (p, i)) }, { "ready", menuReady (p, i) } }));
    return places;
}

juce::String shown (juce::RangedAudioParameter& p) { return ui::shownValue (p, p.convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (p).getDefaultValue())); }

juce::var pedalOf (PluginProcessor& p, const PedalInfo& info)
{
    juce::Array<juce::var> knobs, menus;
    for (int k = 0; k < info.numKnobs; ++k)
    {
        const auto& knob = info.knobs[static_cast<std::size_t> (k)];
        knobs.add (object ({ { "id", text (knob.id) }, { "name", text (knob.name) }, { "def", shown (*p.parameters().getParameter (ui::parameterId ({ info.type, 1 }, knob.id))) } }));
    }
    for (int m = 0; m < info.numMenus; ++m) menus.add (menuOf (info.menus[static_cast<std::size_t> (m)]));
    return object ({ { "id", text (info.id) }, { "name", text (info.name) }, { "kind", text (info.kind) }, { "job", text (info.job) },
                     { "knobs", knobs }, { "menus", menus }, { "tail", info.tail } });
}

juce::var boardOf (Opened& o, const Boards::Entry& e)
{
    o.p.boards().load (e);
    const auto plain = [&] (const juce::String& id) { auto& one = *o.p.parameters().getParameter (id); return one.convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (one).getValue()); };
    const auto& order = e.board->order;
    juce::Array<juce::var> pedals;
    for (int i = 0; i < order.count; ++i)
    {
        const auto id = order.pedals[static_cast<std::size_t> (i)];
        const auto& info = pedalInfo (id.type);
        juce::Array<juce::var> modes;
        for (int m = 0; m < info.numMenus; ++m)
        {
            const auto& menu = info.menus[static_cast<std::size_t> (m)];
            modes.add (text (menu.places[static_cast<std::size_t> (menuPlace (menu, menuValue (juce::roundToInt (plain (ui::parameterId (id, menu.id))))))]));
        }
        pedals.add (object ({ { "id", text (info.id) }, { "name", ui::pedalName (id) }, { "modes", modes }, { "on", plain (ui::parameterId (id, "on")) > 0.5f } }));
    }
    const auto menu = [&] (ParamId which) { return text (menuName (which, juce::roundToInt (plain (text (paramInfo (which).id))))); };
    juce::Array<juce::var> quick;
    const auto map = o.p.board().quick();
    for (int i = 0; i < kNumQuick; ++i) quick.add (object ({ { "words", ui::quickWords (i, map, order) }, { "moves", ui::quickMoves (i, map, order) } }));
    return object ({ { "name", e.name }, { "category", e.category }, { "use", e.use }, { "tags", array (e.tags, [] (const auto& t) { return juce::var (t); }) },
                     { "pedals", pedals }, { "before", order.beforeAmp },
                     { "amp", plain ("amp_on") > 0.5f ? menu (ParamId::AmpModel) : juce::String() }, { "cabinet", plain ("cab_on") > 0.5f ? menu (ParamId::CabModel) : juce::String() },
                     { "mic", menu (ParamId::CabMic) }, { "mic2", plain ("cab_blend") > 0 ? menu (ParamId::CabMic2) : juce::String() },
                     { "ownQuick", e.board->quick.has_value() }, { "quick", quick } });
}

/** What the quick knobs usually move: the amp's knobs, and then those that each pedal gives. A long list on one board may leave some out. */
juce::var usualOf (PluginProcessor& p)
{
    std::array<juce::Array<juce::var>, static_cast<std::size_t> (kNumQuick)> all;
    std::vector<BoardOrder> orders (1);
    for (const auto& info : pedalTable())
    {
        BoardOrder o;
        o.count = o.beforeAmp = 1;
        o.pedals[0] = { info.type, 1 };
        orders.push_back (o);
    }
    juce::StringArray seen;
    for (const auto& o : orders)
    {
        const auto map = usualQuick (o);
        for (std::size_t q = 0; q < map.size(); ++q)
            for (const auto& t : map[q])
                if (seen.addIfNotAlreadyThere (juce::String (q) + text (t.id)))
                    all[q].add (object ({ { "name", p.parameters().getParameter (text (t.id))->getName (100) }, { "up", t.amount > 0 } }));
    }
    return array (all, [] (const auto& moves) { return juce::var (moves); });
}

/** What the window says of the controls of a tile when the mouse is over them. */
juce::var helps (juce::Component& tile)
{
    juce::Array<juce::var> out;
    for (auto* c : tile.getChildren()) if (c->getHelpText().isNotEmpty()) out.add (object ({ { "title", c->getTitle() }, { "help", c->getHelpText() } }));
    return out;
}

void dump (const juce::File& folder, const juce::File& scratch)
{
    ui::remembered::file() = scratch.getChildFile ("Window.settings");
    pictures = folder.getChildFile ("pictures");
    pictures.deleteRecursively();
    pictures.createDirectory();
    const auto noBoards = scratch.getChildFile ("boards");

    juce::var amp, cabinet;
    {
        Opened o (noBoards);
        o.all ("empty");
        o.around (o.window->pedals().start(), "start", 12);
        o.window->setInputButton().onClick();
        o.play (strummed (110, 3.2));
        o.around (o.window->inputPanel(), "input", 12);
        o.window->inputPanel().cancel();
        amp = helps (*o.window->pedals().tileAt (0));
        cabinet = helps (*o.window->pedals().tileAt (1));

        o.load ("Kettle Song"); // something for each of the quick knobs to move
        o.set ("quick_space", 0.7f);
        o.all ("window");
        keep (*o.window, o.window->getLocalBounds().withHeight (ui::Window::barHeight), "bar");
        auto shelf = o.window->getLocalArea (&o.window->pedals(), o.window->pedals().shelfBounds()).withTrimmedTop (22); // without the line of help
        keep (*o.window, shelf.removeFromLeft (426), "quick"); // up to the line between them
        keep (*o.window, shelf.withTrimmedLeft (4), "shelf");
        o.load ("First Take");
        o.window->boards().open();
        o.settle();
        o.all ("boards");
        o.window->boards().close();
        o.window->tunerButton().setToggleState (true, juce::sendNotificationSync);
        o.play (strummed (110 * std::exp2 (-9.0 / 1200), 1.5, 0));
        o.all ("tuner");
        o.window->tunerButton().setToggleState (false, juce::sendNotificationSync);
        o.set ("cab_blend", 0.35f);
        o.order ("|");
        o.settle();
        o.around (*o.window->pedals().tileAt (0), "amp", 5);
        o.around (*o.window->pedals().tileAt (1), "cabinet", 5);
    }
    juce::var pedals;
    {
        Opened o (noBoards);
        pedals = array (pedalTable(), [&] (const PedalInfo& info) { return pedalOf (o.p, info); });
        for (const auto& info : pedalTable())
        {
            o.order (std::string (info.id) + ".1 |");
            o.around (*o.window->pedals().tileAt (0), "pedal-" + text (info.id), 5);
        }
    }
    Opened o (noBoards);
    juce::Array<juce::var> params;
    for (const auto& p : paramTable())
        params.add (object ({ { "id", text (p.id) }, { "name", text (p.name) }, { "min", p.min }, { "max", p.max }, { "def", shown (*o.p.parameters().getParameter (text (p.id))) } }));
    juce::Array<juce::var> intervals;
    for (int i = 0; i <= 6; ++i) intervals.add (ui::railo::spoken (ui::railo::harmony, i / 6.0));
    const auto all = o.p.boards().all();
    const auto boards = array (all, [&] (const Boards::Entry& e) { return boardOf (o, e); });

    const auto data = object ({
        { "version", JucePlugin_VersionString }, { "pedals", pedals }, { "params", params }, { "numParams", o.p.getParameters().size() },
        { "amps", menuOf (ParamId::AmpModel) }, { "cabinets", menuOf (ParamId::CabModel) }, { "mics", menuOf (ParamId::CabMic) },
        { "ampHelp", amp }, { "cabinetHelp", cabinet }, { "intervals", intervals }, { "usual", usualOf (o.p) },
        { "categories", array (boardCategories(), [] (std::string_view c) { return juce::var (text (c)); }) }, { "boards", boards },
        { "usualCategory", Boards::usualCategory }, { "boardEnd", text (kBoardFileEnd) },
        { "mostPedals", kMaxOnBoard }, { "copies", kPedalCopies }, { "versions", Versions::count },
        { "mostInputDb", InputStep::kMostDb }, { "ownCabinetMs", juce::roundToInt (1000 * OwnCabinet::maxSeconds) },
        { "ownAmpKeptMb", static_cast<int> (OwnCapture::largestKept >> 20) }, { "ownAmpMostMb", static_cast<int> (kLargestCapture >> 20) },
        { "latency48", o.p.getLatencySamples() }, { "app", theApp (scratch) } });
    if (! folder.getChildFile ("manual-data.json").replaceWithText (juce::JSON::toString (data), false, false, "\n")) throw std::runtime_error ("the data can't be written");
    std::cout << pedalTable().size() << " pedals, " << all.size() << " boards, " << pictures.getNumberOfChildFiles (juce::File::findFiles) << " pictures\n";
}

} // namespace

int main (int argc, char** argv)
{
    if (argc != 2) { std::cerr << "poljin_manual_dump <folder>\n"; return 2; }
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("poljin-manual", {}, false);
    folder.createDirectory();
    scratch.createDirectory();
    int result = 0;
    try { dump (folder, scratch); }
    catch (const std::exception& e) { std::cerr << "poljin_manual_dump: " << e.what() << "\n"; result = 1; }
    scratch.deleteRecursively();
    return result;
}
