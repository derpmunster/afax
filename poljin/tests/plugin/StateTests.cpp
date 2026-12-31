// What a project and a board of one's own keep: from today's builds, from a newer Poljin, and with recordings of the user's.
#include "../Test.h"
#include "../Tools.h"
#include "plugin/PluginProcessor.h"
#include "../../fl/ParameterOrder.h"
#include "ui/Window.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <map>

using namespace poljin;
using namespace testtools;

namespace {

struct Folder
{
    Folder() { file.createDirectory(); }
    ~Folder() { file.deleteRecursively(); }
    juce::File file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("poljin-state-test", {}, false);
};

juce::RangedAudioParameter& parameter (PluginProcessor& p, const juce::String& id) { return *p.parameters().getParameter (id); }
void set (PluginProcessor& p, const juce::String& id, float v) { parameter (p, id).setValueNotifyingHost (parameter (p, id).convertTo0to1 (v)); }
float plain (PluginProcessor& p, const juce::String& id) { return parameter (p, id).convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (parameter (p, id)).getValue()); }

/** A project as its text, to be changed as another Poljin would have written it. */
juce::ValueTree treeOf (PluginProcessor& p)
{
    juce::MemoryBlock b;
    p.getStateInformation (b);
    return juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (b.getData(), static_cast<int> (b.getSize())));
}
void open (PluginProcessor& p, const juce::ValueTree& t)
{
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary (*t.createXml(), b);
    p.setStateInformation (b.getData(), static_cast<int> (b.getSize()));
}
juce::ValueTree paramOf (const juce::ValueTree& t, const char* id) { return t.getChildWithProperty ("id", juce::String (id)); }

Boards::Entry own (Boards& b, const juce::String& name)
{
    for (const auto& e : b.all()) if (e.own && e.name == name) return e;
    throw std::runtime_error (name.toStdString());
}

/** Any small file that both kinds of recordings are made from. */
juce::File cabinetFile (const Folder& f, const char* name)
{
    const auto file = f.file.getChildFile (name);
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> s = file.createOutputStream();
    const auto w = format.createWriterFor (s, juce::AudioFormatWriterOptions {}.withSampleRate (48000).withNumChannels (1).withBitsPerSample (24));
    juce::AudioBuffer<float> x (1, 1000);
    for (int i = 0; i < 1000; ++i) x.setSample (0, i, std::exp (static_cast<float> (-i) / 100.0f) * (i % 7 == 0 ? 1.0f : -0.1f));
    w->writeFromAudioSampleBuffer (x, 0, 1000);
    return file;
}

} // namespace

TEST ("plugin", "a reset before the first prepare does nothing, as JUCE's VST3 may ask for it")
{
    PluginProcessor p;
    p.reset();
    p.board().setOrder (board ("pakkanen.1 | usva.1"));
    p.reset();
    p.prepareToPlay (48000, 64);
    p.reset();
}

TEST ("plugin", "what a host shows of a parameter, it can also take back, and names of menus in any case")
{
    PluginProcessor p;
    int texts = 0;
    for (auto* one : p.inOrder())
    {
        auto& q = static_cast<juce::AudioProcessorParameter&> (*one);
        for (int i = 0; i < 16; ++i)
        {
            const auto t = q.getText (static_cast<float> (i) / 15.0f, 100);
            for (const auto& typed : { t, t.toUpperCase(), (dynamic_cast<juce::AudioParameterInt*> (one) != nullptr ? " " : "") + t.toLowerCase() })
                if (++texts; q.getText (q.getValueForText (typed), 100) != t) { std::cout << "    " << one->paramID << ": '" << typed << "'\n"; CHECK (false); }
        }
    }
    std::cout << "    " << texts << " texts\n";
    const auto to = [&] (const char* id, const char* typed) { return juce::roundToInt (parameter (p, id).convertFrom0to1 (static_cast<juce::AudioProcessorParameter&> (parameter (p, id)).getValueForText (typed))); };
    CHECK (to ("amp_model", "british crunch") == 2 && to ("amp_model", "2") == 2 && to ("amp_model", "15") == 15 && to ("amp_model", "99") == 15 && to ("amp_model", "nothing like it") == 0);
    CHECK (to ("cab_model", "4x12 vintage") == 3 && to ("cab_model", "3") == 3 && to ("ped_usva_1_mode", "PLATE") == 2 && to ("ped_usva_1_mode", "pla") == 2);
}

TEST ("plugin", "values that are no numbers become defaults, and are not saved again")
{
    for (const char* bad : { "nan", "NaN", "inf", "-inf", "1e999", "", "abc", "2147483648" })
    {
        PluginProcessor p;
        auto t = treeOf (p);
        for (auto c : t) c.setProperty ("value", bad, nullptr);
        for (const char* id : { "version_now", "cabinet_rate", "cabinet_channels" }) t.setProperty (id, bad, nullptr);
        t.setProperty ("cabinet_audio", "6.aaaaaaaa", nullptr);
        open (p, t);
        for (auto* one : p.inOrder())
        {
            const float v = static_cast<juce::AudioProcessorParameter*> (one)->getValue();
            CHECK (std::isfinite (v) && v >= 0 && v <= 1);
            if (! juce::String (bad).containsChar ('2')) CHECK (juce::exactlyEqual (v, one->getDefaultValue()));
        }
        for (const auto& c : treeOf (p)) CHECK (std::isfinite (static_cast<float> (c.getProperty ("value"))) && ! c.getProperty ("value").toString().containsIgnoreCase ("nan"));
    }
    for (const auto& [now, version] : { std::pair { "-2147483648", 0 }, { "2147483647", 3 }, { "-99999999999", -1 }, { "3", 2 }, { "nan", 0 } })
    {
        PluginProcessor p;
        auto t = treeOf (p);
        t.setProperty ("version_now", now, nullptr);
        open (p, t);
        CHECK (version < 0 ? p.board().version() >= 0 && p.board().version() < 4 : p.board().version() == version);
    }
}

//============================================================================== P30
TEST ("plugin", "a project says all that is heard, also what stands at a default, and the usual quick map")
{
    const Folder folder;
    PluginProcessor p;
    p.boards().setFolder (folder.file);
    p.board().setOrder (board ("pakkanen.1 | usva.1"));
    p.board().chooseVersion (1);
    p.board().setOrder (board ("halla.2 | kaiku.1"));
    p.boards().load (p.boards().all()[3]);
    set (p, "amp_gain", 0.77f);
    const auto t = treeOf (p);
    for (const auto& [name, order] : { std::pair { "version_1", board ("pakkanen.1 | usva.1") }, { "ready", p.board().ready()->board.order } })
    {
        const auto text = t.getProperty (name).toString();
        int lines = 0;
        for (const auto& one : paramTable())
            if (! keptByBoards (one.id) && one.param < ParamId::QuickDrive) { ++lines; CHECK (text.contains ("\n" + juce::String (std::string (one.id)) + " = ")); }
        for (const auto& one : pedalParams())
            if (stands (order, one.pedal)) { ++lines; CHECK (text.contains ("\n" + juce::String (one.id) + " = ")); }
        CHECK (text.contains ("\nusual = drive: ") || text.contains ("\nquick = "));
        std::cout << "    " << name << ": " << lines << " values\n";
    }
    CHECK (t.hasProperty ("quick") != t.hasProperty ("quick_usual"));

    // A later Poljin with another usual map: here, this one with a project whose usual map was another one
    const juce::String was = "drive: amp_gain +0.11; space: ped_usva_1_blend +0.33";
    PluginProcessor a;
    a.board().setOrder (board ("pakkanen.1 | usva.1"));
    a.board().chooseVersion (1);
    auto old = treeOf (a);
    CHECK (old.getProperty ("quick_usual").toString() == juce::String (quickText (usualQuick (a.board().order()))));
    old.setProperty ("quick_usual", was, nullptr);
    auto text = old.getProperty ("version_1").toString();
    old.setProperty ("version_1", text.replace ("usual = " + juce::String (quickText (usualQuick (a.board().order()))), "usual = " + was), nullptr);
    PluginProcessor b;
    open (b, old);
    CHECK (quickText (b.board().quick()) == was.toStdString() && b.board().hasOwnQuick());
    b.board().chooseVersion (0);
    CHECK (quickText (b.board().quick()) == was.toStdString() && b.board().hasOwnQuick());
    // And where it is the same, the map goes on following the board.
    PluginProcessor c;
    open (c, treeOf (a));
    CHECK (! c.board().hasOwnQuick() && c.board().takeNews().words.isEmpty());
    c.board().chooseVersion (0);
    CHECK (! c.board().hasOwnQuick());
}

TEST ("plugin", "a project of 2026-12-31 opens as it was")
{
    PluginProcessor p;
    auto t = p.parameters().copyState();
    t.setProperty ("format", 1, nullptr);
    t.setProperty ("board", "pakkanen.1 | usva.1", nullptr);
    paramOf (t, "ped_pakkanen_1_drive").setProperty ("value", 0.8f, nullptr);
    t.setProperty ("version_now", "2", nullptr);
    // Only what differs, and no usual map
    const juce::String one = "poljin board 1\nname = \ncategory = \ntags = \nfor = \nboard = isku.1 | kaiku.1\nquick = space: ped_kaiku_1_blend +0.4\n\namp_model = 2   # British Crunch\namp_gain = 0.31\nquick_space = 0.8\nped_kaiku_1_mode = 1   # Free\n";
    t.setProperty ("version_1", one, nullptr);
    t.setProperty ("version_1_ready", one.replace ("name = ", "name = Old One").replace ("category = ", "category = Pop").replace ("quick_space = 0.8\n", ""), nullptr);
    open (p, t);
    CHECK (p.board().takeNews().words.isEmpty() && p.board().version() == 1 && p.board().order() == board ("pakkanen.1 | usva.1") && ! p.board().hasOwnQuick() && p.boards().current().name.isEmpty());
    CHECK_NEAR ("the knob", plain (p, "ped_pakkanen_1_drive"), 0.8, 1e-5);
    p.board().chooseVersion (0);
    CHECK (p.board().order() == board ("isku.1 | kaiku.1") && p.board().hasOwnQuick() && p.boards().current().name == "Old One" && p.boards().current().changed);
    CHECK (juce::roundToInt (plain (p, "amp_model")) == 2 && std::abs (plain (p, "amp_gain") - 0.31f) < 1e-5f && std::abs (plain (p, "quick_space") - 0.8f) < 1e-5f && juce::roundToInt (plain (p, "ped_kaiku_1_mode")) == 1);
}

//============================================================================== from a newer Poljin
TEST ("plugin", "a pedal that isn't known keeps its place in the text of a board")
{
    std::string why;
    for (const std::string text : { "laine.1 pakkanen.1 | usva.1", "pakkanen.1 laine.1 | usva.1 meri.2", "laine.1 |", "| laine.1", "pakkanen.3 | laine.1 usva.1", "pakkanen.1 laine.1 meri.1 routa.1 |" })
    {
        std::vector<Stranger> strangers;
        const auto b = parseBoard (text, why, &strangers);
        CHECK (b.has_value() && ! strangers.empty() && ! parseBoard (text, why));
        if (b) CHECK (boardText (*b, strangers) == text);
    }
    std::vector<Stranger> s;
    CHECK (boardText (*parseBoard ("pakkanen.1 laine.1 | usva.1 meri.2", why, &s), s) == "pakkanen.1 laine.1 | usva.1 meri.2");
    CHECK (boardText (board ("|"), s) == "laine.1 | meri.2" && boardText (board ("routa.1 isku.1 | kide.1 kaiku.1"), s) == "routa.1 laine.1 isku.1 | kide.1 meri.2 kaiku.1");
    // More than there is room for
    s.clear();
    const std::string many = "routa.1 paine.1 isku.1 pakkanen.1 ahjo.1 halla.1 railo.1 kide.1 avanto.1 tuisku.1 revontuli.1 napa.1 kaiku.1 | usva.1";
    const auto b = parseBoard (many, why, &s);
    CHECK (b && b->count == kMaxOnBoard && s.size() == 2 && boardText (*b, s) == many);
    for (const char* bad : { "pakkanen.1", "laine |", "la#ine.1 |", ".1 |", "laine.1 laine.1 |", "pakkanen.1 pakkanen.1 |", "| |" }) { s.clear(); CHECK (! parseBoard (bad, why, &s)); }
}

TEST ("plugin", "a project from a newer Poljin opens with all that is known, says once what isn't, and keeps it")
{
    PluginProcessor newer;
    newer.board().setOrder (board ("pakkanen.1 | usva.1"));
    set (newer, "ped_pakkanen_1_drive", 0.9f);
    newer.board().chooseVersion (1);
    newer.board().chooseVersion (2);
    auto t = treeOf (newer);
    const auto add = [&] (const char* id, float v) { t.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", v } }), nullptr); };
    t.setProperty ("board", "pakkanen.1 laine.1 | usva.1", nullptr);
    t.setProperty ("quick_usual", "drive: ped_laine_1_height +0.3, amp_gain +0.2", nullptr);
    add ("ped_laine_1_height", 0.4f);
    add ("ped_laine_2_height", 0.7f); // on its shelf
    add ("room_size", 0.6f);
    const auto one = t.getProperty ("version_1").toString().replace ("board = pakkanen.1 | usva.1", "board = pakkanen.1 | meri.1 usva.1") + "ped_meri_1_mode = 3   # Storm\nroom_size = 0.2\nped_usva_1_grain = 0.1\n";
    t.setProperty ("version_1", one, nullptr);
    t.setProperty ("version_2", "poljin board 2\nall = different\n", nullptr);

    PluginProcessor p;
    open (p, t);
    CHECK (p.board().order() == board ("pakkanen.1 | usva.1") && std::abs (plain (p, "ped_pakkanen_1_drive") - 0.9f) < 1e-5f && p.board().hasVersion (0) && ! p.board().hasVersion (1));
    const auto news = p.board().takeNews();
    std::cout << "    " << news.title << "\n    " << news.words.replace ("\n", "\n    ") << "\n";
    CHECK (news.words.contains ("On the board: Laine.") && news.words.contains ("In version 1: Meri.") && news.words.contains ("In version 2: nothing"));
    CHECK (p.board().takeNews().words.isEmpty());
    open (p, t);
    CHECK (p.board().takeNews().words.isEmpty()); // said once

    const auto valueOf = [] (const juce::ValueTree& in, const char* id) { return static_cast<float> (paramOf (in, id).getProperty ("value", -1)); };
    const auto whole = [&] (const juce::ValueTree& now)
    {
        CHECK (now.getProperty ("board").toString() == "pakkanen.1 laine.1 | usva.1" && now.getProperty ("quick").toString() == t.getProperty ("quick_usual").toString());
        CHECK (std::abs (valueOf (now, "ped_laine_1_height") - 0.4f) < 1e-6f && std::abs (valueOf (now, "room_size") - 0.6f) < 1e-6f && std::abs (valueOf (now, "ped_laine_2_height") - 0.7f) < 1e-6f);
        const auto text = now.getProperty ("version_1").toString();
        CHECK (text.contains ("board = pakkanen.1 | meri.1 usva.1\n") && text.contains ("ped_meri_1_mode = 3\n") && text.contains ("room_size = 0.2\n") && text.contains ("ped_usva_1_grain = 0.1\n") && text.contains ("ped_pakkanen_1_drive = 0.9\n"));
        CHECK (now.getProperty ("version_2").toString() == "poljin board 2\nall = different\n");
    };
    whole (treeOf (p));

    // Through the versions and back, with undo, they go along.
    p.board().chooseVersion (0);
    CHECK (p.board().strangers() == juce::StringArray ("Meri"));
    const auto other = treeOf (p);
    CHECK (other.getProperty ("board").toString() == "pakkanen.1 | meri.1 usva.1" && juce::roundToInt (valueOf (other, "ped_meri_1_mode")) == 3 && other.getProperty ("version_3").toString().contains ("ped_laine_1_height = 0.4\n"));
    PluginProcessor again;
    open (again, other);
    again.board().chooseVersion (2);
    CHECK (treeOf (again).getProperty ("board").toString() == "pakkanen.1 laine.1 | usva.1" && std::abs (valueOf (treeOf (again), "ped_laine_1_height") - 0.4f) < 1e-6f);
    p.board().undo();
    whole (treeOf (p));
    // Moved pedals leave it there, a ready board takes it away, and undo brings it back.
    p.board().setOrder (board ("routa.1 pakkanen.1 | usva.1"));
    CHECK (treeOf (p).getProperty ("board").toString() == "routa.1 laine.1 pakkanen.1 | usva.1");
    const Folder folder;
    p.boards().setFolder (folder.file);
    p.boards().load (p.boards().all()[0]);
    CHECK (p.board().strangers().isEmpty() && ! treeOf (p).getProperty ("board").toString().contains ("laine"));
    p.board().undo();
    p.board().undo();
    whole (treeOf (p));
    // A board of one's own is one that this Poljin can read, and says what it leaves out.
    CHECK (p.boards().notSaved().contains ("Laine") && p.boards().save ("Mine", {}).isEmpty() && p.boards().unreadable().isEmpty() && p.boards().isTaken ("Mine"));
}

TEST ("plugin", "a newer Poljin's quick knobs keep what is known, and what isn't stays in the project")
{
    PluginProcessor p;
    p.board().setOrder (board ("pakkanen.1 | usva.1"));
    p.board().chooseVersion (1);
    auto t = treeOf (p);
    const juce::String map = "drive: ped_pakkanen_1_drive +0.4, ped_pakkanen_1_sag +0.2, amp_heat -0.1; space: ped_usva_1_blend +0.5";
    t.setProperty ("board", "pakkanen.1 | usva.1", nullptr);
    t.removeProperty ("quick_usual", nullptr);
    t.setProperty ("quick", map + "; shimmer: amp_gain +0.3", nullptr);
    t.setProperty ("version_1", t.getProperty ("version_1").toString().replace ("usual = ", "quick = body: room_size +0.5, amp_bass +0.2\nusual = "), nullptr);
    open (p, t);
    CHECK (p.board().hasOwnQuick() && p.board().quick()[0].size() == 3 && p.board().quick()[4].size() == 1);
    const auto plan = quickPlan (p.board().quick(), p.board().order());
    CHECK (plan.targets.size() == 2);
    const auto news = p.board().takeNews();
    CHECK (news.words.contains ("The quick knobs move something") && news.words.contains ("In version 1: the quick knobs"));
    CHECK (treeOf (p).getProperty ("quick").toString() == map && treeOf (p).getProperty ("version_1").toString().contains ("quick = body: room_size +0.5, amp_bass +0.2\n"));
    // A board of one's own can be opened by anybody
    const Folder folder;
    p.boards().setFolder (folder.file);
    CHECK (p.boards().save ("Mine", {}).isEmpty() && p.boards().unreadable().isEmpty() && p.boards().isTaken ("Mine"));
    // What is known and can't be moved is dropped, whatever a project says.
    std::string why;
    const auto odd = parseProjectQuick ("drive: output_gain +0.5, amp_gain +7, amp_model +0.1, No#Id +0.1, amp_bass +0.1, amp_bass +0.2", why);
    CHECK (odd && (*odd)[0] == std::vector<QuickTarget> ({ { "amp_bass", 0.1f } }));
}

TEST ("plugin", "projects that are made to do harm are refused at once")
{
    const auto refused = [] (const juce::String& xml)
    {
        PluginProcessor p;
        set (p, "amp_gain", 0.9f);
        juce::MemoryOutputStream s;
        const auto bytes = xml.getNumBytesAsUTF8();
        s.writeInt (0x21324356);
        s.writeInt (static_cast<int> (bytes));
        s.write (xml.toRawUTF8(), bytes);
        const auto began = juce::Time::getMillisecondCounterHiRes();
        p.setStateInformation (s.getData(), static_cast<int> (s.getDataSize()));
        const auto took = juce::Time::getMillisecondCounterHiRes() - began;
        if (took > 500) std::cout << "    " << took << " ms\n";
        CHECK (took < 4000);
        return std::abs (plain (p, "amp_gain") - 0.9f) < 1e-5f;
    };
    CHECK (! refused ("<poljin/>"));
    CHECK (refused ("<poljin>" + juce::String::repeatedString ("<a>", 100000)));
    CHECK (refused ("<poljin>" + juce::String::repeatedString ("<a b='>'>", 100000)));
    CHECK (refused ("<!DOCTYPE poljin [<!ENTITY a \"" + juce::String::repeatedString ("<a>", 1000) + "\">]><poljin>&a;</poljin>"));
    juce::String many;
    for (int i = 1; i <= 30000; ++i) many << "laine" << i << ".1 ";
    CHECK (! refused ("<poljin board=\"" + many + "|\" version_2=\"poljin board 1\nboard = " + many + "|\n\"/>"));
}

TEST ("plugin", "a cabinet file with thousands of channels is refused")
{
    for (const int channels : { 2, 65, 1000, 32768, 65535 })
    {
        juce::MemoryOutputStream s;
        s.write ("RIFF", 4); s.writeInt (36 + 200000); s.write ("WAVEfmt ", 8); s.writeInt (16);
        s.writeShort (1); s.writeShort (static_cast<short> (channels)); s.writeInt (48000); s.writeInt (48000 * channels * 2); s.writeShort (static_cast<short> (channels * 2)); s.writeShort (16);
        s.write ("data", 4); s.writeInt (200000);
        for (int i = 0; i < 100000; ++i) s.writeShort (static_cast<short> (i * 77));
        PluginProcessor p;
        const Folder folder;
        const auto file = folder.file.getChildFile ("Many.wav");
        file.replaceWithData (s.getData(), s.getDataSize());
        CHECK (p.ownCabinet().load (file).isEmpty() == (channels == 2));
    }
}

TEST ("plugin", "every parameter has its number for FL Studio, for good")
{
    const PluginProcessor p;
    juce::StringArray listed;
    for (const auto* id : flParameterIds) listed.add (id);
    juce::StringArray unique (listed);
    unique.removeDuplicates (false);
    CHECK (unique.size() == listed.size() && flParameterOrder (p).size() == static_cast<std::size_t> (listed.size()));
    for (auto* one : p.inOrder())
        if (! listed.contains (one->paramID)) std::cout << "    add at the END of fl/ParameterIds.inc: \"" << one->paramID << "\",\n";
    CHECK (p.inOrder().size() == static_cast<std::size_t> (listed.size()));
}

TEST ("plugin", "what is unknown is told once in the window, over whatever is open there")
{
    PluginProcessor p;
    auto t = treeOf (p);
    t.setProperty ("board", "pakkanen.1 laine.1 | usva.1", nullptr);
    open (p, t);
    std::unique_ptr<ui::Window> w (dynamic_cast<ui::Window*> (p.createEditor()));
    w->setVisible (true);
    w->setSize (900, 560);
    auto& notice = w->notice();
    CHECK (notice.isVisible() && notice.words().contains ("Laine") && notice.hasRoom() && ! w->pedals().isEnabled() && ! w->boards().isEnabled());
    if (const auto folder = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); folder.isNotEmpty())
    {
        const auto file = juce::File (folder).getChildFile ("notice.png");
        file.deleteFile();
        juce::FileOutputStream s (file);
        juce::PNGImageFormat().writeImageToStream (w->createComponentSnapshot (w->getLocalBounds()), s);
    }
    CHECK (w->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! notice.isVisible() && w->pedals().isEnabled() && w->boards().isEnabled());
    w->update();
    CHECK (! notice.isVisible());
    p.editorBeingDeleted (w.get());
    w.reset (dynamic_cast<ui::Window*> (p.createEditor()));
    CHECK (! w->notice().isVisible());
    p.editorBeingDeleted (w.get());
}

//============================================================================== boards of one's own
TEST ("plugin", "two projects with the same boards: renaming, loading and deleting take what is in the file now")
{
    const Folder folder;
    PluginProcessor a, b;
    a.boards().setFolder (folder.file);
    a.board().setOrder (board ("pakkanen.1 |"));
    set (a, "amp_gain", 0.1f);
    CHECK (a.boards().save ("Mine", {}).isEmpty() && ! a.boards().isNewer ("Mine"));
    const auto old = own (a.boards(), "Mine");
    b.boards().setFolder (folder.file);
    const auto save = [&] (float gain, const char* use) { set (b, "amp_gain", gain); CHECK (b.boards().save ("Mine", {}, use).isEmpty()); };
    save (0.9f, "Newer");
    CHECK (a.boards().isNewer ("Mine") && ! b.boards().isNewer ("Mine"));

    a.boards().load (old);
    CHECK_NEAR ("loaded from an old list", plain (a, "amp_gain"), 0.9, 1e-5);
    CHECK (! a.boards().isNewer ("Mine"));
    save (0.7f, "Newest");
    CHECK (a.boards().rename (old, "Yours").isEmpty());
    const auto now = own (a.boards(), "Yours");
    CHECK (now.use == "Newest" && ! a.boards().isTaken ("Mine"));
    CHECK (std::any_of (now.board->values.begin(), now.board->values.end(), [] (const auto& v) { return v.first == "amp_gain" && std::abs (v.second - 0.7f) < 1e-5f; }));

    // What another one has renamed or deleted
    CHECK (b.boards().rename (old, "Third").contains ("isn't there any more") && ! b.boards().isTaken ("Third") && b.boards().isTaken ("Yours"));
    now.file.replaceWithText (now.file.loadFileAsString().replace ("name = Yours", "name = Somebody else's"), false, false, "\n");
    CHECK (a.boards().remove (now).isNotEmpty() && now.file.existsAsFile() && a.boards().isTaken ("Somebody else's"));
    // A new default later on doesn't change the user's own board either
    CHECK (now.file.loadFileAsString().contains ("amp_bass = 0.5") && now.file.loadFileAsString().contains ("usual = drive: "));
}

TEST ("plugin", "a board with a recording of one's own says what it leaves out, and what is missing when it is loaded")
{
    const Folder folder, boards;
    PluginProcessor a, b;
    for (auto* p : { &a, &b }) p->boards().setFolder (boards.file);
    CHECK (a.boards().notSaved().isEmpty());
    CHECK (a.ownCabinet().load (cabinetFile (folder, "My Closet.wav")).isEmpty() && a.boards().notSaved().isEmpty()); // it isn't chosen
    set (a, "cab_model", static_cast<float> (CabinetKind::Own));
    std::cout << "    " << a.boards().notSaved() << "\n";
    CHECK (a.boards().notSaved().contains ("My Closet"));

    std::unique_ptr<ui::Window> w (dynamic_cast<ui::Window*> (a.createEditor()));
    w->setVisible (true);
    auto& panel = w->boards();
    panel.open();
    panel.saveAs();
    CHECK (panel.sheet().note().contains ("My Closet") && panel.sheet().hasRoom());
    if (const auto to = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); to.isNotEmpty())
    {
        const auto file = juce::File (to).getChildFile ("boards-save-own.png");
        file.deleteFile();
        juce::FileOutputStream s (file);
        juce::PNGImageFormat().writeImageToStream (w->createComponentSnapshot (w->getLocalBounds()), s);
    }
    panel.sheet().name().setText ("Closet");
    panel.sheet().yesButton().onClick();
    CHECK (a.boards().isTaken ("Closet") && ! w->notice().isVisible());
    set (a, "amp_gain", 0.2f);
    w->update();
    panel.save();
    CHECK (panel.sheet().words().contains ("My Closet"));
    panel.sheet().close();
    a.boards().load (own (a.boards(), "Closet")); // here it is
    CHECK (a.board().takeNews().words.isEmpty());
    a.editorBeingDeleted (w.get());

    b.boards().refresh();
    w.reset (dynamic_cast<ui::Window*> (b.createEditor()));
    w->setVisible (true);
    w->boards().open();
    for (std::size_t i = 0; i < w->boards().shown().size(); ++i) if (w->boards().shown()[i].name == "Closet") w->boards().list().getListBoxModel()->returnKeyPressed (static_cast<int> (i));
    std::cout << "    " << w->notice().title() << ": " << w->notice().words() << "\n";
    CHECK (w->notice().isVisible() && w->notice().words().contains ("My Closet") && w->notice().words().contains ("2x12 open") && w->notice().hasRoom());
    w->notice().yesButton().onClick();
    CHECK (! w->notice().isVisible() && w->boards().isVisible());
    b.editorBeingDeleted (w.get());
    w = nullptr;
    // Another recording is not that one, and the right one is.
    CHECK (b.ownCabinet().load (cabinetFile (folder, "Garage.wav")).isEmpty());
    b.boards().load (own (b.boards(), "Closet"));
    CHECK (b.board().takeNews().words.contains ("Garage"));
    CHECK (b.ownCabinet().load (folder.file.getChildFile ("My Closet.wav")).isEmpty());
    b.boards().load (own (b.boards(), "Closet"));
    CHECK (b.board().takeNews().words.isEmpty());

    // An amp, that isn't loaded here: only the name could be known
    const auto file = own (b.boards(), "Closet").file;
    file.replaceWithText (file.loadFileAsString().replace ("own cabinet = My Closet", "own amp = Loud One").replace ("amp_model = 0   # American Clean\n", "").replace ("cab_model = 8", "cab_model = 1"), false, false, "\n");
    b.boards().refresh();
    b.boards().load (own (b.boards(), "Closet"));
    CHECK (juce::roundToInt (plain (b, "amp_model")) == kOwnAmpPlace && ! b.boards().current().changed);
    const auto news = b.board().takeNews().words;
    CHECK (news.contains ("Loud One") && news.contains ("American Clean"));
}

TEST ("plugin", "files that can't be read: a few by name, the rest by number, and all of it on the card")
{
    const Folder folder;
    PluginProcessor p;
    p.boards().setFolder (folder.file);
    std::unique_ptr<ui::Window> w (dynamic_cast<ui::Window*> (p.createEditor()));
    w->setVisible (true);
    w->setSize (900, 560);
    for (const int count : { 1, 4, 5, 40 })
    {
        for (int i = 0; i < count; ++i) folder.file.getChildFile ("a file with quite a long name that somebody has made by hand and copied here, number " + juce::String (i) + ".board").replaceWithText ("poljin board 1\nname = B\ncategory = C\nboard = pedal" + juce::String::repeatedString ("x", 100) + ".1 |\n");
        w->boards().open();
        w->boards().unreadableButton().onClick();
        const auto& sheet = w->boards().sheet();
        CHECK (sheet.hasRoom() && juce::StringArray::fromLines (sheet.words()).size() == std::min (count, 5));
        CHECK (count > 4 ? sheet.words().contains ("And " + juce::String (count - 4) + " more in ") : ! sheet.words().contains (" more in "));
        if (const auto to = juce::SystemStats::getEnvironmentVariable ("POLJIN_PICTURES", {}); to.isNotEmpty() && count == 40)
        {
            const auto file = juce::File (to).getChildFile ("boards-unread.png");
            file.deleteFile();
            juce::FileOutputStream s (file);
            juce::PNGImageFormat().writeImageToStream (w->createComponentSnapshot (w->getLocalBounds()), s);
        }
        w->boards().close();
    }
    p.editorBeingDeleted (w.get());
}

//============================================================================== the hand and the keys
TEST ("plugin", "undo while a knob is held keeps one gesture for each parameter")
{
    struct Host final : juce::AudioProcessorListener
    {
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++changes; }
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { bad += ++open[i] > 1; }
        void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { bad += --open[i] < 0; }
        std::map<int, int> open;
        int bad = 0, changes = 0;
    } host;
    const Folder folder;
    PluginProcessor p;
    p.boards().setFolder (folder.file);
    p.addListener (&host);
    p.boards().load (p.boards().all()[0]);
    {
        std::unique_ptr<ui::Window> w (dynamic_cast<ui::Window*> (p.createEditor()));
        w->setVisible (true);
        auto& k = *w->pedals().tileAt (p.board().order().beforeAmp)->knobs()[0];
        const auto mouse = [&] (juce::Point<float> at) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &k, &k, {}, { 20, 20 }, {}, 1, true); };
        for (const auto& key : { juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0), juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0) })
        {
            k.mouseDown (mouse ({ 20, 20 }));
            k.mouseDrag (mouse ({ 20, 0 }));
            const int before = host.changes;
            CHECK (w->keyPressed (key) && host.changes > before);
            k.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            k.mouseDrag (mouse ({ 20, -10 }));
            k.mouseUp (mouse ({ 20, -10 }));
        }
        p.editorBeingDeleted (w.get());
    }
    p.removeListener (&host);
    CHECK (host.bad == 0);
    for (const auto& [i, n] : host.open) CHECK (n == 0);
}

/** Everything that Tab reaches in it. */
static std::vector<juce::Component*> reached (juce::Component& from)
{
    const auto t = from.createKeyboardFocusTraverser();
    return t->getAllComponents (&from);
}

TEST ("plugin", "Tab stays on the card that is open, and Esc closes it")
{
    const Folder folder;
    PluginProcessor p;
    p.boards().setFolder (folder.file);
    p.board().setOrder (board ("pakkanen.1 | usva.1"));
    std::unique_ptr<ui::Window> w (dynamic_cast<ui::Window*> (p.createEditor()));
    w->setVisible (true);
    const juce::KeyPress escape (juce::KeyPress::escapeKey);
    const auto under = [&] { int n = 0; for (auto* c : reached (*w)) n += c == &w->pedals() || w->pedals().isParentOf (c); return n; };
    CHECK (under() > 3);
    w->boards().open();
    CHECK (under() == 0);
    for (auto* c : reached (w->boards())) CHECK (w->boards().isParentOf (c));
    w->boards().saveAs();
    auto& sheet = w->boards().sheet();
    CHECK (reached (sheet).size() >= 4);
    for (auto* c : reached (sheet)) CHECK (sheet.isParentOf (c));
    CHECK (w->keyPressed (escape) && ! sheet.isVisible() && w->boards().isVisible() && w->keyPressed (escape) && ! w->boards().isVisible() && under() > 3);
    w->tunerButton().setToggleState (true, juce::sendNotificationSync);
    CHECK (w->tuner().isVisible() && under() == 0 && w->keyPressed (escape) && ! w->tuner().isVisible() && under() > 3);
    w->setInputButton().onClick();
    CHECK (w->inputPanel().isVisible());
    for (auto* c : reached (w->inputPanel())) CHECK (w->inputPanel().isParentOf (c));
    CHECK (w->keyPressed (escape) && ! w->inputPanel().isVisible());
    p.editorBeingDeleted (w.get());
}
