// The plugin without a host: what it saves, how it bypasses, and that its window opens.
#include "../AllocationCounter.h"
#include "../Test.h"
#include "../Tools.h"
#include "plugin/PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Remembered.h"
#include "ui/Window.h"
#include <BoardData.h>
#include "measure/Measure.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <set>
#include <thread>

using namespace poljin;
using namespace testtools;

namespace {

constexpr int kAmpLamp[] { 177, 74 };

void set (PluginProcessor& p, const char* id, float plain)
{
    auto* parameter = p.parameters().getParameter (id);
    if (parameter == nullptr) throw std::runtime_error (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
}

juce::AudioBuffer<float> through (PluginProcessor& p, const Buffer& x, int block = 256)
{
    juce::AudioBuffer<float> out (2, static_cast<int> (x.size()));
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, x.data(), out.getNumSamples());
    juce::MidiBuffer midi;
    for (int at = 0; at < out.getNumSamples(); at += block)
    {
        float* channels[] { out.getWritePointer (0, at), out.getWritePointer (1, at) };
        juce::AudioBuffer<float> part (channels, 2, juce::jmin (block, out.getNumSamples() - at));
        p.processBlock (part, midi);
    }
    return out;
}

bool same (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < 2; ++c)
        if (! std::equal (a.getReadPointer (c), a.getReadPointer (c) + a.getNumSamples(), b.getReadPointer (c))) return false;
    return true;
}

/** The plugin's own board with a map of quick knobs that a test can set. */
struct Mapped final : BoardModel, private juce::ChangeListener
{
    Mapped (BoardModel& b, QuickMap m) : board (b), map (std::move (m)) { board.addChangeListener (this); }
    ~Mapped() override { board.removeChangeListener (this); }
    BoardOrder order() const override { return board.order(); }
    bool setOrder (const BoardOrder& o) override { return board.setOrder (o); }
    bool canUndo() const override { return board.canUndo(); }
    bool canRedo() const override { return board.canRedo(); }
    void undo() override { board.undo(); }
    void redo() override { board.redo(); }
    juce::AudioProcessorValueTreeState& parameters() override { return board.parameters(); }
    QuickMap quick() const override { return map; }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sendSynchronousChangeMessage(); }
    BoardModel& board;
    QuickMap map;
};

/** A plugin with its window open. */
struct Opened
{
    explicit Opened (const char* order, int w = ui::Window::width, int h = ui::Window::height, const QuickMap* map = nullptr)
    {
        p.board().setOrder (board (order));
        if (map != nullptr) mapped = std::make_unique<Mapped> (p.board(), *map);
        window.reset (map != nullptr ? new ui::Window (p, *mapped, { p.ownCabinet(), p.ownAmp() }, p.guitar(), p.boards()) : dynamic_cast<ui::Window*> (p.createEditor()));
        window->setVisible (true); // or nothing is found under a point
        window->setSize (w, h);
        settle();
    }
    ~Opened() { p.editorBeingDeleted (window.get()); }

    ui::PedalsView& pedals() { return window->pedals(); }
    void settle() { p.board().dispatchPendingMessages(); for (int i = 0; i < 100; ++i) pedals().advance (0.05); }
    juce::RangedAudioParameter& parameter (const juce::String& id) { return *p.parameters().getParameter (id); }
    float plain (const juce::String& id) { return parameter (id).convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (parameter (id)).getValue()); }
    void save (const juce::File& file)
    {
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (picture(), stream);
    }
    juce::Image picture() { return window->createComponentSnapshot (window->getLocalBounds()); }

    PluginProcessor p;
    std::unique_ptr<Mapped> mapped;
    std::unique_ptr<ui::Window> window;
};

const QuickMap someMap { { { { "ped_pakkanen_1_drive", 0.4f }, { "amp_gain", 0.2f } }, { { "amp_bass", 0.3f }, { "ped_paine_1_blend", -0.2f } },
                           { { "amp_treble", 0.3f }, { "amp_presence", 0.2f }, { "ped_pakkanen_1_tone", 0.2f } }, {}, { { "ped_kaiku_1_blend", 0.3f }, { "ped_usva_1_blend", 0.5f } } } };

/** What the amp, the cabinet and 12 pedals together can be set to: every type is on one of the two. */
constexpr const char* fullBoards[] { "routa.1 paine.1 isku.1 pakkanen.1 ahjo.1 halla.1 | railo.1 kide.1 avanto.1 tuisku.1 revontuli.1 napa.1",
                                     "paine.2 napa.2 | kaiku.1 kaiku.2 usva.1 usva.2 revontuli.2 tuisku.2 avanto.2 railo.2 halla.2 pakkanen.2",
                                     "routa.2 isku.2 ahjo.2 kide.2 hoyry.1 | jarvenjaa.1 kaamos.1 kantele.1 hoyry.2 jarvenjaa.2 kaamos.2 kantele.2" };

void eachIn (juce::Component& c, const std::function<void (juce::Component&)>& f)
{
    for (auto* child : c.getChildren()) { f (*child); eachIn (*child, f); }
}

/** With the keys, a mouse button or neither. */
juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> from, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 0, 0, 0, 0, 0, &c, &c, {}, from, {}, 1, at != from };
}

ui::MenuSwitch* menuFor (juce::Component& in, const juce::RangedAudioParameter& p)
{
    ui::MenuSwitch* found = nullptr;
    eachIn (in, [&] (juce::Component& c) { if (auto* m = dynamic_cast<ui::MenuSwitch*> (&c); m != nullptr && m->reached()[0] == &p) found = m; });
    return found;
}

} // namespace

int runTests (int, char**); // tests/main.cpp
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juce;
    const juce::TemporaryFile settings (".settings"); // and never this person's own
    ui::remembered::file() = settings.getFile();
    return runTests (argc, argv);
}

TEST ("plugin", "a project that is saved and opened again sounds the same")
{
    const auto x = guitar (4);
    PluginProcessor a;
    a.board().setOrder (board ("pakkanen.1 paine.2 | kaiku.1 usva.1"));
    set (a, "ped_pakkanen_1_mode", 1);
    set (a, "ped_pakkanen_1_drive", 0.83f);
    set (a, "ped_kaiku_1_repeats", 0.61f);
    set (a, "amp_model", 2);
    set (a, "cab_model", 8);
    set (a, "input_gain", 3.3f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    PluginProcessor b;
    b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (a.board().order() == b.board().order());
    for (auto* p : { &a, &b }) { p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256); }
    CHECK (same (through (a, x), through (b, x)));
    b.setStateInformation ("nonsense", 8); // is passed over
    CHECK (a.board().order() == b.board().order());
}

TEST ("plugin", "undo and redo of the order")
{
    PluginProcessor p;
    p.board().setOrder (board ("routa.1 |"));
    p.board().setOrder (board ("routa.1 ahjo.1 |"));
    p.board().undo();
    CHECK (p.board().order() == board ("routa.1 |") && p.board().canRedo());
    p.board().redo();
    CHECK (p.board().order() == board ("routa.1 ahjo.1 |") && ! p.board().canRedo());
}

TEST ("plugin", "bypassed, it is a wire that is as late as the plugin")
{
    const auto x = guitar (2);
    PluginProcessor p;
    p.board().setOrder (board ("halla.1 | usva.1"));
    set (p, "bypass", 1);
    p.setRateAndBufferSizeDetails (48000, 256);
    p.prepareToPlay (48000, 256);
    const auto out = through (p, x);
    const auto late = static_cast<std::size_t> (p.getLatencySamples());
    int differ = 0;
    for (std::size_t i = late; i < x.size(); ++i) differ += ! juce::exactlyEqual (out.getSample (0, static_cast<int> (i)), x[i - late]);
    CHECK_NEAR ("samples that differ", differ, 0, 0);
}

TEST ("plugin", "when a bypass ends nothing of before it is heard")
{
    // With only what stands behind the amp, whose own rest is not silent: the last blocks of a long bypass and of one that is
    // shorter than the emptying takes.
    const auto x = guitar (2);
    for (const int bypassed : { 1, 400 })
    {
        PluginProcessor p, fresh;
        for (auto* q : { &p, &fresh })
        {
            q->board().setOrder (board ("| kaiku.1 usva.1 kaiku.2 usva.2"));
            set (*q, "amp_on", 0);
            set (*q, "cab_on", 0);
            set (*q, "ped_kaiku_1_voice", 1);
            set (*q, "ped_usva_1_mode", 2);
            q->setRateAndBufferSizeDetails (48000, 64);
            q->prepareToPlay (48000, 64);
        }
        through (p, x, 64);
        const Buffer silence (static_cast<std::size_t> (64 * bypassed) + 1024);
        CHECK (through (p, Buffer (4800), 64).getRMSLevel (0, 2400, 2400) > 1e-4f); // it rings
        set (p, "bypass", 1);
        through (p, silence, 64);
        set (p, "bypass", 0);
        const auto after = through (p, Buffer (48000), 64);
        CHECK (after.getMagnitude (0, after.getNumSamples()) < 1e-6f);
        // And it plays again
        const auto a = through (p, x, 64), b = through (fresh, x, 64);
        CHECK_NEAR ("level after the bypass against a new one, dB", juce::Decibels::gainToDecibels (a.getRMSLevel (0, 0, a.getNumSamples()) / b.getRMSLevel (0, 0, b.getNumSamples())), 0, 0.5);
    }
}

TEST ("plugin", "the host is told how long the board rings")
{
    PluginProcessor p;
    p.board().setOrder (board ("pakkanen.1 | napa.1"));
    CHECK (juce::exactlyEqual (p.getTailLengthSeconds(), 0.0));
    p.board().setOrder (board ("pakkanen.1 | kaiku.1 usva.1"));
    set (p, "ped_usva_1_mode", 2);
    set (p, "ped_usva_1_decay", 1);
    CHECK_NEAR ("Plate at its longest, s", p.getTailLengthSeconds(), 31.5, 0.5);
    set (p, "ped_usva_1_on", 0);
    CHECK_NEAR ("switched off, the delay is left, s", p.getTailLengthSeconds(), 6, 3);
    set (p, "ped_kaiku_1_voice", 1);
    set (p, "ped_kaiku_1_repeats", 1);
    CHECK (std::isinf (p.getTailLengthSeconds()));
    p.board().setOrder (board ("| usva.2"));
    CHECK (p.getTailLengthSeconds() < 3);
    set (p, "ped_usva_2_mode", 1);
    CHECK (std::isinf (p.getTailLengthSeconds()));
}

TEST ("plugin", "playing allocates nothing, whatever the block size")
{
    PluginProcessor p;
    p.board().setOrder (board ("pakkanen.1 railo.1 | revontuli.1 kaiku.1 usva.1"));
    p.setRateAndBufferSizeDetails (48000, 64);
    p.prepareToPlay (48000, 64);
    juce::AudioBuffer<float> audio (2, 500); // more than was prepared
    audio.clear();
    juce::MidiBuffer midi;
    int count = 0;
    for (int i = 0; i < 2000; ++i)
    {
        juce::AudioBuffer<float> part (audio.getArrayOfWritePointers(), 2, i % 500);
        const AllocationCounter counter;
        p.processBlock (part, midi);
        count += counter.count();
    }
    CHECK_NEAR ("allocations", count, 0, 0);
}

TEST ("plugin", "a menu keeps its place in a host's automation however long it grows")
{
    PluginProcessor p;
    for (auto* each : p.inOrder())
        if (dynamic_cast<juce::AudioParameterInt*> (each) != nullptr) CHECK (each->getNumSteps() == kMenuPlaces);
    auto* mode = p.parameters().getParameter ("ped_pakkanen_1_mode");
    CHECK (mode->getText (menuValue (1), 32) == "Bite" && mode->getText (1.0f, 32) == mode->getText (menuValue (pedalInfo (PedalType::Pakkanen).menus[0].count - 1), 32));
}

/** POLJIN_PICTURES=<folder> keeps what the window looks like. */
TEST ("plugin", "the window opens, and draws at its smallest and at twice its size")
{
    PluginProcessor p;
    p.board().setOrder (board (juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURE_BOARD", "routa.1 paine.1 pakkanen.1 | kaiku.1 usva.1").toStdString()));
    for (const auto& [w, h] : { std::pair { 900, 560 }, std::pair { ui::Window::width, ui::Window::height }, std::pair { 2 * ui::Window::width, 2 * ui::Window::height } })
    {
        const std::unique_ptr<juce::AudioProcessorEditor> window (p.createEditor());
        window->setSize (w, h);
        const auto picture = window->createComponentSnapshot (window->getLocalBounds());
        std::set<juce::uint32> colors;
        for (int x = 0; x < picture.getWidth(); x += 7) for (int y = 0; y < picture.getHeight(); y += 7) colors.insert (picture.getPixelAt (x, y).getARGB());
        CHECK (colors.size() > 50);
        if (const auto folder = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); folder.isNotEmpty())
        {
            const auto file = juce::File (folder).getChildFile ("window-" + juce::String (w) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (picture, stream);
        }
        p.editorBeingDeleted (window.get());
    }
}

TEST ("plugin", "the amp's lamp is where tests/plugin/FlHost.cpp clicks it")
{
    Opened o ("|");
    auto* lamp = dynamic_cast<ui::Lamp*> (o.window->getComponentAt (kAmpLamp[0], kAmpLamp[1]));
    CHECK (lamp != nullptr && lamp->reached()[0] == &o.parameter ("amp_on"));
}

TEST ("plugin", "every parameter has a control that can be clicked, focused and heard of")
{
    for (const auto* order : fullBoards)
    {
        Opened o (order, 900, 560);
        std::set<const juce::RangedAudioParameter*> reached;
        for (int place = 0; place <= ui::lastPlace (o.p.board().order()); ++place)
            CHECK (o.pedals().tileAt (place) != nullptr && o.pedals().tileAt (place)->getTitle().isNotEmpty());
        eachIn (*o.window, [&] (juce::Component& c)
        {
            auto* control = dynamic_cast<ui::Reaches*> (&c);
            if (control == nullptr) return;
            const auto middle = o.window->getLocalPoint (&c, c.getLocalBounds().getCentre());
            const auto* hit = o.window->getComponentAt (middle);
            const bool ok = hit == &c && c.isEnabled() && c.getTitle().isNotEmpty() && (c.isAccessible());
            if (! ok) std::cout << "    " << c.getTitle() << " is hidden or has no name\n";
            CHECK (ok);
            for (const auto* p : control->reached()) if (ok) reached.insert (p);
        });
        const auto stand = o.p.board().order();
        for (const auto& i : paramTable())
        {
            const juce::String id = ui::text (i.id);
            if (id == "bypass") continue;
            if (reached.count (&o.parameter (id)) == 0) std::cout << "    " << id << " can't be reached\n";
            CHECK (reached.count (&o.parameter (id)) == 1);
        }
        for (const auto& i : pedalParams())
        {
            if (! stands (stand, i.pedal)) continue;
            if (i.kind == PedalParam::Kind::Menu && pedalInfo (i.pedal.type).menus[static_cast<std::size_t> (i.slot - kMaxKnobs)].count < 2) continue; // one place: nothing to choose
            if (reached.count (&o.parameter (i.id)) == 0) std::cout << "    " << i.id << " can't be reached\n";
            CHECK (reached.count (&o.parameter (i.id)) == 1);
        }
    }
}

TEST ("plugin", "Tab goes through every control of the chosen tile")
{
    Opened o (fullBoards[1]);
    for (int place = 0; place <= ui::lastPlace (o.p.board().order()); ++place)
    {
        o.pedals().choose (place);
        for (int other = 0; other <= ui::lastPlace (o.p.board().order()); ++other)
            for (auto* c : o.pedals().tileAt (other)->getChildren())
                CHECK (c->getWantsKeyboardFocus() == (other == place));
    }
}

TEST ("plugin", "no text is cut off or too small at the smallest size, whatever is set")
{
    float smallest = 100;
    for (const auto* order : fullBoards)
    {
        Opened o (order, 900, 560);
        std::vector<ui::Written> all;
        ui::written = &all;
        // Every menu goes through all of its places at once, with knobs at both ends and lamps on and off.
        for (int place = 0; place < 9; ++place)
        {
            eachIn (*o.window, [&] (juce::Component& c)
            {
                if (auto* m = dynamic_cast<ui::MenuSwitch*> (&c)) m->choose (place % static_cast<int> (m->places().size()));
                else if (auto* s = dynamic_cast<juce::Slider*> (&c)) s->setValue (place % 3 == 0 ? s->getMinimum() : place % 3 == 1 ? s->getMaximum() : s->proportionOfLengthToValue (0.88), juce::sendNotificationSync);
                else if (auto* l = dynamic_cast<ui::Lamp*> (&c)) l->setToggleState (place % 4 != 3, juce::sendNotificationSync);
            });
            o.picture();
        }
        // and every line of help
        eachIn (*o.window, [&] (juce::Component& c)
        {
            if (! c.isVisible() || c.findParentComponentOfClass<ui::PedalsView>() == nullptr) return;
            c.mouseEnter (mouse (c, {}, {}, {}));
            auto* tile = c.findParentComponentOfClass<ui::Tile>();
            if (tile != nullptr) static_cast<ui::Tile::Hand&> (o.pedals()).hover (tile, c.getHelpText());
            o.picture();
        });
        // Whatever Railo's words are in its other modes.
        for (const int mode : { 0, 1 })
            for (const char* copy : { "1", "2" })
            {
                set (o.p, (juce::String ("ped_railo_") + copy + "_mode").toRawUTF8(), static_cast<float> (mode));
                auto* tile = o.pedals().tileOf ({ PedalType::Railo, copy[0] - '0' });
                if (tile == nullptr) continue;
                for (auto* c : tile->getChildren()) { static_cast<ui::Tile::Hand&> (o.pedals()).hover (tile, c->getHelpText()); o.picture(); }
            }
        // and what lies over the board
        auto& panel = o.window->inputPanel();
        panel.start();
        o.picture();
        for (int i = 0; i < 20; ++i) { panel.update (1); o.picture(); }
        CHECK (panel.shows() == ui::InputPanel::Shows::Unheard);
        set (o.p, "tuner", 1);
        o.picture();
        set (o.p, "bypass", 1);
        o.picture();
        ui::written = nullptr;
        CHECK (all.size() > 500);
        std::set<juce::String> cut;
        for (const auto& w : all)
        {
            smallest = std::min (smallest, w.size * 900.0f / static_cast<float> (ui::Window::width));
            if (w.needed > w.room + 0.01f) cut.insert (w.text + ": needs " + juce::String (w.needed, 1) + ", has " + juce::String (w.room, 1));
        }
        for (const auto& c : cut) std::cout << "    cut off: " << c << "\n";
        CHECK (cut.empty());
    }
    CHECK_NEAR ("the smallest letters at 900x560, in pixels", smallest, 9.9, 0.2);
}

TEST ("plugin", "nothing overlaps with 12 pedals")
{
    for (const auto* order : fullBoards)
        for (const auto& [w, h] : { std::pair { 900, 560 }, std::pair { 1180, 740 }, std::pair { 2400, 760 }, std::pair { 900, 1200 } })
        {
            Opened o (order, w, h);
            const int last = ui::lastPlace (o.p.board().order());
            const auto free = o.pedals().getLocalBounds().withBottom (o.pedals().shelfBounds().getY());
            for (int a = 0; a <= last; ++a)
            {
                auto& tile = *o.pedals().tileAt (a);
                CHECK (free.contains (tile.getBounds()));
                CHECK (tile.getBounds().getCentre() == o.pedals().placeCentre (a));
                for (int b = 0; b < a; ++b) CHECK (! tile.getBounds().intersects (o.pedals().tileAt (b)->getBounds()));
                const auto& in = tile.getChildren();
                for (int i = 0; i < in.size(); ++i)
                {
                    CHECK (tile.getLocalBounds().contains (in[i]->getBounds()));
                    for (int k = 0; k < i; ++k)
                    {
                        const bool mics = dynamic_cast<ui::MicControl*> (in[i]) != nullptr && dynamic_cast<ui::MicControl*> (in[k]) != nullptr; // may meet
                        if (! mics && in[i]->getBounds().intersects (in[k]->getBounds())) std::cout << "    " << in[i]->getTitle() << " lies on " << in[k]->getTitle() << "\n";
                        CHECK (mics || ! in[i]->getBounds().intersects (in[k]->getBounds()));
                    }
                }
            }
        }
}

TEST ("plugin", "the cabinet stays right after the amp, and nothing gets between them")
{
    Opened o ("routa.1 pakkanen.1 | kaiku.1");
    const auto before = o.p.board().order();
    auto check = [&] (int amp)
    {
        o.settle();
        CHECK (o.pedals().tileAt (amp)->stand == ui::Stand::Amp && o.pedals().tileAt (amp + 1)->stand == ui::Stand::Cabinet);
        CHECK (o.pedals().tileAt (amp)->getBounds().getCentre() == o.pedals().placeCentre (amp) && o.pedals().tileAt (amp + 1)->getBounds().getCentre() == o.pedals().placeCentre (amp + 1));
    };
    check (2);
    for (int place = -1; place < 8; ++place)
    {
        const auto next = ui::placed (before, { PedalType::Paine, 1 }, place);
        CHECK (next && isValid (*next) && ui::pedalAt (*next, ui::placeOf (*next, { PedalType::Paine, 1 })) == (PedalId { PedalType::Paine, 1 }));
    }
    // With the keys over both of them and back.
    const auto right = juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys::commandModifier, 0), left = juce::KeyPress (juce::KeyPress::leftKey, juce::ModifierKeys::commandModifier, 0);
    o.pedals().choose (1);
    o.pedals().keyPressed (right);
    CHECK (o.p.board().order() == board ("routa.1 | pakkanen.1 kaiku.1") && o.pedals().chosenPlace() == 3);
    check (1);
    o.pedals().keyPressed (left);
    CHECK (o.p.board().order() == before && o.pedals().chosenPlace() == 1);
    check (2);
    // Return is the lamp of whatever is chosen.
    o.pedals().choose (3);
    o.pedals().keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    CHECK (o.plain ("cab_on") < 0.5f && o.plain ("amp_on") > 0.5f);
}

TEST ("plugin", "a pedal that is dragged lands where the gap was")
{
    Opened o ("routa.1 pakkanen.1 | kaiku.1");
    auto& tile = *o.pedals().tileAt (0);
    const juce::Point<float> grip { 30, 30 };
    for (const auto& [over, order] : { std::pair { 3, "pakkanen.1 | routa.1 kaiku.1" }, std::pair { 0, "routa.1 pakkanen.1 | kaiku.1" } })
    {
        tile.mouseDown (mouse (tile, grip, grip));
        for (int i = 0; i < 3; ++i) // the tile follows, so the pointer's place on it stays the same
        {
            const auto to = tile.getLocalPoint (&o.pedals(), o.pedals().placeCentre (over).toFloat()) - juce::Point<float> (ui::Tile::width / 2 - 30, ui::Tile::height / 2 - 30);
            tile.mouseDrag (mouse (tile, i == 0 ? to + juce::Point<float> (1, 1) : to, grip));
        }
        CHECK (o.pedals().isDragging());
        const int gap = o.pedals().landing();
        tile.mouseUp (mouse (tile, grip, grip));
        o.settle();
        CHECK (o.p.board().order() == board (order) && ui::placeOf (o.p.board().order(), { PedalType::Routa, 1 }) == gap);
    }
}

TEST ("plugin", "menus show and set the place that the engine hears")
{
    Opened o ("paine.1 | kaiku.1 usva.1");
    for (const char* id : { "ped_usva_1_mode", "ped_kaiku_1_mode", "ped_kaiku_1_voice", "cab_mic", "cab_mic2" })
    {
        auto* m = menuFor (*o.window, o.parameter (id));
        CHECK (m != nullptr);
        if (m == nullptr) continue;
        const int first = juce::roundToInt (o.plain (id)), n = static_cast<int> (m->places().size());
        CHECK (m->opensList() == (n > 3)); // up to three places a click steps, more open a list
        for (int i = 1; i <= n; ++i)
        {
            if (m->opensList()) m->choose ((first + i) % n);
            else m->clicked();
            CHECK (juce::roundToInt (o.plain (id)) == (first + i) % n && m->index() == (first + i) % n);
            CHECK (m->getTitle().endsWith (o.parameter (id).getCurrentValueAsText()));
        }
    }
    // The amp's and the cabinet's offer only what is built, by its own number.
    for (const auto& [which, id] : { std::pair { ParamId::AmpModel, "amp_model" }, std::pair { ParamId::CabModel, "cab_model" } })
    {
        auto* m = menuFor (*o.window, o.parameter (id));
        CHECK (m != nullptr && m->opensList());
        if (m == nullptr) continue;
        for (int i = 0; i < static_cast<int> (m->places().size()); ++i)
        {
            m->choose (i);
            CHECK (menuReady (which, juce::roundToInt (o.plain (id))) && m->index() == i);
        }
    }
    CHECK (juce::roundToInt (o.plain ("cab_model")) == static_cast<int> (CabinetKind::Own));
    const auto list = menuFor (*o.window, o.parameter ("cab_model"))->list();
    juce::PopupMenu::MenuItemIterator items (list);
    bool own = false;
    while (items.next()) own = own || items.getItem().text.startsWith ("Load your own");
    CHECK (own);
}

TEST ("plugin", "a menu with more than three places opens a list")
{
    PluginProcessor p;
    auto& parameter = *p.parameters().getParameter ("ped_pakkanen_1_mode");
    std::vector<ui::MenuSwitch::Place> places;
    for (int i = 0; i < 8; ++i) places.push_back ({ i, "Mode " + juce::String (i + 1) });
    ui::MenuSwitch m (parameter, places, "Pakkanen mode");
    CHECK (m.opensList());
    m.choose (6);
    juce::PopupMenu list; // a real one needs a window manager, and a test machine has none
    m.show = [&] (juce::PopupMenu shown) { list = shown; };
    m.clicked();
    CHECK (m.index() == 6);
    int count = 0, ticked = -1;
    for (juce::PopupMenu::MenuItemIterator items (list); items.next(); ++count) if (items.getItem().isTicked) ticked = count;
    CHECK (count == 8 && ticked == 6);
    m.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
    CHECK (m.index() == 7);
    m.keyPressed (juce::KeyPress (juce::KeyPress::downKey)); // the end
    CHECK (m.index() == 7);
}

TEST ("plugin", "the microphones are moved by hand and by keys")
{
    Opened o ("|");
    for (int i = 0; i < 2; ++i)
    {
        const juce::String across = i == 0 ? "cab_position" : "cab_position2", away = i == 0 ? "cab_distance" : "cab_distance2";
        auto& mic = o.pedals().cabinet().mic (i);
        const auto was = mic.getBounds().getCentre();
        const juce::Point<float> grip { 14, 14 };
        mic.mouseDown (mouse (mic, grip, grip));
        mic.mouseDrag (mouse (mic, grip + juce::Point<float> (20, 10), grip));
        mic.mouseUp (mouse (mic, grip, grip));
        CHECK ((mic.getBounds().getCentre() - was).getDistanceFrom ({ 20, 10 }) <= 1);
        const float x = o.plain (across), y = o.plain (away);
        CHECK (x > (i == 0 ? 0.3f : 0.6f) && y > (i == 0 ? 0.25f : 0.4f));
        for (const auto key : { juce::KeyPress::leftKey, juce::KeyPress::upKey }) mic.keyPressed (juce::KeyPress (key));
        CHECK (std::abs (o.plain (across) - x + 0.05f) < 1e-4f && std::abs (o.plain (away) - y + 0.05f) < 1e-4f);
        mic.mouseDown (mouse (mic, grip, grip)); // far past the edge
        mic.mouseDrag (mouse (mic, grip + juce::Point<float> (900, 900), grip));
        mic.mouseUp (mouse (mic, grip, grip));
        CHECK (o.plain (across) >= 1.0f && o.plain (away) >= 1.0f && mic.getParentComponent()->getLocalBounds().contains (mic.getBounds()));
        mic.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        CHECK (mic.getBounds().getCentre() == was);
        int spoken = 0;
        for (auto* c : mic.getChildren()) if (const auto handler = c->createAccessibilityHandler()) spoken += c->getTitle().isNotEmpty() && handler->getValueInterface() != nullptr;
        CHECK (spoken == 2);
    }
}

TEST ("plugin", "what does nothing in a cabinet is dim, and only there")
{
    Opened o ("|");
    auto& cabinet = o.pedals().cabinet();
    auto* kind = menuFor (cabinet, o.parameter ("cab_mic"));
    auto* kind2 = menuFor (cabinet, o.parameter ("cab_mic2"));
    set (o.p, "cab_blend", 0.5f);
    for (int i = 0; i < kNumCabinets; ++i)
    {
        set (o.p, "cab_model", static_cast<float> (i));
        if (! menuReady (ParamId::CabModel, i)) continue;
        const bool mics = i != static_cast<int> (CabinetKind::Own);
        CHECK (kind->isDim() != mics && kind2->isDim() != mics && cabinet.mic (1).isDim() != mics);
        CHECK (cabinet.mic (0).isDim() == (i == static_cast<int> (CabinetKind::Own)));
    }
    set (o.p, "cab_model", 1);
    set (o.p, "cab_blend", 0); // the second one is silent
    CHECK (kind2->isDim() && cabinet.mic (1).isDim() && ! kind->isDim());
    set (o.p, "cab_blend", 0.5f);
    set (o.p, "cab_on", 0);
    CHECK (kind->isDim() && cabinet.mic (0).isDim());
}

TEST ("plugin", "the shelf and the tiles say what a pedal is")
{
    Opened o ("pakkanen.1 |");
    auto& view = o.pedals();
    static_cast<ui::Tile::Hand&> (view).hover (view.tileAt (0), {});
    CHECK (view.shownHint() == "Pakkanen (Overdrive): " + ui::text (pedalInfo (PedalType::Pakkanen).job));
    auto& card = view.shelfCard (PedalType::Kaiku);
    card.mouseEnter (mouse (card, {}, {}, {}));
    CHECK (view.shownHint() == "Kaiku (Delay): " + ui::text (pedalInfo (PedalType::Kaiku).job));
    std::vector<ui::Written> all;
    ui::written = &all;
    o.picture();
    ui::written = nullptr;
    CHECK (std::any_of (all.begin(), all.end(), [] (const ui::Written& w) { return w.text == "Overdrive"; }));
}

/** A string of a guitar, more or less: a few partials. */
static Buffer note (double hz, double seconds, double rate = 48000, double level = 0.2)
{
    Buffer x (static_cast<std::size_t> (seconds * rate));
    for (std::size_t i = 0; i < x.size(); ++i)
        for (int k = 1; k <= 4; ++k) x[i] += static_cast<float> (level / k * std::sin (2 * juce::MathConstants<double>::pi * hz * k * static_cast<double> (i) / rate));
    return x;
}

static double cents (double hz, double by) { return hz * std::exp2 (by / 1200); }

/** Plays, while the window's clock runs beside it. */
static juce::AudioBuffer<float> playTo (Opened& o, const Buffer& x)
{
    juce::AudioBuffer<float> all (2, static_cast<int> (x.size()));
    for (std::size_t at = 0; at < x.size(); at += 1920)
    {
        const Buffer part (x.begin() + static_cast<std::ptrdiff_t> (at), x.begin() + static_cast<std::ptrdiff_t> (std::min (x.size(), at + 1920)));
        const auto out = through (o.p, part);
        for (int c = 0; c < 2; ++c) all.copyFrom (c, static_cast<int> (at), out, c, 0, out.getNumSamples());
        o.window->tuner().update (0.04);
        o.window->inputPanel().update (0.04);
    }
    return all;
}

static void prepare (Opened& o, double rate = 48000) { o.p.setRateAndBufferSizeDetails (rate, 256); o.p.prepareToPlay (rate, 256); }

static void keep (Opened& o, const char* name)
{
    if (const auto folder = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); folder.isNotEmpty()) o.save (juce::File (folder).getChildFile (name));
}

TEST ("plugin", "the tuner shows the note, how far it is off, and when it is in tune")
{
    Opened o ("pakkanen.1 |", 900, 560);
    prepare (o);
    auto& tuner = o.window->tuner();
    CHECK (! tuner.isVisible() && ! tuner.isRunning() && o.pedals().isVisible());
    o.window->tunerButton().setToggleState (true, juce::sendNotificationSync);
    CHECK (o.plain ("tuner") > 0.5f && tuner.isVisible() && tuner.isRunning() && ! o.pedals().isVisible() && ! o.window->setInputButton().isEnabled());
    playTo (o, Buffer (9600));
    CHECK (! tuner.shown().playing);
    keep (o, "tuner-waiting.png");

    struct Case { double hz, off; const char* note; int octave; bool good; const char* words; };
    for (const auto& c : { Case { 110, -12, "A", 2, false, "12 cents flat" }, Case { 82.4069, 2, "E", 2, true, "In tune" }, Case { 329.6276, 21, "E", 4, false, "21 cents sharp" },
                           Case { 233.0819, 0, "A#", 3, true, "In tune" }, Case { 61.7354, -5, "B", 1, false, "5 cents flat" } })
    {
        const auto out = playTo (o, note (cents (c.hz, c.off), 1));
        const auto& s = tuner.shown();
        CHECK (s.playing && s.note == c.note && s.octave == c.octave && s.inTune == c.good && s.words == c.words);
        CHECK_NEAR (c.note, s.cents, c.off, 0.6);
        CHECK (out.getMagnitude (24000, 24000) < 1e-6f && s.silence.contains ("silent"));
        CHECK (tuner.getTitle().contains (c.words));
        keep (o, ("tuner-" + juce::String (c.note).replace ("#", "sharp") + juce::String (c.octave) + ".png").toRawUTF8());
        playTo (o, Buffer (24000));
        CHECK (! tuner.shown().playing);
    }
    // In tune is said without any color: more words, and other shapes.
    playTo (o, note (110, 1));
    CHECK (tuner.shown().playing);
    for (int i = 0; i < 20; ++i) tuner.update (0.04); // the host has stopped
    CHECK (! tuner.shown().playing);
}

TEST ("plugin", "the tuner closes by its button, Esc and Close, and then reads no more")
{
    Opened o ("|");
    const juce::KeyPress escape (juce::KeyPress::escapeKey);
    int gestures = 0;
    struct Count final : juce::AudioProcessorListener
    {
        explicit Count (int& n) : count (n) {}
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++count; }
        int& count;
    } listener (gestures);
    o.p.addListener (&listener);
    const std::function<void()> ways[] { [&] { o.window->tunerButton().setToggleState (false, juce::sendNotificationSync); },
                                         [&] { CHECK (o.window->keyPressed (escape)); }, [&] { o.window->tuner().closeButton().onClick(); } };
    for (const auto& close : ways)
    {
        set (o.p, "tuner", 1); // by the host
        CHECK (o.window->tuner().isVisible() && o.window->tunerButton().getToggleState());
        CHECK (o.window->getComponentAt (o.window->getWidth() / 2, o.window->getHeight() / 2) == &o.window->tuner());
        gestures = 0;
        close();
        CHECK (o.plain ("tuner") < 0.5f && ! o.window->tuner().isVisible() && ! o.window->tuner().isRunning() && o.pedals().isVisible() && gestures == 1);
    }
    CHECK (! o.window->keyPressed (escape)); // the host may have it
    o.p.removeListener (&listener);
}

TEST ("plugin", "bypassed, the sound goes through and the tuner still reads")
{
    Opened o ("halla.1 |", 900, 560);
    prepare (o);
    set (o.p, "tuner", 1);
    set (o.p, "bypass", 1);
    playTo (o, Buffer (9600));
    const auto x = note (cents (146.8324, -8), 1);
    const auto out = playTo (o, x);
    const auto& s = o.window->tuner().shown();
    CHECK (s.playing && s.note == "D" && s.octave == 3 && s.words == "8 cents flat" && s.silence.contains ("goes through"));
    const auto late = static_cast<std::size_t> (o.p.getLatencySamples());
    int differ = 0;
    for (std::size_t i = late; i < x.size(); ++i) differ += ! juce::exactlyEqual (out.getSample (0, static_cast<int> (i)), x[i - late]);
    CHECK_NEAR ("samples that differ", differ, 0, 0);
    // And back: the engine's own tuner takes over, and the output is silent.
    set (o.p, "bypass", 0);
    playTo (o, Buffer (24000));
    const auto after = playTo (o, note (cents (196, 6), 1));
    CHECK (s.playing && s.note == "G" && s.words == "6 cents sharp" && s.silence.contains ("silent") && after.getMagnitude (24000, 24000) < 1e-6f);
    // The input step listens in bypass as well.
    set (o.p, "tuner", 0);
    set (o.p, "bypass", 1);
    playTo (o, Buffer (9600));
    o.window->inputPanel().start();
    auto strummed = note (110, 6); // a stroke every half second, for a tone that stands still isn't a guitar
    for (std::size_t i = 0; i < strummed.size(); ++i) strummed[i] *= static_cast<float> (std::exp (-static_cast<double> (i % 24000) / 9600));
    playTo (o, strummed);
    CHECK (o.window->inputPanel().shows() == ui::InputPanel::Shows::Done);
}

TEST ("plugin", "the tuner view stays open and right while the sample rate changes")
{
    Opened o ("pakkanen.1 | usva.1");
    prepare (o);
    set (o.p, "tuner", 1);
    for (const double rate : { 44100.0, 96000.0, 48000.0 })
    {
        // The host prepares on a thread of its own while the window goes on reading.
        std::atomic<bool> done { false };
        std::thread host ([&]
        {
            for (int i = 0; i < 4; ++i) { prepare (o, i % 2 == 0 ? 192000 : rate); through (o.p, note (110, 0.1, rate)); }
            done = true;
        });
        int reads = 0;
        while (! done) { o.window->tuner().update (0.001); ++reads; }
        host.join();
        CHECK (reads > 0 && o.window->tuner().isVisible());
        playTo (o, note (cents (110, 9), 1.5, rate));
        const auto& s = o.window->tuner().shown();
        CHECK (s.playing && s.note == "A" && s.octave == 2 && s.words == "9 cents sharp");
    }
}

TEST ("plugin", "Set input listens and then sets the input in one gesture")
{
    Opened o ("pakkanen.1 |", 900, 560);
    prepare (o);
    auto& panel = o.window->inputPanel();
    using Shows = ui::InputPanel::Shows;
    struct Watch final : juce::AudioProcessorListener
    {
        void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { ++changes; index = i; }
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++begun; }
        void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { ++ended; }
        int changes = 0, begun = 0, ended = 0, index = -1;
    } host;
    o.p.addListener (&host);
    CHECK (panel.shows() == Shows::Nothing && ! panel.isVisible());
    o.window->setInputButton().onClick();
    CHECK (panel.shows() == Shows::Listening && panel.isVisible() && panel.isRunning());
    const auto x = guitar (10);
    playTo (o, Buffer (x.begin(), x.begin() + 48000 * 2));
    CHECK (panel.shows() == Shows::Listening && host.changes == 0);
    CHECK (o.p.guitar().inputStep().progress() > 0.1f);
    keep (o, "input-listening.png");
    playTo (o, Buffer (x.begin() + 48000 * 2, x.end()));
    CHECK (panel.shows() == Shows::Done && host.changes == 1 && host.begun == 1 && host.ended == 1 && host.index == o.parameter ("input_gain").getParameterIndex());
    CHECK_NEAR ("input, dB", o.plain ("input_gain"), o.p.guitar().inputStep().gainDb(), 0.01);
    keep (o, "input-done.png");
    for (int i = 0; i < 200; ++i) panel.update (0.04); // it goes away by itself
    CHECK (! panel.isVisible() && ! panel.isRunning());

    // Nobody plays
    const float before = o.plain ("input_gain");
    panel.start();
    playTo (o, Buffer (48000 * 13));
    CHECK (panel.shows() == Shows::Unheard && panel.words().startsWith ("No guitar was heard") && panel.againButton().isVisible() && panel.isVisible());
    keep (o, "input-unheard.png");
    // The host sends nothing at all
    panel.againButton().onClick();
    for (int i = 0; i < 100; ++i) panel.update (0.04);
    CHECK (panel.shows() == Shows::Listening && panel.words().startsWith ("Waiting for sound"));
    for (int i = 0; i < 300; ++i) panel.update (0.04);
    CHECK (panel.shows() == Shows::Unheard);
    // Called off: by the button, by Esc, by the tuner
    const std::function<void()> ways[] { [&] { panel.closeButton().onClick(); }, [&] { CHECK (o.window->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey))); }, [&] { set (o.p, "tuner", 1); } };
    for (const auto& stop : ways)
    {
        panel.start();
        playTo (o, Buffer (x.begin(), x.begin() + 48000));
        stop();
        CHECK (panel.shows() == Shows::Nothing && ! panel.isVisible() && ! panel.isRunning() && o.p.guitar().inputStep().state() == InputStep::State::Idle);
        playTo (o, Buffer (x.begin(), x.begin() + 48000 * 7));
        CHECK (juce::exactlyEqual (o.plain ("input_gain"), before));
    }
    o.p.removeListener (&host);
}

TEST ("plugin", "a window that closes during the input step calls it off")
{
    Opened o ("|");
    prepare (o);
    const auto x = guitar (8);
    o.window->inputPanel().start();
    playTo (o, Buffer (x.begin(), x.begin() + 48000));
    CHECK (o.p.guitar().inputStep().state() == InputStep::State::Listening);
    o.p.editorBeingDeleted (o.window.get());
    o.window.reset();
    CHECK (o.p.guitar().inputStep().state() == InputStep::State::Idle);
    through (o.p, x);
    CHECK (o.p.guitar().inputStep().state() == InputStep::State::Idle && juce::exactlyEqual (o.plain ("input_gain"), 0.0f));
    // A new one starts with nothing to say, and can begin again, also over a new sample rate.
    o.window.reset (dynamic_cast<ui::Window*> (o.p.createEditor()));
    auto& panel = o.window->inputPanel();
    CHECK (panel.shows() == ui::InputPanel::Shows::Nothing);
    panel.start();
    playTo (o, Buffer (x.begin(), x.begin() + 48000));
    prepare (o, 44100);
    playTo (o, x);
    CHECK (panel.shows() == ui::InputPanel::Shows::Done);
}

TEST ("plugin", "Railo's knobs say intervals in Harmony and semitones in Bend, in the window and to the host")
{
    Opened o ("railo.1 railo.2 |");
    for (const juce::String copy : { "1", "2" })
    {
        const auto id = [&] (const char* what) { return "ped_railo_" + copy + "_" + what; };
        auto* tile = o.pedals().tileOf ({ PedalType::Railo, copy.getIntValue() });
        const auto says = [&] (int knob, int mode, float v, const juce::String& shown, const juce::String& spoken)
        {
            const auto name = id (knob == 0 ? "down" : "up");
            set (o.p, id ("mode").toRawUTF8(), static_cast<float> (mode));
            set (o.p, name.toRawUTF8(), v);
            auto& k = *tile->knobs()[static_cast<std::size_t> (knob)];
            const bool ok = k.shownText() == shown && k.getTextFromValue (k.getValue()) == spoken;
            if (! ok) std::cout << "    " << name << " at " << v << " in mode " << mode << ": " << k.shownText() << ", " << k.getTextFromValue (k.getValue()) << "\n";
            CHECK (ok);
            if (mode != 0) CHECK (o.parameter (name).getCurrentValueAsText() == spoken);
        };
        const char* intervals[] { "off", "3rd", "4th", "5th", "6th", "7th", "octave" };
        for (int knob = 0; knob < 2; ++knob)
        {
            for (int i = 0; i <= 6; ++i)
            {
                const auto v = static_cast<float> (i) / 6.0f;
                says (knob, 1, v, i == 6 ? "oct" : intervals[i], intervals[i]);
                CHECK_NEAR (intervals[i], o.parameter (id (knob == 0 ? "down" : "up")).getValueForText (intervals[i]), v, 0.001);
            }
            says (knob, 2, 0, "0", "0 semitones");
            says (knob, 2, 1.0f / 12, "1", "1 semitone");
            says (knob, 2, 0.6f, "7.2", "7.2 semitones");
            says (knob, 2, 1, "12", "12 semitones");
            says (knob, 0, 0.6f, "6.0", "6.0");
            CHECK (o.parameter (id (knob == 0 ? "down" : "up")).getCurrentValueAsText() == "0.60");
        }
        // The key is dim where it does nothing, and says why.
        auto& key = *tile->menus()[1];
        for (int mode = 0; mode < 3; ++mode)
        {
            set (o.p, id ("mode").toRawUTF8(), static_cast<float> (mode));
            CHECK (key.isDim() == (mode != 1) && ! tile->menus()[0]->isDim() && key.getHelpText().contains ("Only Harmony") == (mode != 1));
        }
        set (o.p, id ("mode").toRawUTF8(), 1);
        set (o.p, id ("on").toRawUTF8(), 0);
        CHECK (key.isDim());
        set (o.p, id ("on").toRawUTF8(), 1);
        CHECK (! key.isDim());
    }
    set (o.p, "ped_railo_2_mode", 2);
    set (o.p, "ped_railo_1_up", 1);
    keep (o, "railo.png");
}

/** Every interval as it sounds, so that the words can't drift from the sound. */
TEST ("plugin", "Railo's words are what is heard")
{
    // Of A in C major, up the scale: C D E F G A
    const int semis[] { 3, 5, 7, 8, 10, 12 };
    const char* words[] { "3rd", "4th", "5th", "6th", "7th", "octave" };
    for (int i = 0; i < 6; ++i)
    {
        PluginProcessor p;
        p.board().setOrder (board ("railo.1 |"));
        for (const auto& [id, v] : { std::pair { "amp_on", 0.0f }, { "cab_on", 0.0f }, { "ped_railo_1_mode", 1.0f }, { "ped_railo_1_key", 2.0f }, { "ped_railo_1_down", 0.0f }, { "ped_railo_1_dry", 0.0f } }) set (p, id, v);
        auto* up = p.parameters().getParameter ("ped_railo_1_up");
        up->setValueNotifyingHost (up->getValueForText (words[i]));
        p.setRateAndBufferSizeDetails (48000, 256);
        p.prepareToPlay (48000, 256);
        const auto out = through (p, note (220, 1.5));
        Tuner heard;
        heard.prepare (48000);
        heard.listen (out.getReadPointer (0), out.getNumSamples());
        CHECK_NEAR (words[i], 12 * std::log2 (heard.read().hz / 220), semis[i], 0.15);
    }
}

TEST ("plugin", "menus have room for their words and their marks")
{
    for (const auto* order : fullBoards)
    {
        Opened o (order, 900, 560);
        eachIn (*o.window, [&] (juce::Component& c)
        {
            auto* m = dynamic_cast<ui::MenuSwitch*> (&c);
            if (m == nullptr) return;
            const bool ok = m->getWidth() >= ui::MenuSwitch::idealWidth (m->places(), m->opensList())
                            && (m->opensList() || m->getWidth() >= ui::MenuSwitch::marksWidth (static_cast<int> (m->places().size())) + 4);
            if (! ok) std::cout << "    " << m->getTitle() << " is too narrow: " << m->getWidth() << " of " << ui::MenuSwitch::idealWidth (m->places(), m->opensList()) << "\n";
            CHECK (ok);
        });
    }
}

TEST ("plugin", "a new pedal from the list lands where most players put it")
{
    for (const auto& [type, order] : { std::pair { PedalType::Hoyry, "routa.1 ahjo.1 | kaiku.1 hoyry.1" }, std::pair { PedalType::Usva, "routa.1 ahjo.1 | kaiku.1 usva.1" }, std::pair { PedalType::Paine, "routa.1 ahjo.1 paine.1 | kaiku.1" } })
    {
        Opened o ("routa.1 ahjo.1 | kaiku.1");
        auto& card = o.pedals().shelfCard (type);
        card.mouseDoubleClick (mouse (card, {}, {}));
        CHECK (o.p.board().order() == board (order));
    }
}

TEST ("plugin", "a quick knob says what it moves, and one that moves nothing is dim and says so")
{
    Opened o ("paine.1 pakkanen.1 | kaiku.1", ui::Window::width, ui::Window::height, &someMap);
    auto& view = o.pedals();
    const auto says = [&] (int i) { return view.quickKnob (i).getHelpText(); };
    CHECK (says (0) == "Moves Pakkanen Drive and Amp Gain" && ! view.quickKnob (0).isDim());
    CHECK (says (1) == "Moves Amp Bass, and turns down Paine Blend");
    CHECK (says (2) == "Moves Amp Treble, Amp Presence and Pakkanen Tone");
    CHECK (says (3) == "Motion has nothing to move on this board" && view.quickKnob (3).isDim());
    CHECK (says (4) == "Moves Kaiku Blend"); // Usva isn't on the board
    // It follows the board.
    o.p.board().setOrder (board ("| usva.1"));
    o.settle();
    CHECK (says (0) == "Moves Amp Gain" && says (4) == "Moves Usva Blend");
    // A plugin without a map
    {
        Opened none ("pakkanen.1 |");
        const QuickMap empty {};
        for (int i = 0; i < kNumQuick; ++i) CHECK (none.pedals().quickKnob (i).isDim() == ! ui::quickMoves (i, none.p.board().quick(), none.p.board().order()));
        CHECK (! ui::quickMoves (0, empty, none.p.board().order()));
    }
    // It turns from the middle and goes back there.
    for (int i = 0; i < kNumQuick; ++i)
    {
        auto& k = view.quickKnob (i);
        const auto id = ui::text (paramTable()[static_cast<std::size_t> (ParamId::QuickDrive) + static_cast<std::size_t> (i)].id);
        CHECK (juce::exactlyEqual (o.plain (id), 0.5f) && k.shownText() == "0" && k.getTitle() == "Quick " + ui::text (paramInfo (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + i)).name));
        CHECK (k.getWantsKeyboardFocus() && o.window->getComponentAt (o.window->getLocalPoint (&k, k.getLocalBounds().getCentre())) == &k);
        k.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
        CHECK (std::abs (o.plain (id) - 0.55f) < 1e-5f && k.shownText() == "+1.0");
        k.keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
        CHECK (o.plain (id) <= 0.0f && k.shownText() == "-10");
        k.mouseDoubleClick (mouse (k, {}, {}));
        CHECK (juce::exactlyEqual (o.plain (id), 0.5f));
    }
    // However many it moves, the words fit.
    QuickMap many;
    for (int i = 0; i < kNumQuick; ++i)
        for (const char* id : { "ped_revontuli_2_feedback", "ped_jarvenjaa_2_distance", "ped_routa_2_threshold", "ped_avanto_2_frequency", "ped_hoyry_2_pressure", "ped_usva_2_delay" })
            many[static_cast<std::size_t> (i)].push_back ({ id, i % 2 == 0 ? 0.2f : -0.2f });
    const auto all = board ("routa.2 | revontuli.2 jarvenjaa.2 avanto.2 hoyry.2 usva.2");
    std::cout << "    " << ui::quickWords (0, many, all) << "\n    " << ui::quickWords (1, many, all, 3) << "\n";
    CHECK (ui::quickWords (0, many, all, 1) == "Moves Revontuli 2 Feedback and 5 more" && ui::quickWords (1, many, all, 1) == "Turns down Revontuli 2 Feedback and 5 more");
    Opened full ("routa.2 | revontuli.2 jarvenjaa.2 avanto.2 hoyry.2 usva.2", 900, 560, &many);
    for (int i = 0; i < kNumQuick; ++i)
    {
        auto& k = full.pedals().quickKnob (i);
        k.mouseEnter (mouse (k, {}, {}, {}));
        std::vector<ui::Written> shown;
        ui::written = &shown;
        full.picture();
        ui::written = nullptr;
        k.mouseExit (mouse (k, {}, {}, {}));
        const auto line = std::find_if (shown.begin(), shown.end(), [] (const ui::Written& w) { return w.text.contains ("Revontuli 2 Feedback"); });
        CHECK (line != shown.end() && line->needed <= line->room);
    }
}

/** As WCAG counts it. */
static double contrast (juce::Colour a, juce::Colour b)
{
    const auto light = [] (juce::Colour c)
    {
        const auto one = [] (float v) { return v <= 0.04045f ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * one (c.getFloatRed()) + 0.7152 * one (c.getFloatGreen()) + 0.0722 * one (c.getFloatBlue());
    };
    const double x = light (a) + 0.05, y = light (b) + 0.05;
    return x > y ? x / y : y / x;
}

TEST ("plugin", "text stands out from its paint, on and off")
{
    double least = 100;
    const auto check = [&] (const juce::String& what, juce::Colour words, juce::Colour on)
    {
        const double c = contrast (words, on);
        least = std::min (least, c);
        if (c < 4.5) std::cout << "    " << what << ": " << c << "\n";
        CHECK (c >= 4.5);
    };
    std::vector<ui::Ground> grounds;
    for (const bool lit : { true, false })
    {
        for (int i = 0; i < kNumPedalTypes; ++i) grounds.push_back ({ ui::Stand::Pedal, static_cast<PedalType> (i), lit });
        grounds.push_back ({ ui::Stand::Amp, {}, lit });
    }
    grounds.push_back ({});
    for (const auto& ground : grounds)
    {
        const auto s = ui::paintOf (ground);
        const auto name = (ground.pedal ? ui::text (pedalInfo (*ground.pedal).name) : juce::String (ground.on == ui::Stand::Bar ? "Bar" : "Amp")) + (ground.lit ? "" : " off");
        check (name + ", words", s.words, s.coat);
        check (name + ", number on a knob", s.capWords, s.cap);
        check (name + ", menu", juce::Colour (0xfffffaf0), s.well);
        check (name + ", dim menu", juce::Colour (0xffb9b2a8), s.well);
        if (! ground.pedal && ground.lit) check (name + ", plate", s.capWords, s.print);
    }
    using namespace ui::colours;
    for (const auto c : { light, soft, dim }) check ("on felt", c, felt);
    for (const auto c : { light, soft }) for (const auto on : { deep, raised, pressed }) check ("on a button", c, on);
    check ("a button that is off", juce::Colour (0xffa58a70), felt);
    check ("a dim microphone", deep, juce::Colour (0xffa08a64));
    check ("a microphone in the hand", deep, lamp);
    check ("the tuner", soft, juce::Colour (0xff2b2a2c));
    CHECK_NEAR ("the least contrast", least, 12.8, 8.3);
}

TEST ("plugin", "a tile and the lamp in it look different when it is off, also without any color")
{
    Opened o ("pakkanen.1 |");
    for (const char* id : { "amp_on", "ped_pakkanen_1_on" })
    {
        auto& tile = *o.pedals().tileAt (id[0] == 'a' ? 1 : 0);
        const auto brightness = [&] { const auto i = tile.lamp()->createComponentSnapshot (tile.lamp()->getLocalBounds(), true, 4); return i.getPixelAt (56, 56).getPerceivedBrightness() - i.getPixelAt (56 + 32, 56).getPerceivedBrightness(); };
        const auto words = [&] { std::vector<ui::Written> all; ui::written = &all; o.picture(); ui::written = nullptr; return std::count_if (all.begin(), all.end(), [] (const ui::Written& w) { return w.text == "Off" || w.text == "Amp off"; }); };
        CHECK (words() == 0);
        const float on = brightness();
        set (o.p, id, 0);
        CHECK (words() == 1);
        CHECK (std::abs (on - brightness()) > 0.1f);
        set (o.p, id, 1);
    }
}

//============================================================================== boards, versions and the first start
namespace {

struct Folder
{
    Folder() : file (juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("poljin-window", {}, false)) {}
    ~Folder() { file.deleteRecursively(); }
    juce::File file;
};

const juce::KeyPress down (juce::KeyPress::downKey), enter (juce::KeyPress::returnKey), escape (juce::KeyPress::escapeKey);
/** The search tells of itself by a message, which a test doesn't wait for. */
void type (ui::BoardsPanel& p, const juce::String& words) { p.search().setText (words); p.search().onTextChange(); }
juce::KeyPress letter (char c) { return { c, {}, static_cast<juce::juce_wchar> (c) }; }

std::vector<juce::PopupMenu::Item> itemsOf (const juce::PopupMenu& m)
{
    std::vector<juce::PopupMenu::Item> all;
    for (juce::PopupMenu::MenuItemIterator i (m); i.next();) if (! i.getItem().isSectionHeader && ! i.getItem().isSeparator) all.push_back (i.getItem());
    return all;
}

/** What is written in a picture of the window, and whether all of it has room. */
std::vector<ui::Written> read (Opened& o)
{
    std::vector<ui::Written> all;
    ui::written = &all;
    o.picture();
    ui::written = nullptr;
    for (const auto& w : all)
    {
        if (w.needed > w.room + 0.01f) std::cout << "    cut off: " << w.text << "\n";
        CHECK (w.needed <= w.room + 0.01f);
    }
    return all;
}
bool says (const std::vector<ui::Written>& all, const juce::String& words) { return std::any_of (all.begin(), all.end(), [&] (const ui::Written& w) { return w.text == words; }); }

} // namespace

TEST ("plugin", "the bar says which board it is and that it was changed, and the arrows go through all of them")
{
    const Folder folder;
    Opened o ("|", 900, 560);
    auto& w = *o.window;
    o.p.boards().setFolder (folder.file);
    const auto all = o.p.boards().all();
    CHECK (w.boardButton().shown() == "Choose a board");
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        w.nextButton().onClick();
        CHECK (w.boardButton().shown() == all[i].name && w.boardButton().getTitle().contains (all[i].name) && says (read (o), all[i].name));
        CHECK (o.p.board().order() == all[i].board->order);
    }
    w.nextButton().onClick(); // round
    CHECK (w.boardButton().shown() == all.front().name);
    w.previousButton().onClick();
    CHECK (w.boardButton().shown() == all.back().name && ! says (read (o), "edited"));
    set (o.p, "amp_gain", 0.93f);
    w.update(); // by its clock
    CHECK (w.boardButton().shown() == all.back().name + ", edited" && says (read (o), "edited"));
    CHECK (w.undoButton().isEnabled() && ! w.redoButton().isEnabled());
    w.undoButton().onClick();
    o.settle();
    CHECK (w.boardButton().shown() == all.front().name && w.redoButton().isEnabled());
    // The tuner hides the pedals and leaves the bar.
    set (o.p, "tuner", 1);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &w.boardButton(), &w.nextButton(), &w.undoButton(), &w.versionButton (2), &w.tunerButton() })
        CHECK (w.getComponentAt (w.getLocalPoint (c, c->getLocalBounds().getCentre())) == c && c->isEnabled());
    w.nextButton().onClick();
    CHECK (w.boardButton().shown() == all[1].name && w.tuner().isVisible());
    w.boardButton().onClick(); // the list is there to be heard
    CHECK (o.plain ("tuner") < 0.5f && ! w.tuner().isVisible() && w.boards().isVisible());
    set (o.p, "tuner", 1);
    CHECK (w.tuner().isVisible() && ! w.boards().isVisible());
}

TEST ("plugin", "the list of boards: categories, search, keys, and it stays open while boards are tried")
{
    const Folder folder;
    Opened o ("routa.1 |", 900, 560);
    auto& w = *o.window;
    auto& b = o.p.boards();
    b.setFolder (folder.file);
    auto& panel = w.boards();
    const auto closed = [&] { return ! panel.isVisible(); };
    const auto first = b.all()[0], second = b.all()[1];
    w.boardButton().onClick();
    CHECK (panel.isVisible() && panel.shown().size() == b.all().size() && panel.heard() == -1 && panel.groupNames()[0] == "All" && panel.groupNames()[1] == "Yours");
    read (o);

    // Keys: down, down, Return
    CHECK (panel.chosen()->name == first.name);
    CHECK (panel.keyPressed (down) && panel.chosen()->name == second.name && o.p.board().order() == board ("routa.1 |"));
    CHECK (w.keyPressed (enter) && panel.isVisible() && o.p.board().order() == second.board->order && panel.heard() == 1 && w.boardButton().shown() == second.name);
    CHECK (w.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)) && o.p.board().canUndo());
    o.p.board().undo(); // one step, though Return came twice
    CHECK (o.p.board().order() == board ("routa.1 |"));
    // The keys of the pedals below do nothing meanwhile, and the space bar is the host's.
    CHECK (! w.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)) && ! w.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey, {}, ' ')) && o.p.board().order() == board ("routa.1 |"));
    // The mouse: a click loads, and another one too
    panel.list().getListBoxModel()->listBoxItemClicked (0, mouse (panel.list(), {}, {}));
    CHECK (panel.isVisible() && o.p.board().order() == first.board->order);
    panel.list().getListBoxModel()->listBoxItemClicked (1, mouse (panel.list(), {}, {}));
    CHECK (panel.isVisible() && o.p.board().order() == second.board->order && panel.list().getListBoxModel()->getNameForRow (1).contains (second.name + ", loaded"));
    w.nextButton().onClick(); // the arrows in the bar go on from there
    CHECK (panel.heard() == 2 && panel.isVisible());

    // Letters go to the search, wherever the keys were.
    for (const char c : { 'f', 'u', 'z', 'z' }) CHECK (w.keyPressed (letter (c)));
    CHECK (panel.search().getText() == "fuzz" && ! panel.shown().empty() && panel.shown().size() < b.all().size());
    CHECK (panel.search().keyPressed (enter) && w.boardButton().shown() == panel.shown()[0].name);
    type (panel, "no such thing");
    CHECK (panel.shown().empty() && panel.chosen() == nullptr && says (read (o), "No board has all of these words"));
    CHECK (! panel.renameButton().isEnabled() && ! panel.removeButton().isEnabled());
    type (panel, {});
    // Categories
    for (int i = 2; i < panel.groupNames().size(); ++i)
    {
        panel.groups().selectRow (i);
        CHECK (! panel.shown().empty() && std::all_of (panel.shown().begin(), panel.shown().end(), [&] (const auto& e) { return e.category == panel.groupNames()[i]; }));
    }
    type (panel, first.name); // which stands in another category
    CHECK (panel.shown().size() == 1 && panel.shown()[0].name == first.name && panel.groups().getSelectedRow() == 0);
    type (panel, {});
    panel.groups().selectRow (1);
    CHECK (panel.shown().empty() && says (read (o), "You have no boards of your own yet. Choose Save as to keep what you hear now"));

    // The ways to close it
    CHECK (w.keyPressed (escape) && closed());
    w.boardButton().onClick();
    panel.mouseDown (mouse (panel, { 5, 300 }, { 5, 300 }));
    CHECK (closed());
    w.boardButton().onClick();
    panel.mouseDown (mouse (panel, panel.card().getCentre().toFloat(), panel.card().getCentre().toFloat()));
    CHECK (! closed());
    w.boardButton().onClick();
    CHECK (closed());
    // Everything in it has a name, and room of its own.
    w.boardButton().onClick();
    for (auto* c : panel.getChildren())
        if (c->isVisible())
        {
            CHECK (panel.card().contains (c->getBounds()) && (c->getTitle().isNotEmpty() || dynamic_cast<ui::TextButton*> (c) != nullptr) && c->isAccessible());
            for (auto* other : panel.getChildren()) CHECK (other == c || ! other->isVisible() || ! other->getBounds().intersects (c->getBounds()));
        }
}

TEST ("plugin", "a board of one's own is saved, renamed and deleted from the window, and asks before anything is lost")
{
    const Folder folder;
    Opened o ("isku.1 pakkanen.1 | kaiku.1", 900, 560);
    auto& w = *o.window;
    auto& b = o.p.boards();
    b.setFolder (folder.file);
    auto& panel = w.boards();
    auto& sheet = panel.sheet();
    w.boardButton().onClick();
    CHECK (! panel.saveButton().isEnabled());
    panel.saveAs();
    CHECK (sheet.isVisible() && sheet.name().getText() == "My board");
    read (o);
    keep (o, "boards-save.png");
    sheet.name().setText ("  ");
    CHECK (w.keyPressed (enter) && sheet.isVisible() && sheet.words() == "The board needs a name");
    read (o);
    sheet.name().setText ("Night Train");
    sheet.use().setText ("Rhythm with a slow echo");
    for (const auto& i : itemsOf (sheet.categoryMenu())) if (i.text == "Indie") i.action();
    sheet.yesButton().onClick();
    CHECK (! sheet.isVisible() && b.isTaken ("Night Train") && w.boardButton().shown() == "Night Train" && panel.chosen() != nullptr && panel.chosen()->name == "Night Train");
    CHECK (b.current().own && b.current().category == "Indie" && b.current().use == "Rhythm with a slow echo" && panel.renameButton().isEnabled());

    // Changed and saved again: it asks, and No leaves the file as it was.
    set (o.p, "amp_gain", 0.81f);
    w.update();
    CHECK (panel.saveButton().isEnabled() && w.boardButton().shown().endsWith ("edited"));
    panel.save();
    CHECK (sheet.isVisible() && sheet.words().contains ("Night Train"));
    keep (o, "boards-ask.png");
    CHECK (w.keyPressed (escape) && ! sheet.isVisible() && panel.isVisible() && b.current().changed);
    panel.save();
    sheet.yesButton().onClick();
    CHECK (! sheet.isVisible() && ! b.current().changed && ! panel.saveButton().isEnabled());
    // Save as with a name that is there
    set (o.p, "amp_gain", 0.4f);
    panel.saveAs();
    CHECK (sheet.name().getText() == "Night Train");
    sheet.yesButton().onClick();
    CHECK (sheet.isVisible() && sheet.title() == "Replace it?" && b.current().changed);
    sheet.noButton().onClick();
    CHECK (b.current().changed);
    panel.saveAs();
    sheet.yesButton().onClick();
    sheet.yesButton().onClick();
    CHECK (! sheet.isVisible() && ! b.current().changed && folder.file.getNumberOfChildFiles (juce::File::findFiles) == 1);
    // Another one, and a name that is taken
    panel.saveAs();
    sheet.name().setText ("Second");
    sheet.yesButton().onClick();
    panel.rename();
    CHECK (sheet.title() == "Rename Second");
    sheet.name().setText ("Night Train");
    sheet.yesButton().onClick();
    CHECK (sheet.isVisible() && sheet.words().contains ("already") && b.isTaken ("Second"));
    read (o);
    sheet.name().setText ("Third");
    sheet.yesButton().onClick();
    CHECK (! sheet.isVisible() && b.isTaken ("Third") && ! b.isTaken ("Second") && w.boardButton().shown() == "Third" && panel.chosen()->name == "Third");
    panel.groups().selectRow (1);
    CHECK (panel.shown().size() == 2);
    // Delete, first not and then yes
    panel.remove();
    CHECK (sheet.isVisible() && sheet.words().contains ("Third"));
    read (o);
    sheet.noButton().onClick();
    CHECK (b.isTaken ("Third"));
    panel.remove();
    sheet.yesButton().onClick();
    CHECK (! b.isTaken ("Third") && panel.shown().size() == 1 && ! sheet.isVisible());
    // One of Poljin's can't be renamed or deleted.
    panel.groups().selectRow (0);
    panel.list().selectRow (0);
    CHECK (! panel.chosen()->own && ! panel.renameButton().isEnabled() && ! panel.removeButton().isEnabled());
    panel.remove();
    CHECK (! sheet.isVisible());
    // A file that can't be read is said.
    folder.file.getChildFile ("bad.board").replaceWithText ("nonsense");
    b.refresh();
    b.dispatchPendingMessages();
    CHECK (panel.unreadableButton().isVisible());
    panel.unreadableButton().onClick();
    CHECK (sheet.words().contains ("bad.board"));
    read (o);
    sheet.yesButton().onClick();
    // And a folder that can't be written to
    const auto blocked = folder.file.getChildFile ("file");
    blocked.replaceWithText ("x");
    b.setFolder (blocked);
    panel.saveAs();
    sheet.name().setText ("Lost");
    sheet.yesButton().onClick();
    CHECK (sheet.isVisible() && sheet.title() == "That didn't work" && sheet.words().contains ("can't be written"));
}

TEST ("plugin", "a hundred boards are listed quickly, and all of their words have room")
{
    const Folder folder;
    {
        PluginProcessor p;
        p.boards().setFolder (folder.file);
        p.board().setOrder (board ("paine.1 | usva.1"));
        const auto& kinds = boardCategories();
        for (int i = 0; i < 95; ++i)
            CHECK (p.boards().save ("Winter Evening " + juce::String (i + 1), ui::text (kinds[static_cast<std::size_t> (i) % kinds.size()]), "Broken chords that hang in the air behind a voice").isEmpty());
    }
    Opened o ("|", 900, 560);
    o.p.boards().setFolder (folder.file);
    auto& panel = o.window->boards();
    const auto from = juce::Time::getMillisecondCounterHiRes();
    o.window->boardButton().onClick();
    std::cout << "    opened in " << juce::Time::getMillisecondCounterHiRes() - from << " ms\n";
    CHECK (panel.shown().size() == 95 + BoardData::namedResourceListSize && panel.groupNames().size() >= static_cast<int> (boardCategories().size()) + 2);
    read (o);
    keep (o, "boards-hundred.png");
    double worst = 0;
    for (const auto* words : { "w", "wi", "winter", "winter usva", "winter usva 7" })
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        type (panel, words);
        worst = std::max (worst, juce::Time::getMillisecondCounterHiRes() - start);
    }
    CHECK_NEAR ("a letter in the search, ms", worst, 0, 30);
    CHECK (! panel.shown().empty() && panel.shown().size() < 95);
    type (panel, {});
    panel.list().selectRow (0);
    for (int i = 0; i < 60; ++i) panel.keyPressed (down);
    CHECK (panel.list().getSelectedRow() == 60 && panel.list().getRowContainingPosition (20, panel.list().getHeight() / 2) > 40); // it scrolls along
}

TEST ("plugin", "an empty board offers a ready one, and the input step once and never again")
{
    const Folder folder;
    const auto before = ui::remembered::file();
    ui::remembered::file() = folder.file.getChildFile ("Window.settings");
    {
        Opened o ("|", 900, 560);
        o.p.boards().setFolder (folder.file);
        auto& start = o.pedals().start();
        CHECK (start.isVisible() && start.suggestsInput());
        read (o);
        keep (o, "start.png");
        for (auto* b : { &start.chooseButton(), &start.inputButton() }) CHECK (o.window->getComponentAt (o.window->getLocalPoint (b, b->getLocalBounds().getCentre())) == b);
        start.chooseButton().onClick();
        CHECK (o.window->boards().isVisible());
        o.window->keyPressed (enter); // two clicks to a sound
        CHECK (o.p.board().order().count > 0 && ! ui::remembered::has (ui::remembered::setInput));
        o.settle();
        o.window->keyPressed (escape);
        CHECK (! start.isVisible() && o.pedals().message().contains ("Set input") && ui::remembered::has (ui::remembered::setInput));
        read (o);
    }
    {
        Opened o ("|"); // the next project
        CHECK (o.pedals().start().isVisible() && ! o.pedals().start().suggestsInput());
        read (o);
        o.p.board().setOrder (board ("isku.1 |"));
        o.settle();
        CHECK (! o.pedals().start().isVisible());
        o.p.board().undo();
        o.settle();
        CHECK (o.pedals().start().isVisible());
        juce::MemoryBlock state;
        o.p.getStateInformation (state);
        CHECK (! state.toString().contains ("suggested")); // it isn't the project's
    }
    ui::remembered::file().deleteFile();
    {
        Opened o ("|");
        o.pedals().start().inputButton().onClick(); // whoever takes it isn't asked again
        CHECK (o.window->inputPanel().shows() == ui::InputPanel::Shows::Listening && ! o.pedals().start().suggestsInput() && ui::remembered::has (ui::remembered::setInput));
    }
    ui::remembered::file() = before;
}

TEST ("plugin", "versions 1 to 4 keep the whole board, are saved with the project, and undo covers them")
{
    const Folder folder;
    Opened o ("pakkanen.1 | kaiku.1", 900, 560);
    auto& keeper = o.p.board();
    auto& b = o.p.boards();
    b.setFolder (folder.file);
    b.load (b.all()[0]);
    set (o.p, "amp_gain", 0.71f);
    set (o.p, "quick_space", 0.8f);
    set (o.p, "input_gain", 2.5f);
    const auto click = [&] (int i) { o.window->versionButton (i).onClick(); o.settle(); };
    const auto name = [&] (int i) { return o.window->versionButton (i).getTitle(); };
    CHECK (name (0) == "Version 1, heard now" && name (1) == "Version 2, empty");
    const auto one = keeper.capture (false);
    const auto oneOrder = keeper.order();
    const bool oneHasQuick = keeper.hasOwnQuick(); // the ready board may bring a map

    click (1); // an empty one is a copy
    CHECK (keeper.version() == 1 && keeper.capture (false) == one && keeper.order() == oneOrder && b.current().name == b.all()[0].name && b.current().changed);
    CHECK (name (0) == "Version 1" && name (1) == "Version 2, heard now" && name (3) == "Version 4, empty");
    keeper.setOrder (board ("halla.2 | usva.2 railo.1"));
    set (o.p, "ped_halla_2_fuzz", 0.33f);
    set (o.p, "ped_halla_2_mode", 1);
    set (o.p, "ped_usva_2_on", 0);
    set (o.p, "quick_space", 0.1f);
    CHECK (keeper.setQuick (QuickMap { { { { "amp_sag", 0.3f } }, {}, {}, {}, {} } }));
    const auto two = keeper.capture (false);
    // All that stands on the board, with the quick knobs. A pedal on the shelf goes back to its defaults, as with a ready board.
    const auto near = [&] (const BoardFile& a) { const auto now = keeper.capture (false); if (! (now == a)) std::cout << boardFileText (now) << boardFileText (a); return now == a; };
    click (0);
    CHECK (near (one) && keeper.order() == oneOrder && keeper.hasOwnQuick() == oneHasQuick && b.current().name == b.all()[0].name && b.current().changed);
    click (1);
    CHECK (near (two) && keeper.order() == board ("halla.2 | usva.2 railo.1") && keeper.hasOwnQuick());
    CHECK_NEAR ("the input is the guitar's, dB", o.plain ("input_gain"), 2.5, 1e-4);

    // One step of undo for a switch, also of what the button shows, and nothing is lost on the way.
    keeper.undo();
    o.settle();
    CHECK (keeper.version() == 0 && near (one) && keeper.order() == oneOrder && name (0) == "Version 1, heard now" && keeper.hasVersion (1));
    keeper.redo();
    o.settle();
    CHECK (keeper.version() == 1 && near (two));

    // A copy goes to an empty one, over one that is there, and over the one that is heard.
    const auto copies = [&] (int to) { return itemsOf (o.window->versionButton (to).menu()); };
    CHECK (copies (3).size() == 3 && copies (3)[0].text == "Copy version 1 here" && copies (3)[0].isEnabled && ! copies (3)[2].isEnabled);
    copies (3)[1].action();
    o.settle();
    CHECK (keeper.version() == 1 && keeper.hasVersion (3) && near (two));
    keeper.undo();
    CHECK (! keeper.hasVersion (3) && near (two) && keeper.version() == 1);
    keeper.redo();
    copies (1)[0].action();
    CHECK (near (one) && keeper.version() == 1 && keeper.order() == oneOrder);
    keeper.undo();
    CHECK (near (two));

    // The project keeps all of them.
    juce::MemoryBlock state;
    o.p.getStateInformation (state);
    Opened other ("|");
    other.p.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    other.settle();
    auto& k = other.p.board();
    CHECK (k.version() == 1 && k.hasVersion (0) && ! k.hasVersion (2) && k.hasVersion (3) && other.window->versionButton (1).getTitle().contains ("heard"));
    k.chooseVersion (0);
    CHECK (k.capture (false) == one && k.order() == oneOrder && other.p.boards().current().changed && other.p.boards().current().name == b.all()[0].name);
    k.chooseVersion (3);
    CHECK (k.order() == board ("halla.2 | usva.2 railo.1") && k.hasOwnQuick());
    // An older project has one, and one with nonsense in it too.
    PluginProcessor old;
    auto tree = old.parameters().copyState();
    tree.setProperty ("version_now", 9, nullptr);
    tree.setProperty ("version_2", "nonsense", nullptr);
    juce::MemoryBlock text;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), text);
    old.setStateInformation (text.getData(), static_cast<int> (text.getSize()));
    CHECK (old.board().version() == 3 && ! old.board().hasVersion (1));
    old.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (old.board().version() == 1 && old.board().hasVersion (3));
    read (o);
    keep (o, "versions.png");
}

TEST ("plugin", "a switch between versions makes no click")
{
    // An even buzz, as in QuickTests.cpp
    Buffer x (48000 * 10);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        double v = 0;
        for (int k = 1; k <= 12; ++k) v += std::sin (2 * 3.14159265358979 * 100 * k * static_cast<double> (i) / 48000 + 0.7 * k * k) / k;
        x[i] = static_cast<float> (0.08 * v);
    }
    PluginProcessor p;
    p.board().setOrder (board ("paine.1 | usva.1"));
    p.setRateAndBufferSizeDetails (48000, 64);
    p.prepareToPlay (48000, 64);
    p.board().chooseVersion (1);
    p.board().setOrder (board ("pakkanen.1 | kaiku.1"));
    set (p, "quick_drive", 0.9f);
    set (p, "amp_gain", 0.7f);
    Buffer out;
    std::vector<double> at;
    for (int second = 0; second < 10; ++second)
    {
        if (second >= 2 && second % 2 == 0) { at.push_back (second); p.board().chooseVersion (1 - p.board().version()); }
        const auto part = through (p, Buffer (x.begin() + second * 48000, x.begin() + (second + 1) * 48000), 64);
        out.insert (out.end(), part.getReadPointer (0), part.getReadPointer (0) + part.getNumSamples());
    }
    int near = 0;
    for (const auto& c : tkt::measure::clicks (out, 48000)) for (const double t : at) near += c.seconds > t - 0.01 && c.seconds < t + 0.5;
    CHECK_NEAR ("clicks at a switch", near, 0, 0);
}

TEST ("plugin", "a board, a version and an undo come in one fade, never louder than the louder of the two")
{
    const Folder folder;
    const auto file = [] (const std::string& rest)
    {
        std::string why;
        const auto b = parseBoardFile ("poljin board 1\nname = T\ncategory = Clean\n" + rest, why);
        if (! b) throw std::runtime_error (why);
        return *b;
    };
    // One is quiet because of the output and drives a lot, the other is loud there and hardly does. Half of each would be far too loud.
    const auto a = file ("board = ahjo.1 |\namp_model = 2\namp_gain = 0.8\noutput_gain = -9\nped_ahjo_1_level = 0.9\n"), b = file ("board = paine.1 |\namp_gain = 0.2\noutput_gain = 9\n");
    const auto x = guitar (4);
    const auto level = [] (const juce::AudioBuffer<float>& y) // dB over 10 ms each
    {
        std::vector<double> out;
        for (int at = 0; at + 480 <= y.getNumSamples(); at += 480) out.push_back (juce::Decibels::gainToDecibels (static_cast<double> (y.getRMSLevel (0, at, 480)), -100.0));
        return out;
    };
    const auto alone = [&] (const BoardFile& f)
    {
        PluginProcessor p;
        p.prepareToPlay (48000, 256);
        p.board().load (f, false);
        return level (through (p, x));
    };
    const auto one = alone (a), two = alone (b);
    for (const int block : { 64, 256 })
    {
        PluginProcessor p;
        p.prepareToPlay (48000, 256);
        p.board().load (a, false);
        p.board().chooseVersion (1);
        p.board().load (b, false);
        p.board().chooseVersion (0);
        juce::AudioBuffer<float> out (2, 0);
        const std::vector<std::function<void()>> steps { [] {}, [&] { p.board().chooseVersion (1); }, [&] { p.board().undo(); }, [&] { p.board().load (b, false); }, [&] { p.board().undo(); }, [&] { p.board().redo(); } };
        const std::size_t length = x.size() / steps.size() / 256 * 256;
        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            steps[i]();
            const auto part = through (p, Buffer (x.begin() + static_cast<std::ptrdiff_t> (i * length), x.begin() + static_cast<std::ptrdiff_t> ((i + 1) * length)), block);
            const int at = out.getNumSamples();
            out.setSize (2, at + part.getNumSamples(), true);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, at, part, c, 0, part.getNumSamples());
        }
        const auto heard = level (out);
        double over = -100;
        for (std::size_t i = 1; i + 1 < heard.size(); ++i) over = std::max (over, heard[i] - std::max (*std::max_element (&one[i - 1], &one[i + 2]), *std::max_element (&two[i - 1], &two[i + 2])));
        std::cout << "    blocks of " << block << ": at most " << over << " dB over the louder one\n";
        CHECK (over < 1.5);
    }
}

/** A capture of an echo that is easy to know: so many taps, all the same but the first. */
static juce::String captureOf (int taps, double first)
{
    juce::String s = "{\"version\":\"0.5.4\",\"architecture\":\"Linear\",\"config\":{\"receptive_field\":" + juce::String (taps) + ",\"bias\":false},\"sample_rate\":48000,\"weights\":[" + juce::String (first, 3);
    for (int i = 1; i < taps; ++i) s << ",0.0001";
    return s + "]}";
}

TEST ("plugin", "an amp of one's own is saved with the project, or found again, and what is wrong is said")
{
    const Folder folder;
    const auto file = folder.file.getChildFile ("My Amp.nam"), large = folder.file.getChildFile ("Large.nam"), bad = folder.file.getChildFile ("Bad.nam");
    folder.file.createDirectory();
    file.replaceWithText (captureOf (400, 0.5));
    large.replaceWithText (captureOf (300, 0.7) + juce::String::repeatedString (" ", static_cast<int> (OwnCapture::largestKept)));
    bad.replaceWithText ("{\"version\":\"0.5.4\"}");
    const auto x = guitar (1);
    const auto soundOf = [&] (PluginProcessor& p) { p.prepareToPlay (48000, 256); return through (p, x); };
    const auto stateOf = [] (PluginProcessor& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; };
    const auto wordsOf = [] (const juce::MemoryBlock& m) { return juce::AudioProcessor::getXmlFromBinary (m.getData(), static_cast<int> (m.getSize()))->toString(); };
    const auto opened = [] (PluginProcessor& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), static_cast<int> (m.getSize())); };

    Opened o ("|", 900, 560);
    auto& own = o.p.ownAmp();
    ui::AmpTile* tile = nullptr;
    eachIn (*o.window, [&] (juce::Component& c) { if (auto* t = dynamic_cast<ui::AmpTile*> (&c)) tile = t; });
    auto* model = menuFor (*tile, o.parameter ("amp_model"));
    CHECK (itemsOf (model->list()).back().text == "Load your own amp..." && model->places().back().number == kOwnAmpPlace && model->places().back().name == "Own amp");
    const auto clean = soundOf (o.p);
    set (o.p, "amp_model", static_cast<float> (kOwnAmpPlace));
    o.settle();
    CHECK (tile->line() == "No capture yet" && model->getHelpText().contains ("Load your own") && ! tile->knobs().back()->isDim());
    CHECK (same (soundOf (o.p), clean)); // another amp stands in

    const auto changed = [&] { own.dispatchPendingMessages(); o.settle(); };
    for (const auto& [f, why] : { std::pair { bad, "damaged" }, std::pair { folder.file.getChildFile ("none.nam"), "opened" }, std::pair { folder.file, "opened" } })
        CHECK (own.load (f).contains (why) && ! own.exists());
    CHECK (own.load (file).isEmpty() && own.exists() && own.name() == "My Amp");
    changed();
    CHECK (tile->line() == "My Amp" && model->getHelpText().contains ("turn the cabinet off") && tile->knobs().back()->isDim() && ! tile->knobs().front()->isDim());
    const auto loaded = soundOf (o.p);
    CHECK (! same (loaded, clean));
    CHECK (own.load (bad).isNotEmpty() && own.name() == "My Amp" && same (soundOf (o.p), loaded)); // a bad one leaves the good one alone

    if (const auto to = juce::SystemStats::getEnvironmentVariable ("POLJIN_OWN_PICTURE", {}); to.isNotEmpty()) o.save (juce::File (to));

    // The project has it, wherever the file is now.
    const auto project = stateOf (o.p);
    CHECK (wordsOf (project).contains ("capture_data") && ! wordsOf (project).contains (folder.file.getFileName()));
    file.deleteFile();
    PluginProcessor other;
    opened (other, project);
    CHECK (other.ownAmp().exists() && other.ownAmp().name() == "My Amp" && same (soundOf (other), loaded) && stateOf (other) == project);

    // A large one stays where it is, and is known again.
    CHECK (own.load (large).isEmpty());
    changed();
    const auto second = soundOf (o.p);
    const auto withLarge = stateOf (o.p);
    std::cout << "    the project is " << project.getSize() / 1000 << " kB with a capture in it, and " << withLarge.getSize() / 1000 << " kB with the way to one\n";
    CHECK (! same (second, loaded) && withLarge.getSize() < project.getSize() + 1000);
    opened (other, withLarge);
    CHECK (other.ownAmp().name() == "Large" && same (soundOf (other), second));
    large.appendText (" ");
    PluginProcessor third;
    opened (third, withLarge);
    CHECK (! third.ownAmp().exists() && third.ownAmp().problem().contains ("has changed"));
    large.deleteFile();
    opened (third, withLarge);
    CHECK (! third.ownAmp().exists() && third.ownAmp().problem().contains ("is gone") && third.ownAmp().name() == "Large");
    CHECK (same (soundOf (third), clean));
    CHECK (stateOf (third).getSize() == withLarge.getSize()); // it still knows which one it was
    opened (o.p, project);
    opened (o.p, withLarge);
    changed();
    CHECK (tile->line() == "Load your amp again" && model->getHelpText().contains ("is gone"));
    o.picture();

    // Undo and the versions keep the choice, but no file does.
    auto& boards = o.p.boards();
    boards.setFolder (folder.file.getChildFile ("Boards"));
    opened (o.p, project);
    CHECK (boards.save ("With my amp", "Clean", {}, {}).isEmpty());
    for (const auto& f : folder.file.getChildFile ("Boards").findChildFiles (juce::File::findFiles, true)) CHECK (! f.loadFileAsString().contains ("amp_model"));
    o.p.board().chooseVersion (1);
    set (o.p, "amp_model", 1);
    o.p.board().chooseVersion (0);
    CHECK (juce::roundToInt (o.plain ("amp_model")) == kOwnAmpPlace);
    PluginProcessor again;
    opened (again, stateOf (o.p));
    again.board().chooseVersion (1);
    again.board().chooseVersion (0);
    CHECK_NEAR ("the version's amp", again.parameters().getRawParameterValue ("amp_model")->load(), kOwnAmpPlace, 0);

    // Whatever stands in a project: nothing of it may do harm.
    const auto broken = [&] (std::initializer_list<std::pair<const char*, juce::String>> what)
    {
        auto tree = o.p.parameters().copyState();
        for (const char* id : { "capture_name", "capture_path", "capture_hash", "capture_data" }) tree.removeProperty (id, nullptr);
        for (const auto& [id, v] : what) tree.setProperty (id, v, nullptr);
        PluginProcessor p;
        p.ownAmp().open (tree);
        CHECK (! p.ownAmp().exists() && p.ownAmp().problem().isNotEmpty());
    };
    broken ({ { "capture_data", "nonsense" } });
    broken ({ { "capture_data", juce::Base64::toBase64 ("not packed") } });
    juce::MemoryOutputStream bomb;
    {
        juce::GZIPCompressorOutputStream zip (bomb, 9);
        const std::vector<char> zeros (1 << 20);
        for (int i = 0; i < 200; ++i) zip.write (zeros.data(), zeros.size());
    }
    broken ({ { "capture_data", juce::Base64::toBase64 (bomb.getData(), bomb.getDataSize()) } });
    for (const char* path : { "relative.nam", "\\\\server\\share\\a.nam", "//server/share/a.nam", "/dev/zero", "/" }) broken ({ { "capture_path", path }, { "capture_hash", "0:0" } });

    own.clear();
    changed();
    CHECK (! own.exists() && own.name().isEmpty() && tile->line() == "No capture yet" && ! wordsOf (stateOf (o.p)).contains ("capture_"));
}

/** A capture that is as heavy as may be: random numbers for an LSTM of 96 cells, which takes over half a second to read. */
static juce::String heavyCapture()
{
    tkt::Rng rng (3);
    juce::MemoryOutputStream s;
    s << "{\"version\":\"0.5.4\",\"architecture\":\"LSTM\",\"config\":{\"input_size\":1,\"hidden_size\":96,\"num_layers\":1},\"sample_rate\":48000,\"weights\":[0";
    for (int i = 1; i < 4 * 96 * 97 + 6 * 96 + 97; ++i) s << "," << juce::String (0.5f * rng.bipolar(), 4);
    s << "]}";
    return s.toUTF8();
}

TEST ("plugin", "the window doesn't wait for a capture that is read, says so meanwhile, and the last file wins")
{
    const Folder folder;
    folder.file.createDirectory();
    const auto heavy = folder.file.getChildFile ("Heavy.nam"), light = folder.file.getChildFile ("Light.nam"), bad = folder.file.getChildFile ("Bad.nam");
    heavy.replaceWithText (heavyCapture());
    light.replaceWithText (captureOf (400, 0.5));
    bad.replaceWithText ("{}");

    Opened o ("|", 900, 560);
    auto& own = o.p.ownAmp();
    ui::AmpTile* tile = nullptr;
    eachIn (*o.window, [&] (juce::Component& c) { if (auto* t = dynamic_cast<ui::AmpTile*> (&c)) tile = t; });
    const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    double longest = 0;
    const auto timed = [&] (auto&& f) { const double began = now(); f(); longest = std::max (longest, now() - began); };
    std::vector<juce::String> heard;
    const auto done = [&] (const juce::String& wrong) { heard.push_back (wrong); };
    const auto wait = [&]
    {
        const double began = now();
        while (own.isLoading() && now() - began < 60000)
        {
            timed ([&] { own.dispatchPendingMessages(); o.p.board().setOrder (board (juce::roundToInt (now()) % 2 == 0 ? "routa.1 |" : "|")); o.picture(); });
            juce::Thread::sleep (5);
        }
        CHECK (! own.isLoading());
        own.handleUpdateNowIfNeeded();
        own.dispatchPendingMessages();
        return now() - began;
    };

    timed ([&] { own.load (heavy, done); });
    own.dispatchPendingMessages();
    CHECK (own.isLoading() && ! own.exists() && tile->line() == "Loading..." && heard.empty());
    if (const auto to = juce::SystemStats::getEnvironmentVariable ("POLJIN_LOADING_PICTURE", {}); to.isNotEmpty()) o.save (juce::File (to));
    const double took = wait();
    std::cout << "    read in " << took << " ms, and the window was held up for at most " << longest << " ms\n";
    CHECK (heard.size() == 1 && heard[0].isEmpty() && own.exists() && own.name() == "Heavy" && tile->line() == "Heavy");
    CHECK (longest < 0.5 * took);

    // The last of several, and never one that was asked for before.
    own.load (heavy, done);
    own.load (bad, done);
    own.load (light, done);
    wait();
    CHECK (heard.size() == 2 && heard[1].isEmpty() && own.name() == "Light");
    own.load (bad, done);
    wait();
    CHECK (heard.size() == 3 && heard[2].contains ("damaged") && own.name() == "Light" && own.exists());

    // What a project or the user says meanwhile counts.
    juce::MemoryBlock project;
    o.p.getStateInformation (project);
    own.load (heavy, done);
    own.clear();
    CHECK (! own.isLoading() && ! own.exists());
    own.load (heavy, done);
    juce::Thread::sleep (50);
    o.p.setStateInformation (project.getData(), static_cast<int> (project.getSize()));
    juce::Thread::sleep (static_cast<int> (1.5 * took));
    own.handleUpdateNowIfNeeded();
    CHECK (heard.size() == 3 && own.name() == "Light" && own.exists());

    // And a plugin may go while it reads.
    PluginProcessor gone;
    gone.ownAmp().load (heavy, done);
    juce::Thread::sleep (20);
}

TEST ("plugin", "a quick knob's menu goes back to the middle, and to the usual map if there is another one")
{
    Opened o ("pakkanen.1 | usva.1");
    auto& knob = o.pedals().quickKnob (0);
    auto& parameter = o.parameter ("quick_drive");
    const auto menu = [&] { return itemsOf (ui::parameterMenu (knob, parameter, [] {})); };
    CHECK (menu().size() == 1 && menu()[0].text == "Reset to the middle");
    set (o.p, "quick_drive", 0.9f);
    menu()[0].action();
    CHECK (juce::exactlyEqual (o.plain ("quick_drive"), 0.5f));
    o.p.board().setQuick (someMap);
    CHECK (menu().size() == 2 && menu()[1].text == "Back to the usual");
    menu()[1].action();
    CHECK (! o.p.board().hasOwnQuick() && menu().size() == 1);
    o.p.board().undo();
    CHECK (o.p.board().hasOwnQuick());
    auto& other = *o.pedals().tileAt (0)->knobs()[0]; // any other knob as before
    CHECK (itemsOf (ui::parameterMenu (other, o.parameter ("ped_pakkanen_1_drive"), [] {}))[0].text.startsWith ("Reset to 2"));
}

/** Read them: they are what people see. */
TEST ("plugin", "what the quick knobs say on the ready boards")
{
    const Folder folder;
    Opened o ("|", 900, 560);
    o.p.boards().setFolder (folder.file);
    for (const auto& e : std::vector (o.p.boards().all()))
    {
        o.p.boards().load (e);
        o.settle();
        std::cout << "    " << e.name << "\n";
        for (int i = 0; i < kNumQuick; ++i)
        {
            auto& k = o.pedals().quickKnob (i);
            std::cout << "      " << k.getHelpText() << "\n";
            k.mouseEnter (mouse (k, {}, {}, {}));
            read (o);
            k.mouseExit (mouse (k, {}, {}, {}));
        }
    }
}

TEST ("plugin", "Kantele's key is dim where it does nothing, as Railo's is")
{
    Opened o ("| kantele.1");
    auto* tile = o.pedals().tileOf ({ PedalType::Kantele, 1 });
    auto& key = *tile->menus()[1];
    for (const int mode : { 0, 1, 0 })
    {
        set (o.p, "ped_kantele_1_mode", static_cast<float> (mode));
        CHECK (key.isDim() == (mode == 1) && key.getHelpText().contains ("Only Scale") == (mode == 1) && ! tile->menus()[0]->isDim());
    }
    set (o.p, "ped_kantele_1_on", 0);
    CHECK (key.isDim());
}

TEST ("plugin", "an open menu can be read")
{
    Opened o ("pakkanen.1 |");
    auto& look = o.window->getLookAndFeel();
    const auto c = [&] (int id) { return look.findColour (id); };
    using M = juce::PopupMenu;
    CHECK (contrast (c (M::textColourId), c (M::backgroundColourId)) >= 4.5 && contrast (c (M::headerTextColourId), c (M::backgroundColourId)) >= 4.5);
    CHECK (contrast (c (M::highlightedTextColourId), c (M::highlightedBackgroundColourId)) >= 4.5);
    CHECK (contrast (c (juce::TextEditor::textColourId), c (juce::TextEditor::backgroundColourId)) >= 4.5 && contrast (ui::colours::dim, ui::colours::deep) >= 4.5);
    // One that lies in the window, for a machine without a window manager
    auto* m = menuFor (*o.window, o.parameter ("cab_model"));
    auto list = m->list();
    list.addSeparator();
    list.addSectionHeader ("A header");
    list.addItem (99, "Not now", false, false);
    list.setLookAndFeel (&look);
    list.showMenuAsync (juce::PopupMenu::Options().withParentComponent (o.window.get()).withTargetComponent (m).withInitiallySelectedItem (2));
    keep (o, "menu.png");
    CHECK (o.window->getNumChildComponents() > 1);
    juce::PopupMenu::dismissAllActiveMenus();
}

/** Times are of the machine and its other work, so the shortest of many counts. */
TEST ("plugin", "a full board at twice its size is painted fast enough to turn a knob")
{
    Opened o (fullBoards[1], 2 * ui::Window::width, 2 * ui::Window::height, &someMap);
    juce::Image screen (juce::Image::RGB, o.window->getWidth(), o.window->getHeight(), true);
    const auto paint = [&] (const juce::RectangleList<int>* parts)
    {
        juce::Graphics g (screen);
        if (parts != nullptr) g.reduceClipRegion (*parts);
        const auto from = juce::Time::getHighResolutionTicks();
        o.window->paintEntireComponent (g, true);
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - from) * 1000;
    };
    std::cout << "    the first time, all of it: " << paint (nullptr) << " ms\n";
    double all = 1000;
    for (int i = 0; i < 10; ++i) all = std::min (all, paint (nullptr));
    std::cout << "    all of it again: " << all << " ms\n";
    double worst = 0;
    juce::String slowest;
    const auto turn = [&] (ui::Knob& k, const ui::Tile* tile)
    {
        juce::RectangleList<int> parts (o.window->getLocalArea (&k, k.getLocalBounds()));
        if (tile != nullptr) parts.add (o.window->getLocalArea (tile, juce::Rectangle<int> (0, 40, ui::Tile::width, ui::Tile::headerHeight - 40))); // the print may follow
        double least = 1000;
        for (int i = 0; i < 12; ++i)
        {
            k.setValue (0.2 + 0.05 * i, juce::sendNotificationSync);
            least = std::min (least, paint (&parts));
        }
        if (least > worst) { worst = least; slowest = k.getTitle(); }
    };
    for (int place = 0; place <= ui::lastPlace (o.p.board().order()); ++place)
        for (auto& k : o.pedals().tileAt (place)->knobs()) turn (*k, o.pedals().tileAt (place));
    for (int i = 0; i < kNumQuick; ++i) turn (o.pedals().quickKnob (i), nullptr);
    // Prints. It fails only at four times the target, because the machines that build this are shared and slow.
    std::cout << "    the slowest knob is " << slowest << ", a turn takes " << worst << " ms (target 4)" << (worst > 4 ? "  MISSED" : "") << "\n";
    CHECK (worst < 4 * 4);
}

/** POLJIN_PICTURES=<folder> keeps them: an empty board, 6 and 12 pedals in three sizes, with the tuner's and the input step's beside. */
TEST ("plugin", "pictures of the look")
{
    for (const auto& [name, order] : { std::pair { "empty", "|" }, { "six", "paine.1 pakkanen.1 kantele.1 | kaamos.1 kaiku.1 jarvenjaa.1" }, { "twelve", fullBoards[0] }, { "twelve-b", fullBoards[2] } })
        for (const int w : { 900, 1180, 2360 })
        {
            Opened o (order, w, w == 900 ? 560 : w * 740 / 1180, &someMap);
            set (o.p, "quick_drive", 0.7f);
            set (o.p, "quick_space", 0.38f);
            set (o.p, "cab_blend", 0.35f);
            if (juce::String (name) == "twelve") for (const char* id : { "ped_halla_1_on", "ped_kide_1_on", "ped_paine_1_on" }) set (o.p, id, 0);
            if (juce::String (name) == "twelve-b") for (const char* id : { "amp_on", "cab_on", "ped_kaamos_2_on" }) set (o.p, id, 0);
            if (juce::String (name) == "six") o.pedals().choose (1);
            o.settle();
            keep (o, ("look-" + juce::String (name) + "-" + juce::String (w) + ".png").toRawUTF8());
            CHECK (o.picture().getWidth() == w);
        }
}
