// Regression tests for RIFF chunk length bounds on 32-bit and 64-bit hosts.
#include "dsp/wav.h"
#include <cassert>
#include <cstdint>
#include <vector>
static void putU16(std::vector<uint8_t>& out, uint16_t value) { out.push_back((uint8_t)value); out.push_back((uint8_t)(value >> 8)); }
static void putU32(std::vector<uint8_t>& out, uint32_t value) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)(value >> (8 * i))); }
static void tag(std::vector<uint8_t>& out, const char* text) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)text[i]); }
static std::vector<uint8_t> wavHeader()
{
    std::vector<uint8_t> out;
    tag(out, "RIFF"); putU32(out, 0); tag(out, "WAVE");
    tag(out, "fmt "); putU32(out, 16); putU16(out, 1); putU16(out, 1);
    putU32(out, 44100); putU32(out, 88200); putU16(out, 2); putU16(out, 16);
    return out;
}
int main()
{
    {
        auto bytes = wavHeader(); tag(bytes, "data"); putU32(bytes, 2); putU16(bytes, 16384);
        dsp::WavData parsed;
        assert(dsp::parseWav(bytes, parsed));
        assert(parsed.numChannels() == 1 && parsed.numFrames() == 1);
        assert(parsed.channels[0][0] > 0.49f && parsed.channels[0][0] < 0.51f);
    }
    {
        auto bytes = wavHeader(); tag(bytes, "JUNK"); putU32(bytes, 0xffffffffu);
        dsp::WavData parsed;
        assert(!dsp::parseWav(bytes, parsed));
    }
    {
        auto bytes = wavHeader(); tag(bytes, "fmt "); putU32(bytes, 0xffffffffu);
        putU16(bytes, 1); putU16(bytes, 1); putU32(bytes, 44100); putU32(bytes, 88200); putU16(bytes, 2); putU16(bytes, 16);
        dsp::WavData parsed;
        assert(!dsp::parseWav(bytes, parsed));
    }
    {
        auto bytes = wavHeader(); tag(bytes, "data"); putU32(bytes, 4); putU16(bytes, 16384);
        dsp::WavData parsed;
        assert(dsp::parseWav(bytes, parsed));
        assert(parsed.numFrames() == 1);
    }
    return 0;
}
