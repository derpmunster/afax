// The quick knobs and the ready boards in the plugin: what moves, what is kept, and the way back.
#include "../AllocationCounter.h"
#include "../Test.h"
#include "../Tools.h"
#include "plugin/PluginProcessor.h"
#include <algorithm>
#include <chrono>
#include <functional>

using namespace poljin;
using namespace testtools;

TEST ("quick", "what it costs to pass every parameter on in each block")
{
    PluginProcessor p;
    p.board().setOrder (board ("pakkanen.1 ahjo.1 | revontuli.1 kaiku.1 usva.1"));
    p.setRateAndBufferSizeDetails (48000, 64);
    p.prepareToPlay (48000, 64);
    juce::AudioBuffer<float> audio (2, 64);
    juce::MidiBuffer midi;
    const auto turned = p.parameters().getParameter ("quick_space");
    const auto perBlock = [&] (bool turning)
    {
        // A block of no samples does nothing but this.
        juce::AudioBuffer<float> none (audio.getArrayOfWritePointers(), 2, 0);
        std::vector<double> took;
        for (int k = 0; k < 400; ++k)
        {
            const auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < 100; ++i)
            {
                if (turning) turned->setValue (static_cast<float> (i % 50) / 49.0f);
                p.processBlock (none, midi);
            }
            took.push_back (std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - start).count() / 100);
        }
        std::sort (took.begin(), took.end());
        return took[200];
    };
    const double still = perBlock (false), turning = perBlock (true);
    std::cout << "    microseconds in each block: " << still << " (" << still * 0.075 << " % of a core at 64 samples), and " << turning << " while a quick knob turns\n";
    CHECK (turning < 100);
}

namespace {

juce::RangedAudioParameter& parameter (PluginProcessor& p, const juce::String& id)
{
    auto* found = p.parameters().getParameter (id);
    if (found == nullptr) throw std::runtime_error (id.toStdString());
    return *found;
}
float plain (PluginProcessor& p, const juce::String& id) { auto& one = parameter (p, id); return one.convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (one).getValue()); }
void set (PluginProcessor& p, const juce::String& id, float v) { auto& one = parameter (p, id); one.setValueNotifyingHost (one.convertTo0to1 (v)); }
std::vector<float> everything (PluginProcessor& p)
{
    std::vector<float> all;
    for (auto* one : p.inOrder()) all.push_back (static_cast<juce::AudioProcessorParameter*> (one)->getValue());
    return all;
}
void start (PluginProcessor& p, int block = 256) { p.setRateAndBufferSizeDetails (48000, block); p.prepareToPlay (48000, block); }

/** `during` is called before every block with its first sample. */
Stereo through (PluginProcessor& p, const Buffer& x, int block = 256, const std::function<void (std::size_t)>& during = {})
{
    Stereo out { x, x };
    juce::MidiBuffer midi;
    for (std::size_t at = 0; at < x.size(); at += static_cast<std::size_t> (block))
    {
        if (during) during (at);
        float* channels[] { out.l.data() + at, out.r.data() + at };
        juce::AudioBuffer<float> part (channels, 2, static_cast<int> (std::min (x.size() - at, static_cast<std::size_t> (block))));
        p.processBlock (part, midi);
    }
    return out;
}

QuickMap quickMap (std::string_view text)
{
    std::string why;
    const auto map = parseQuick (text, why);
    if (! map) throw std::runtime_error (why);
    return *map;
}

void copyState (PluginProcessor& from, PluginProcessor& to)
{
    juce::MemoryBlock state;
    from.getStateInformation (state);
    to.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
}

/** A folder of its own that is gone afterwards. */
struct Folder
{
    Folder() : file (juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("poljin-boards", {}, false)) {}
    ~Folder() { file.deleteRecursively(); }
    juce::File file;
};

const Boards::Entry& called (Boards& b, const juce::String& name)
{
    for (const auto& e : b.all()) if (e.name == name) return e;
    throw std::runtime_error (name.toStdString());
}

/** Counts what a host hears of. */
struct Host final : juce::AudioProcessorListener
{
    explicit Host (PluginProcessor& own) : p (own) { p.addListener (this); }
    ~Host() override { p.removeListener (this); }
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override { ++changes; outside += open != index; juce::MemoryBlock state; if (changes % 40 == 1) p.getStateInformation (state); }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { told += d.nonParameterStateChanged; }
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override { ++begun; outside += open != -1; open = index; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override { ++ended; outside += open != index; open = -1; }
    PluginProcessor& p;
    int changes = 0, begun = 0, ended = 0, outside = 0, told = 0, open = -1;
};

} // namespace

TEST ("quick", "the usual map follows the board, one of the project's own stays, and undo brings both back")
{
    PluginProcessor p;
    auto& b = p.board();
    b.setOrder (board ("| usva.1"));
    CHECK (! b.hasOwnQuick() && b.quick() == usualQuick (board ("| usva.1")));
    b.setOrder (board ("pakkanen.1 | usva.1"));
    CHECK (b.quick() == usualQuick (board ("pakkanen.1 | usva.1")) && b.quick() != usualQuick (board ("| usva.1")));
    const auto own = quickMap ("space: ped_usva_1_size +0.3");
    CHECK (b.setQuick (own) && b.hasOwnQuick() && b.quick() == own);
    b.setOrder (board ("| usva.1"));
    CHECK (b.quick() == own);
    CHECK (b.setQuick ({}) && b.quick() == usualQuick (board ("| usva.1")));
    b.undo();
    CHECK (b.quick() == own && b.order() == board ("| usva.1"));
    b.undo();
    CHECK (b.quick() == own && b.order() == board ("pakkanen.1 | usva.1"));
    b.undo();
    CHECK (! b.hasOwnQuick() && b.order() == board ("pakkanen.1 | usva.1"));
    b.redo();
    CHECK (b.quick() == own);
    QuickMap bad;
    bad[0].push_back ({ "input_gain", 1 });
    CHECK (! b.setQuick (bad) && b.quick() == own);
}

TEST ("quick", "a map is saved with the project, and one that can't be read is the usual one")
{
    const auto own = quickMap ("drive: amp_gain -0.35; space: ped_usva_1_blend +0.45");
    for (const auto& map : { std::optional (own), std::optional (QuickMap {}), std::optional<QuickMap>() })
    {
        PluginProcessor a, b;
        b.board().setQuick (own); // what was there before goes
        a.board().setOrder (board ("pakkanen.1 | usva.1"));
        a.board().setQuick (map);
        set (a, "quick_space", 0.9f);
        copyState (a, b);
        CHECK (b.board().hasOwnQuick() == map.has_value() && b.board().quick() == a.board().quick() && b.board().order() == a.board().order());
        const auto x = guitar (2);
        for (auto* p : { &a, &b }) start (*p);
        const auto one = through (a, x), two = through (b, x);
        CHECK (one.l == two.l && one.r == two.r);
        // And saved again it isn't an old one that comes back
        a.board().setQuick ({});
        copyState (a, b);
        CHECK (! b.board().hasOwnQuick());
    }
    for (const auto* bad : { "nonsense", "drive: input_gain +1", "drive: ped_later_1_knob +0.2", "drive: amp_gain +99999999999999999999" })
    {
        PluginProcessor p;
        auto state = p.parameters().copyState();
        state.setProperty ("board", "| kaiku.1", nullptr);
        state.setProperty ("quick", bad, nullptr);
        state.setProperty ("ready", bad, nullptr);
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*state.createXml(), block);
        p.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
        CHECK (! p.board().hasOwnQuick() && p.board().quick() == usualQuick (board ("| kaiku.1")) && p.boards().current().name.isEmpty());
    }
}

TEST ("quick", "a quick knob is heard, its pedal's own parameter stays, and the host is told of the longer tail")
{
    const auto x = guitar (3);
    PluginProcessor p, still;
    for (auto* q : { &p, &still }) { q->board().setOrder (board ("| usva.1")); start (*q); }
    const double tail = p.getTailLengthSeconds();
    const float own = plain (p, "ped_usva_1_blend");
    set (p, "quick_space", 1);
    CHECK (p.getTailLengthSeconds() > 1.3 * tail);
    const auto a = through (p, x), b = through (still, x);
    CHECK (a.l != b.l && juce::exactlyEqual (plain (p, "ped_usva_1_blend"), own));
    set (p, "quick_space", 0.5f);
    CHECK (juce::exactlyEqual (p.getTailLengthSeconds(), tail));
}

//============================================================================== ready boards
TEST ("quick", "the ready boards are in the plugin, by category and by search")
{
    PluginProcessor p;
    auto& boards = p.boards();
    const Folder folder;
    boards.setFolder (folder.file);
    const auto files = juce::File (POLJIN_CONTENT).getChildFile ("boards").findChildFiles (juce::File::findFiles, false, "*.board");
    CHECK (boards.all().size() == static_cast<std::size_t> (files.size()) && files.size() >= 5);
    for (const auto& file : files)
    {
        std::string why;
        const auto b = parseBoardFile (file.loadFileAsString().toStdString(), why);
        CHECK (b.has_value() && *called (boards, juce::String::fromUTF8 (b->name.c_str())).board == *b);
    }
    const auto categories = boards.categories();
    CHECK (categories.indexOf ("Clean") == 0 && categories.indexOf ("Clean") < categories.indexOf ("Metal") && categories.indexOf ("Metal") < categories.indexOf ("Ambient"));
    CHECK (boards.find ({}, "Metal").size() >= 1 && boards.find ({}, "Metal")[0].category == "Metal" && boards.find ("no such thing").empty());
    CHECK (boards.find ("fuzz WAVE").size() >= 1 && boards.find ("north halla").size() == 1 && boards.find ("north halla", "Clean").empty());
    CHECK (! boards.find ({}).empty() && boards.find ({}).size() == boards.all().size());
}

TEST ("quick", "loading a ready board sets what is on it, resets the rest, leaves the player's own alone, and is one step of undo")
{
    PluginProcessor p;
    auto& boards = p.boards();
    const Folder folder;
    boards.setFolder (folder.file);
    p.board().setOrder (board ("ahjo.1 kide.2 | usva.1"));
    p.board().setQuick (quickMap ("space: ped_usva_1_size +0.3"));
    for (const auto& [id, v] : { std::pair { "input_gain", 4.5f }, { "tuner", 1.0f }, { "bypass", 1.0f }, { "output_gain", -7.0f }, { "ped_ahjo_1_gain", 0.91f }, { "ped_ahjo_1_on", 0.0f }, { "ped_kide_2_bits", 0.77f }, { "ped_usva_1_size", 0.12f },
                                 { "amp_model", 2.0f }, { "quick_drive", 0.8f }, { "ped_railo_1_mode", 2.0f } }) set (p, id, v);
    const auto before = everything (p);
    const auto quickBefore = p.board().quick();
    CHECK (boards.current().name.isEmpty() && ! boards.current().changed);

    const auto wall = called (boards, "North Wall");
    {
        Host host (p);
        boards.load (wall);
        std::cout << "    " << host.changes << " parameters changed\n";
        CHECK (host.changes > 10 && host.begun == host.changes && host.ended == host.changes && host.outside == 0 && host.told > 0);
    }
    CHECK (p.board().order() == wall.board->order && p.board().quick() == *wall.board->quick && p.board().hasOwnQuick());
    const auto check = [&] (const BoardFile& file)
    {
        for (const auto& one : paramTable())
        {
            float wanted = one.def;
            for (const auto& [id, v] : file.values) if (id == one.id) wanted = v;
            const juce::String id (std::string (one.id));
            if (id == "input_gain") wanted = 4.5f;
            if (id == "tuner" || id == "bypass") wanted = 1;
            CHECK (std::abs (plain (p, id) - wanted) < 1e-5f);
        }
        for (const auto& one : pedalParams())
        {
            float wanted = one.def;
            for (const auto& [id, v] : file.values) if (id == one.id) wanted = v;
            CHECK (std::abs (plain (p, one.id) - wanted) < 1e-5f);
        }
    };
    check (*wall.board);
    CHECK (boards.current().name == "North Wall" && boards.current().category == "Shoegaze" && ! boards.current().changed && ! boards.current().own);
    const auto loaded = everything (p);

    set (p, "input_gain", -2);
    CHECK (! boards.current().changed); // it isn't the board's
    set (p, "input_gain", 4.5f);
    set (p, "ped_kide_1_bits", 0.1f);
    CHECK (! boards.current().changed); // neither is a pedal that stands on the shelf
    set (p, "ped_kide_1_bits", pedalParams()[static_cast<std::size_t> (findPedalParam ("ped_kide_1_bits"))].def);
    set (p, "ped_halla_1_fuzz", 0.1f);
    CHECK (boards.current().changed);
    set (p, "ped_halla_1_fuzz", 0.6f);
    CHECK (! boards.current().changed);
    p.board().setOrder (board ("halla.1 | usva.1"));
    CHECK (boards.current().changed && boards.current().name == "North Wall");
    p.board().undo();
    CHECK (! boards.current().changed);

    p.board().undo();
    CHECK (everything (p) == before && p.board().order() == board ("ahjo.1 kide.2 | usva.1") && p.board().quick() == quickBefore && boards.current().name.isEmpty());
    p.board().redo();
    CHECK (everything (p) == loaded && p.board().order() == wall.board->order && boards.current().name == "North Wall" && ! boards.current().changed);

    // One after another, and the project keeps the name
    const auto light = called (boards, "Last Light");
    boards.load (light);
    check (*light.board);
    CHECK (! p.board().hasOwnQuick());
    PluginProcessor other;
    copyState (p, other);
    CHECK (other.boards().current().name == "Last Light" && ! other.boards().current().changed);
    set (other, "quick_bite", 0.8f);
    CHECK (other.boards().current().changed);
    PluginProcessor third;
    copyState (other, third);
    CHECK (third.boards().current().name == "Last Light" && third.boards().current().changed);
    p.board().undo();
    CHECK (everything (p) == loaded && boards.current().name == "North Wall");
    // Every other one, too
    for (const auto& e : std::vector (boards.all())) { boards.load (e); check (*e.board); CHECK (! boards.current().changed && boards.current().name == e.name); }
}

TEST ("quick", "a user's boards: saved, renamed and deleted, with any name")
{
    const Folder folder;
    PluginProcessor p, other;
    auto& boards = p.boards();
    boards.setFolder (folder.file);
    other.boards().setFolder (folder.file);
    const auto x = guitar (3);
    p.board().setOrder (board ("ahjo.1 | kaiku.1 usva.1"));
    p.board().setQuick (quickMap ("drive: ped_ahjo_1_gain +0.35, amp_gain +0.2; space: ped_usva_1_blend +0.6"));
    for (const auto& [id, v] : { std::pair { "ped_ahjo_1_gain", 0.8f }, { "quick_drive", 0.9f }, { "quick_space", 0.7f }, { "amp_model", 3.0f }, { "ped_usva_1_mode", 15.0f }, { "ped_kaiku_1_time", 0.123456f } }) set (p, id, v);
    // What a file system won't have, and letters of all kinds
    const juce::String names[] { juce::String::fromUTF8 ("J\xC3\xA4\xC3\xA4 / \xE5\xA4\x9C: \"why?\" <*> #1 = |"), "CON", "con", "a:b", "a/b", "..", "tail.", juce::String::fromUTF8 ("\xF0\x9F\x8E\xB8") };
    for (const auto& name : names)
    {
        CHECK (! boards.isTaken (name));
        CHECK (boards.save (name, {}, "For a test", { "one", "two, three" }).isEmpty() && boards.isTaken (name));
        CHECK (boards.current().name == name && boards.current().own && ! boards.current().changed && boards.current().category == Boards::usualCategory);
    }
    other.boards().refresh();
    CHECK (folder.file.getNumberOfChildFiles (juce::File::findFiles) == static_cast<int> (std::size (names)) && other.boards().unreadable().isEmpty());
    CHECK (called (other.boards(), names[0]).tags == juce::StringArray ({ "one", "two", "three" }) && other.boards().categories().contains (Boards::usualCategory));

    // It sounds as it did, though the quick knobs rest
    other.boards().load (called (other.boards(), names[0]));
    CHECK (juce::exactlyEqual (plain (other, "quick_drive"), 0.5f) && std::abs (plain (other, "ped_ahjo_1_gain") - 1) < 1e-5f && juce::exactlyEqual (plain (other, "ped_usva_1_mode"), static_cast<float> (pedalInfo (PedalType::Usva).menus[0].count - 1)));
    for (auto* q : { &p, &other }) start (*q);
    auto a = through (p, x);
    const auto b = through (other, x);
    for (std::size_t i = 0; i < x.size(); ++i) a.l[i] -= b.l[i];
    CHECK_NEAR ("saved with turned quick knobs and loaded, difference in dB", rmsDb (a.l) - rmsDb (b.l), -200, 140);

    // Written over
    set (p, "amp_gain", 0.2f);
    CHECK (boards.current().changed && boards.save (names[1], "Pop").isEmpty() && ! boards.current().changed);
    CHECK (folder.file.getNumberOfChildFiles (juce::File::findFiles) == static_cast<int> (std::size (names)) && called (boards, names[1]).category == "Pop");
    CHECK (boards.save ("  ", {}).isNotEmpty());

    // Renamed
    CHECK (boards.rename (called (boards, names[1]), names[2]).isNotEmpty()); // taken
    CHECK (boards.rename (called (boards, names[1]), "Two\nlines ").isEmpty() && ! boards.isTaken (names[1]) && boards.isTaken ("Two lines"));
    CHECK (boards.current().name == "Two lines" && ! boards.current().changed);
    CHECK (boards.rename (called (boards, "Glass Morning"), "Mine").isNotEmpty() && boards.remove (called (boards, "Glass Morning")).isNotEmpty());
    // A name that somebody has changed inside a file, which is where a new board of the old name would go
    const auto file = called (boards, names[3]).file;
    file.replaceWithText (file.loadFileAsString().replace ("name = a:b", "name = changed"), false, false, "\n");
    boards.refresh();
    CHECK (boards.save (names[3], {}).isEmpty() && boards.isTaken ("changed") && boards.isTaken (names[3]));
    CHECK (boards.remove (called (boards, names[3])).isEmpty() && boards.rename (called (boards, "changed"), names[3]).isEmpty() && boards.isTaken (names[3]) && ! boards.isTaken ("changed"));

    // One that can't be read is said, and the others are there
    folder.file.getChildFile ("bad.board").replaceWithText ("poljin board 1\nname = B\ncategory = C\nboard = |\namp_gian = 1\n");
    boards.refresh();
    CHECK (boards.unreadable().size() == 1 && boards.unreadable()[0] == "bad.board, line 5: there is no parameter called 'amp_gian'" && boards.isTaken (names[0]));

    for (const auto& e : std::vector (boards.all())) if (e.own) CHECK (boards.remove (e).isEmpty());
    CHECK (folder.file.getNumberOfChildFiles (juce::File::findFiles) == 1 && std::none_of (boards.all().begin(), boards.all().end(), [] (const auto& e) { return e.own; }));

    // Where nothing can be written, it says so
    const auto blocked = folder.file.getChildFile ("file");
    blocked.replaceWithText ("x");
    boards.setFolder (blocked);
    CHECK (boards.save ("Name", {}).isNotEmpty());
}

TEST ("quick", "loading ready boards while it plays: no click, no jump in level, no allocation")
{
    // An even buzz, in which a click has nothing to hide behind
    Buffer x (48000 * 14);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        double v = 0;
        for (int k = 1; k <= 12; ++k) v += std::sin (2 * 3.14159265358979 * 100 * k * static_cast<double> (i) / 48000 + 0.7 * k * k) / k;
        x[i] = static_cast<float> (0.08 * v);
    }
    PluginProcessor p;
    const Folder folder;
    p.boards().setFolder (folder.file);
    const auto all = p.boards().all();
    start (p, 64);
    p.boards().load (all[0]);
    p.reset();
    std::vector<std::size_t> loads;
    int allocations = 0;
    Stereo out { x, x };
    juce::MidiBuffer midi;
    std::size_t next = 0;
    for (std::size_t at = 0; at < x.size(); at += 64)
    {
        if (at >= 96000 && at % 96000 == 0)
        {
            loads.push_back (at);
            if (loads.size() == 6) p.board().undo();
            else p.boards().load (all[++next % all.size()]);
        }
        float* channels[] { out.l.data() + at, out.r.data() + at };
        juce::AudioBuffer<float> part (channels, 2, 64);
        const AllocationCounter counter;
        p.processBlock (part, midi);
        allocations += counter.count();
    }
    CHECK_NEAR ("allocations", allocations, 0, 0);
    const auto peak = [&] (std::size_t from, std::size_t to) { float most = 0; for (auto i = from; i < std::min (to, out.l.size()); ++i) most = std::max (most, std::abs (out.l[i])); return 20 * std::log10 (most + 1e-9); };
    const auto heard = tkt::measure::clicks (out.l, 48000);
    for (const auto at : loads)
    {
        int clicks = 0;
        for (const auto& c : heard) if (const double s = c.seconds * 48000 - static_cast<double> (at); s > -480 && s < 24000) ++clicks;
        const double before = peak (at - 24000, at), during = peak (at, at + 9600), after = peak (at + 48000, at + 96000);
        std::cout << "    at " << static_cast<double> (at) / 48000 << " s: " << clicks << " clicks, peaks " << before << " before, " << during << " during, " << after << " dBFS after\n";
        CHECK (clicks == 0);
        CHECK (during < std::max (before, after) + 3);
        // No gap: every 20 ms there is something
        for (auto i = at; i < at + 12000; i += 960) CHECK (rmsDb (Buffer (out.l.begin() + static_cast<std::ptrdiff_t> (i), out.l.begin() + static_cast<std::ptrdiff_t> (i) + 960)) > std::min (before, after) - 30);
    }
}
