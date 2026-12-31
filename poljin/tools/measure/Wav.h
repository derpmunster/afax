#pragma once
#include <stdexcept>
#include <string>
#include <vector>

namespace tkt {

struct Audio
{
    int sampleRate = 48000;
    std::vector<std::vector<float>> channels;
};

/** 32-bit float WAV as bytes. Holds nothing but the audio: no date, so equal sound gives equal files. */
std::string wavBytes (const Audio&);
/** PCM of 16, 24 or 32 bits, or 32-bit float. Throws std::runtime_error. */
Audio readWav (const std::string& path);

std::string readFile (const std::string& path);                  ///< throws std::runtime_error
void writeFile (const std::string& path, const std::string& bytes); ///< throws std::runtime_error

} // namespace tkt
