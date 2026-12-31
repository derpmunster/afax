#include "Boards.h"
#include <BoardData.h>
#include <algorithm>
#include <cmath>

namespace poljin {

static juce::String text (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

static std::string cleaned (const juce::String& s) { return oneLine (s.toStdString()); }

static Boards::Entry entryOf (BoardFile b, const juce::File& file)
{
    Boards::Entry e { text (b.name), text (b.category), text (b.use), {}, file != juce::File(), file, {} };
    for (const auto& t : b.tags) e.tags.add (text (t));
    e.board = std::make_shared<const BoardFile> (std::move (b));
    return e;
}

/** Beside what the app keeps: `~/Library/Application Support/Poljin/Boards`, `%APPDATA%\Poljin\Boards`. */
static juce::File usualFolder()
{
    auto home = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    home = home.getChildFile ("Application Support");
   #endif
    return home.getChildFile ("Poljin").getChildFile ("Boards");
}

Boards::Boards (BoardKeeper& k) : keeper_ (k), folder_ (usualFolder()) {}

//==============================================================================
void Boards::read()
{
    all_.clear();
    unreadable_.clear();
    isRead_ = true;
    std::string why;
    for (int i = 0; i < BoardData::namedResourceListSize; ++i)
    {
        int size = 0;
        const char* data = BoardData::getNamedResource (BoardData::namedResourceList[i], size);
        if (auto b = parseBoardFile ({ data, static_cast<std::size_t> (size) }, why)) all_.push_back (entryOf (std::move (*b), {}));
        else jassertfalse; // tests/BoardTests.cpp reads them all
    }
    for (const auto& file : folder_.findChildFiles (juce::File::findFiles, false, "*" + text (kBoardFileEnd)))
    {
        juce::MemoryBlock bytes;
        const bool small = file.getSize() < 100000;
        if (small && file.loadFileAsData (bytes))
        {
            if (auto b = parseBoardFile ({ static_cast<const char*> (bytes.getData()), bytes.getSize() }, why)) all_.push_back (entryOf (std::move (*b), file));
            else unreadable_.add (file.getFileName() + ", " + text (why));
        }
        else unreadable_.add (file.getFileName() + (small ? " can't be opened" : " is too large for a board"));
    }
    const auto place = [] (const Entry& e)
    {
        const auto& known = boardCategories();
        return std::find (known.begin(), known.end(), e.board->category) - known.begin();
    };
    std::stable_sort (all_.begin(), all_.end(), [&] (const Entry& a, const Entry& b)
    {
        if (place (a) != place (b)) return place (a) < place (b);
        if (const int c = a.category.compareNatural (b.category); c != 0) return c < 0; // others, after the known ones
        return a.own != b.own ? b.own : a.name.compareNatural (b.name) < 0;
    });
}

const std::vector<Boards::Entry>& Boards::all()
{
    if (! isRead_) read();
    return all_;
}

void Boards::refresh()
{
    read();
    sendChangeMessage();
}

juce::StringArray Boards::categories()
{
    juce::StringArray out;
    for (const auto& e : all()) out.addIfNotAlreadyThere (e.category);
    return out;
}

std::vector<Boards::Entry> Boards::find (const juce::String& words, const juce::String& category)
{
    const auto wanted = juce::StringArray::fromTokens (words, true);
    std::vector<Entry> out;
    for (const auto& e : all())
    {
        if (category.isNotEmpty() && e.category != category) continue;
        auto in = e.name + "\n" + e.category + "\n" + e.use + "\n" + e.tags.joinIntoString ("\n");
        for (int i = 0; i < e.board->order.count; ++i) in << "\n" << text (pedalInfo (e.board->order.pedals[static_cast<std::size_t> (i)].type).name);
        if (std::all_of (wanted.begin(), wanted.end(), [&] (const juce::String& w) { return in.containsIgnoreCase (w.unquoted()); })) out.push_back (e);
    }
    return out;
}

//==============================================================================
void Boards::load (const Entry& e)
{
    if (const auto board = e.board; board != nullptr) keeper_.load (*board, e.own);
}

/** Do they set the same? The names don't count, and neither does a difference that no knob shows. */
static bool same (const BoardFile& a, const BoardFile& b)
{
    return a.order == b.order && a.quick == b.quick
        && std::equal (a.values.begin(), a.values.end(), b.values.begin(), b.values.end(), [] (const auto& x, const auto& y) { return x.first == y.first && std::abs (x.second - y.second) < 3.0e-5f; });
}

Boards::Current Boards::current() const
{
    const auto ready = keeper_.ready();
    if (ready == nullptr) return {};
    const auto as = entryOf (ready->board, {});
    return { as.name, as.category, as.use, as.tags, ready->own, ! same (ready->board, keeper_.capture (false)) };
}

const Boards::Entry* Boards::ownCalled (const juce::String& name)
{
    const auto wanted = text (cleaned (name));
    for (const auto& e : all()) if (e.own && e.name == wanted) return &e;
    return nullptr;
}

bool Boards::isTaken (const juce::String& name) { return ownCalled (name) != nullptr; }

/** Not one that is there, which could be another board that somebody has renamed inside its file. */
juce::File Boards::newFile (const BoardFile& b) const { return folder_.getChildFile (text (boardFileName (b.name))).getNonexistentSibling(); }

juce::String Boards::write (const BoardFile& b, const juce::File& file)
{
    // Through a file beside it, so that a full disk doesn't leave half a board
    if (! folder_.createDirectory().wasOk() || ! file.replaceWithText (juce::String::fromUTF8 (boardFileText (b).c_str()), false, false, "\n"))
        return "The board can't be written to " + folder_.getFullPathName() + ".";
    return {};
}

juce::String Boards::save (const juce::String& name, const juce::String& category, const juce::String& use, const juce::StringArray& tags)
{
    read(); // somebody else may have saved one of this name
    auto b = keeper_.capture (true);
    // The user's own amp stays in the project. A file has the usual one in its place.
    std::erase_if (b.values, [] (const auto& v) { return v.first == "amp_model" && v.second >= static_cast<float> (kOwnAmpPlace); });
    b.name = cleaned (name);
    b.category = cleaned (category);
    b.use = cleaned (use);
    if (b.name.empty()) return "The board needs a name.";
    if (b.category.empty()) b.category = usualCategory;
    for (const auto& t : tags)
        for (const auto& one : juce::StringArray::fromTokens (t, ",", {}))
            if (auto tag = cleaned (one); ! tag.empty()) b.tags.push_back (std::move (tag));

    const auto* before = ownCalled (name);
    if (const auto wrong = write (b, before != nullptr ? before->file : newFile (b)); wrong.isNotEmpty()) return wrong;
    auto as = keeper_.capture (false);
    as.name = b.name;
    as.category = b.category;
    as.use = b.use;
    as.tags = b.tags;
    keeper_.setReady (std::make_shared<const BoardKeeper::Ready> (BoardKeeper::Ready { std::move (as), true }));
    refresh();
    return {};
}

juce::String Boards::rename (const Entry& given, const juce::String& name)
{
    const auto e = given; // it may be one of all()
    if (! e.own) return "Only your own boards can be renamed.";
    auto b = *e.board;
    b.name = cleaned (name);
    if (b.name.empty()) return "The board needs a name.";
    if (b.name == e.board->name) return {};
    read();
    if (isTaken (name)) return "You already have a board called " + text (b.name) + ".";
    const auto file = newFile (b);
    if (const auto wrong = write (b, file); wrong.isNotEmpty()) return wrong;
    if (! e.file.deleteFile())
    {
        file.deleteFile();
        return "The board can't be renamed: " + e.file.getFullPathName() + " can't be changed.";
    }
    if (const auto ready = keeper_.ready(); ready != nullptr && ready->own && ready->board.name == e.board->name)
    {
        auto as = *ready;
        as.board.name = b.name;
        keeper_.setReady (std::make_shared<const BoardKeeper::Ready> (std::move (as)));
    }
    refresh();
    return {};
}

juce::String Boards::remove (const Entry& given)
{
    const auto e = given;
    if (! e.own) return "Only your own boards can be deleted.";
    if (! e.file.deleteFile()) return "The board can't be deleted: " + e.file.getFullPathName() + " can't be changed.";
    refresh();
    return {};
}

} // namespace poljin
