#pragma once
#include <memory>
#include <string>
#include <string_view>

namespace poljin {

/** A `.nam` capture of an amp that has been read and checked. It never changes, so any number of amps may be made of it on any thread. */
class Capture;

inline constexpr std::size_t kLargestCapture = 8 * 1024 * 1024; ///< bytes of the file

/** For any bytes at all: what can't be played safely and live is refused, and `why` says it in a sentence for the user. Throws nothing. Takes
    up to about a second, since it listens to the capture to find out how loud it is. Never for the audio thread. */
std::shared_ptr<const Capture> readCapture (std::string_view bytes, std::string& why) noexcept;

} // namespace poljin
