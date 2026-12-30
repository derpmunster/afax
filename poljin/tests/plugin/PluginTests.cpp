// The plugin without a host: what it saves, how it bypasses, and that its window opens.
#include "../AllocationCounter.h"
#include "../Test.h"
#include "../Tools.h"
#include "../../tools/looks/Bench.h"
#include "../../tools/looks/Enamel.h"
#include "../../tools/looks/Fells.h"
#include "plugin/PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Window.h"
#include <algorithm>
#include <cmath>
#include <set>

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

/** A plugin with its window open. */
struct Opened
{
    explicit Opened (const char* order, int w = ui::Window::width, int h = ui::Window::height)
    {
        p.board().setOrder (board (order));
        window.reset (dynamic_cast<ui::Window*> (p.createEditor()));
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
    std::unique_ptr<ui::Window> window;
};

/** What the amp, the cabinet and 12 pedals together can be set to: every type is on one of the two. */
constexpr const char* fullBoards[] { "routa.1 paine.1 isku.1 pakkanen.1 ahjo.1 halla.1 | railo.1 kide.1 avanto.1 tuisku.1 revontuli.1 napa.1",
                                     "paine.2 napa.2 | kaiku.1 kaiku.2 usva.1 usva.2 revontuli.2 tuisku.2 avanto.2 railo.2 halla.2 pakkanen.2",
                                     "routa.2 isku.2 ahjo.2 kide.2 hoyry.1 | hoyry.2" };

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
            if (id == "bypass" || id == "tuner" || id.startsWith ("quick_")) continue;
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

/** The three looks to pick from, on the true window. POLJIN_PICTURES=<folder> keeps them as A.png, B.png and C.png at
    twice the size, POLJIN_LOOK=A draws only one, and POLJIN_PICTURE_BOARD sets the board. */
TEST ("plugin", "the look sketches draw the whole window with no text cut off")
{
    looks::Enamel a;
    looks::Fells b;
    looks::Bench c;
    const auto env = [] (const char* name, const char* otherwise) { return juce::SystemStats::getEnvironmentVariable (name, otherwise); };
    for (const auto& [name, style] : { std::pair<const char*, ui::Style*> { "A", &a }, { "B", &b }, { "C", &c } })
    {
        if (! env ("POLJIN_LOOK", name).containsIgnoreCase (name)) continue;
        ui::useStyle (style);
        std::vector<ui::Written> all;
        ui::written = &all;
        {
            Opened full (fullBoards[1], 900, 560);
            full.picture();
        }
        {
            Opened o (env ("POLJIN_PICTURE_BOARD", "paine.1 pakkanen.1 | kaiku.1 usva.1").toRawUTF8(), 2 * ui::Window::width, 2 * ui::Window::height);
            for (const auto& [id, v] : { std::pair { "ped_pakkanen_1_drive", 0.45f }, { "ped_kaiku_1_repeats", 0.55f }, { "ped_usva_1_blend", 0.4f }, { "cab_blend", 0.35f }, { "amp_gain", 0.4f } }) set (o.p, id, v);
            o.picture();
            if (const auto folder = env ("POLJIN_PICTURES", ""); folder.isNotEmpty()) o.save (juce::File (folder).getChildFile (juce::String (name) + ".png"));
        }
        ui::written = nullptr;
        ui::useStyle (nullptr);
        for (const auto& w : all)
        {
            if (w.needed > w.room + 0.01f) std::cout << "    " << name << " cuts off: " << w.text << "\n";
            CHECK (w.needed <= w.room + 0.01f);
        }
    }
}
