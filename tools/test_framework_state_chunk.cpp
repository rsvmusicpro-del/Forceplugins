// Regression tests for malformed and versioned MPCP state chunks.
#include "mpc_plugin.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
class StateChunkTestPlugin : public mpc::Plugin
{
public:
    StateChunkTestPlugin() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("first", "First", 0.0f, 10.0f, 0.0f)); }
    void process(mpc::ProcessContext&) override {}
    void loadExtraState(const uint8_t*, size_t size) override { ++extraStateCalls; receivedExtraSize = size; }
    int extraStateCalls = 0;
    size_t receivedExtraSize = 0;
};
static void putU32(std::vector<uint8_t>& out, uint32_t value) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)(value >> (8 * i))); }
static std::vector<uint8_t> chunk(uint32_t version, uint32_t extraLength)
{
    std::vector<uint8_t> out{'M', 'P', 'C', 'P'}; putU32(out, version); putU32(out, 0); putU32(out, extraLength); return out;
}
static void appendParamRecord(std::vector<uint8_t>& out, const char* id, float plain, float norm)
{
    const size_t length = std::strlen(id); out.push_back((uint8_t)length); out.insert(out.end(), id, id + length);
    uint32_t bits; std::memcpy(&bits, &plain, sizeof(bits)); putU32(out, bits);
    std::memcpy(&bits, &norm, sizeof(bits)); putU32(out, bits);
}
static std::vector<uint8_t> oneParamChunk(bool includeExtraLength, uint32_t extraLength)
{
    std::vector<uint8_t> out{'M', 'P', 'C', 'P'}; putU32(out, 2); putU32(out, 1);
    appendParamRecord(out, "first", 5.0f, 0.5f); if (includeExtraLength) putU32(out, extraLength); return out;
}
static std::vector<uint8_t> oneParamChunkWithPlain(float plain)
{
    std::vector<uint8_t> out{'M', 'P', 'C', 'P'}; putU32(out, 2); putU32(out, 1);
    appendParamRecord(out, "first", plain, 0.5f); putU32(out, 0); return out;
}
int main()
{
    {
        StateChunkTestPlugin plugin;
        const std::vector<uint8_t> truncated{'M', 'P', 'C', 'P', 2, 0, 0, 0, 0, 0, 0, 0};
        assert(!plugin.internalLoadState(truncated.data(), truncated.size()));
    }
    {
        StateChunkTestPlugin plugin; AEffect effect{}; effect.object = &plugin;
        const std::vector<uint8_t> shortHeader{'M', 'P', 'C', 'P', 2, 0, 0, 0, 0, 0, 0, 0};
        const VstIntPtr result = mpc::detail::dispatcher(&effect, effSetChunk, 0, static_cast<VstIntPtr>(-1), const_cast<uint8_t*>(shortHeader.data()), 0.0f);
        assert(result == 0);
    }
    {
        StateChunkTestPlugin plugin; const auto bad = oneParamChunk(false, 0);
        assert(!plugin.internalLoadState(bad.data(), bad.size())); assert(plugin.get(0) == 0.0f);
    }
    {
        StateChunkTestPlugin plugin; const auto bad = oneParamChunk(true, 5);
        assert(!plugin.internalLoadState(bad.data(), bad.size())); assert(plugin.get(0) == 0.0f);
    }
    {
        StateChunkTestPlugin plugin; const auto bad = oneParamChunkWithPlain(std::numeric_limits<float>::quiet_NaN());
        assert(!plugin.internalLoadState(bad.data(), bad.size())); assert(plugin.get(0) == 0.0f);
    }
    {
        StateChunkTestPlugin plugin; const auto good = oneParamChunk(true, 0);
        assert(plugin.internalLoadState(good.data(), good.size())); assert(plugin.get(0) == 5.0f);
    }
    {
        StateChunkTestPlugin plugin; const auto bad = chunk(2, 0xfffffff0u);
        assert(!plugin.internalLoadState(bad.data(), bad.size()));
    }
    {
        StateChunkTestPlugin plugin; const auto bad = chunk(3, 0);
        assert(!plugin.internalLoadState(bad.data(), bad.size()));
    }
    {
        StateChunkTestPlugin plugin;
        const std::vector<uint8_t> legacyV1NoExtra{'M', 'P', 'C', 'P', 1, 0, 0, 0, 0, 0, 0, 0};
        assert(plugin.internalLoadState(legacyV1NoExtra.data(), legacyV1NoExtra.size()));
    }
    {
        StateChunkTestPlugin plugin; const auto good = chunk(1, 0);
        assert(plugin.internalLoadState(good.data(), good.size()));
    }
    {
        StateChunkTestPlugin plugin; auto good = chunk(2, 3);
        good.push_back(1); good.push_back(2); good.push_back(3);
        assert(plugin.internalLoadState(good.data(), good.size()));
        assert(plugin.extraStateCalls == 1 && plugin.receivedExtraSize == 3);
    }
    return 0;
}
