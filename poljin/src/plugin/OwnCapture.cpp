#include "OwnCapture.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace poljin {

/** FNV-1a: enough to see that a file is another one than before. */
static juce::String hashOf (const juce::MemoryBlock& bytes)
{
    std::uint64_t h = 14695981039346656037u;
    for (const char c : bytes) h = (h ^ static_cast<unsigned char> (c)) * 1099511628211u;
    return juce::String::toHexString (static_cast<juce::int64> (h)) + ":" + juce::String (static_cast<juce::int64> (bytes.getSize()));
}

/** At most one byte more than may be. */
static juce::MemoryBlock readUpTo (juce::InputStream& in, std::size_t most)
{
    juce::MemoryBlock out;
    in.readIntoMemoryBlock (out, static_cast<juce::pointer_sized_int> (most + 1));
    return out;
}

static bool readFile (const juce::File& file, juce::MemoryBlock& out)
{
    if (! file.existsAsFile()) return false; // a pipe or a device would keep us waiting
    juce::FileInputStream in (file);
    if (! in.openedOk()) return false;
    out = readUpTo (in, kLargestCapture);
    return true;
}

OwnCapture::Is OwnCapture::isOf (const juce::File& file, const juce::MemoryBlock& bytes)
{
    Is is { file.getFileNameWithoutExtension(), {}, {}, {} };
    if (bytes.getSize() > largestKept)
    {
        is.path = file.getFullPathName();
        is.hash = hashOf (bytes);
        return is;
    }
    juce::MemoryOutputStream packed;
    {
        juce::GZIPCompressorOutputStream zip (packed, 9);
        zip.write (bytes.getData(), bytes.getSize());
    }
    is.data = juce::Base64::toBase64 (packed.getData(), packed.getDataSize());
    return is;
}

static std::shared_ptr<const Capture> captureOf (const juce::MemoryBlock& bytes, juce::String& wrong)
{
    std::string why;
    auto capture = readCapture ({ static_cast<const char*> (bytes.getData()), bytes.getSize() }, why);
    if (capture == nullptr) wrong = juce::String::fromUTF8 (why.c_str());
    return capture;
}

/** Into the engine, unless there is something wrong with it. With `change_` held. */
juce::String OwnCapture::take (const juce::MemoryBlock& bytes)
{
    juce::String wrong;
    const auto capture = captureOf (bytes, wrong);
    if (capture == nullptr) return wrong;
    bool good = false;
    engine_.change ([&] (Engine& e) { good = e.setOwnAmp (capture); });
    return good ? juce::String() : juce::String ("There is not enough memory for this capture.");
}

/** What takes long is done before anybody has to wait for it. */
juce::String OwnCapture::read (const juce::File& file, std::uint32_t turn)
{
    juce::MemoryBlock bytes;
    if (! readFile (file, bytes)) return "The file can't be opened.";
    juce::String wrong;
    const auto capture = captureOf (bytes, wrong);
    if (capture == nullptr) return wrong;
    auto is = isOf (file, bytes);

    const std::scoped_lock change (change_);
    const auto isLast = [&] { const std::scoped_lock l (lock_); return turn == turn_; };
    if (! isLast()) return {};
    bool good = false;
    engine_.change ([&] (Engine& e) { good = e.setOwnAmp (capture); });
    if (! good) return "There is not enough memory for this capture.";
    const std::scoped_lock l (lock_);
    is_ = std::move (is);
    plays_ = true;
    problem_.clear();
    return {};
}

juce::String OwnCapture::load (const juce::File& file)
{
    const auto wrong = read (file, nextTurn());
    if (wrong.isNotEmpty()) return wrong;
    sendChangeMessage();
    tellHost (processor_);
    return {};
}

void OwnCapture::load (const juce::File& file, Done done)
{
    bool starts = false;
    {
        const std::scoped_lock l (lock_);
        wish_ = Wish { file, std::move (done), ++turn_ };
        loading_ = true;
        starts = ! std::exchange (reads_, true);
    }
    sendChangeMessage();
    if (! starts) return;
    reader_.waitForThreadToExit (-1); // it has nothing left to do
    if (! reader_.startThread()) readWishes();
}

/** One after the other, until there is none. */
void OwnCapture::readWishes()
{
    for (;;)
    {
        Wish wish;
        {
            const std::scoped_lock l (lock_);
            if (! wish_) { reads_ = false; return; }
            wish = std::move (*wish_);
            wish_.reset();
        }
        const auto wrong = read (wish.file, wish.turn);
        const std::scoped_lock l (lock_);
        if (wish.turn != turn_) continue;
        loading_ = false;
        over_ = { std::move (wish.done), wrong };
        triggerAsyncUpdate();
    }
}

void OwnCapture::handleAsyncUpdate()
{
    std::optional<std::pair<Done, juce::String>> over;
    {
        const std::scoped_lock l (lock_);
        over.swap (over_);
    }
    if (! over) return;
    sendChangeMessage();
    if (over->second.isEmpty()) tellHost (processor_);
    if (over->first) over->first (over->second);
}

void OwnCapture::clear()
{
    nextTurn();
    {
        const std::scoped_lock change (change_);
        {
            const std::scoped_lock l (lock_);
            if (is_ == Is()) return;
            is_ = {};
            plays_ = false;
            problem_.clear();
        }
        engine_.change ([] (Engine& e) { e.setOwnAmp (nullptr); });
    }
    sendChangeMessage();
    tellHost (processor_);
}

void OwnCapture::save (juce::ValueTree& state) const
{
    const std::scoped_lock l (lock_);
    const auto keep = [&] (const char* id, const juce::String& s)
    {
        if (s.isNotEmpty()) state.setProperty (id, s, nullptr);
        else                state.removeProperty (id, nullptr);
    };
    keep ("capture_name", is_.name);
    keep ("capture_path", is_.path);
    keep ("capture_hash", is_.hash);
    keep ("capture_data", is_.data);
}

void OwnCapture::open (const juce::ValueTree& state)
{
    const auto get = [&] (const char* id) { return state.getProperty (id).toString(); };
    const Is next { get ("capture_name"), get ("capture_path"), get ("capture_hash"), get ("capture_data") };
    {
        const std::scoped_lock change (change_);
        {
            const std::scoped_lock l (lock_);
            if (next == is_ && (plays_ || is_ == Is())) return;
        }
        nextTurn();
        juce::String problem;
        juce::MemoryBlock bytes;
        if (next.data.isNotEmpty())
        {
            juce::MemoryOutputStream packed;
            if (juce::Base64::convertFromBase64 (packed, next.data))
            {
                juce::MemoryInputStream in (packed.getData(), packed.getDataSize(), false);
                juce::GZIPDecompressorInputStream unpacked (in);
                bytes = readUpTo (unpacked, largestKept);
            }
            problem = take (bytes);
        }
        else if (next.path.isNotEmpty())
        {
            // A project from somebody else must not make this computer sign in to another one.
            const bool here = juce::File::isAbsolutePath (next.path) && ! next.path.startsWith ("\\\\") && ! next.path.startsWith ("//");
            if (! here || ! readFile (juce::File (next.path), bytes)) problem = "The file of this capture is gone. Load it again.";
            else if (hashOf (bytes) != next.hash)                     problem = "The file of this capture has changed. Load it again.";
            else                                                      problem = take (bytes);
        }
        const bool plays = ! bytes.isEmpty() && problem.isEmpty();
        if (! plays) engine_.change ([] (Engine& e) { e.setOwnAmp (nullptr); });
        const std::scoped_lock l (lock_);
        is_ = next; // also if it can't be found now, since it may be there on the next computer
        plays_ = plays;
        problem_ = problem;
    }
    sendChangeMessage();
}

} // namespace poljin
