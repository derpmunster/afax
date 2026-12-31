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

/** Into the engine, unless there is something wrong with it. */
juce::String OwnCapture::take (const juce::MemoryBlock& bytes)
{
    std::string why;
    const auto capture = readCapture ({ static_cast<const char*> (bytes.getData()), bytes.getSize() }, why);
    if (capture == nullptr) return juce::String::fromUTF8 (why.c_str());
    bool good = false;
    engine_.change ([&] (Engine& e) { good = e.setOwnAmp (capture); });
    return good ? juce::String() : juce::String ("There is not enough memory for this capture.");
}

juce::String OwnCapture::load (const juce::File& file)
{
    juce::MemoryBlock bytes;
    if (! readFile (file, bytes)) return "The file can't be opened.";
    {
        const std::scoped_lock l (lock_);
        if (const auto wrong = take (bytes); wrong.isNotEmpty()) return wrong;
        is_ = isOf (file, bytes);
        plays_ = true;
        problem_.clear();
    }
    sendChangeMessage();
    tellHost (processor_);
    return {};
}

void OwnCapture::clear()
{
    {
        const std::scoped_lock l (lock_);
        if (is_ == Is()) return;
        is_ = {};
        plays_ = false;
        problem_.clear();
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
        const std::scoped_lock l (lock_);
        if (next == is_ && (plays_ || is_ == Is())) return;
        is_ = next; // also if it can't be found now, since it may be there on the next computer
        plays_ = false;
        problem_.clear();
        juce::MemoryBlock bytes;
        if (is_.data.isNotEmpty())
        {
            juce::MemoryOutputStream packed;
            if (juce::Base64::convertFromBase64 (packed, is_.data))
            {
                juce::MemoryInputStream in (packed.getData(), packed.getDataSize(), false);
                juce::GZIPDecompressorInputStream unpacked (in);
                bytes = readUpTo (unpacked, largestKept);
            }
            problem_ = take (bytes);
        }
        else if (is_.path.isNotEmpty())
        {
            // A project from somebody else must not make this computer sign in to another one.
            const bool here = juce::File::isAbsolutePath (is_.path) && ! is_.path.startsWith ("\\\\") && ! is_.path.startsWith ("//");
            if (! here || ! readFile (juce::File (is_.path), bytes)) problem_ = "The file of this capture is gone. Load it again.";
            else if (hashOf (bytes) != is_.hash)                     problem_ = "The file of this capture has changed. Load it again.";
            else                                                     problem_ = take (bytes);
        }
        plays_ = ! bytes.isEmpty() && problem_.isEmpty();
        if (! plays_) engine_.change ([] (Engine& e) { e.setOwnAmp (nullptr); });
    }
    sendChangeMessage();
}

} // namespace poljin
