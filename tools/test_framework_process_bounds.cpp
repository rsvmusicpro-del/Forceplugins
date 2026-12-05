// Regression tests for host block-size changes, invalid buffers and MIDI event lengths.
#include "mpc_plugin.h"
#include <cassert>
#include <limits>
class ProcessBoundsPlugin : public mpc::Plugin
{
public:
    explicit ProcessBoundsPlugin(const mpc::PluginInfo& info) : mpc::Plugin(info) {}
    void prepare(double, int maxBlockSize) override { preparedBlockSize = maxBlockSize; ++prepareCalls; }
    void process(mpc::ProcessContext& ctx) override { ++processCalls; assert(ctx.numFrames <= preparedBlockSize); }
    int preparedBlockSize = 0; int prepareCalls = 0; int processCalls = 0;
    double sampleRateValue() const { return sampleRate_; }
    int blockSizeValue() const { return blockSize_; }
};
class MidiBoundsPlugin : public mpc::Plugin
{
public:
    MidiBoundsPlugin() : mpc::Plugin(mpc::PluginInfo{}) {}
    void process(mpc::ProcessContext&) override {}
    int midiCount() const { return numMidiIn_; }
};
int main()
{
    mpc::PluginInfo info; info.numInputs = 0; info.numOutputs = 1;
    ProcessBoundsPlugin plugin(info);
    plugin.internalSetSampleRate(48000.0); plugin.internalSetBlockSize(64); plugin.internalResume();
    assert(plugin.preparedBlockSize == 64 && plugin.prepareCalls == 1);
    {
        AEffect effect{}; effect.object = &plugin;
        plugin.internalSetSampleRate(std::numeric_limits<double>::quiet_NaN());
        plugin.internalSetSampleRate(0.0);
        plugin.internalSetSampleRate(std::numeric_limits<double>::denorm_min());
        plugin.internalSetBlockSize(0);
        plugin.internalSetBlockSize(-1);
        mpc::detail::dispatcher(&effect, effSetSampleRate, 0, 0, nullptr,
            std::numeric_limits<float>::quiet_NaN());
        mpc::detail::dispatcher(&effect, effSetSampleRate, 0, 0, nullptr, 0.0f);
        mpc::detail::dispatcher(&effect, effSetBlockSize, 0, -1, nullptr, 0.0f);
        assert(plugin.sampleRateValue() == 48000.0);
        assert(plugin.blockSizeValue() == 64);
    }
    float output[128] = {}; float* outputs[] = {output};
    plugin.internalProcess(nullptr, outputs, 128);
    assert(plugin.preparedBlockSize == 128 && plugin.prepareCalls == 2 && plugin.processCalls == 1);
    output[0] = 123.0f;
    plugin.internalProcess(nullptr, outputs, -1); assert(plugin.processCalls == 1 && output[0] == 123.0f);
    plugin.internalProcess(nullptr, outputs, 0); assert(plugin.processCalls == 1 && output[0] == 123.0f);
    plugin.internalProcess(nullptr, nullptr, 64); assert(plugin.processCalls == 1 && output[0] == 123.0f);
    {
        mpc::PluginInfo inputInfo; inputInfo.numInputs = 1; inputInfo.numOutputs = 1;
        ProcessBoundsPlugin inputPlugin(inputInfo);
        inputPlugin.internalSetSampleRate(48000.0); inputPlugin.internalSetBlockSize(64); inputPlugin.internalResume();
        inputPlugin.internalProcess(nullptr, outputs, 64);
        assert(inputPlugin.processCalls == 0);
    }
    {
        MidiBoundsPlugin midiPlugin;
        struct EventList { VstInt32 numEvents; VstIntPtr reserved; VstEvent* events[2]; } list{};
        VstEvent shortEvent{}; shortEvent.type = kVstMidiType; shortEvent.byteSize = (VstInt32)sizeof(VstMidiEvent) - 1;
        list.numEvents = 1; list.events[0] = &shortEvent;
        midiPlugin.internalAddMidi(reinterpret_cast<const VstEvents*>(&list));
        assert(midiPlugin.midiCount() == 0);
        VstMidiEvent validEvent{}; validEvent.type = kVstMidiType; validEvent.byteSize = (VstInt32)sizeof(VstMidiEvent);
        validEvent.midiData[0] = (char)0x90; validEvent.midiData[1] = 60; validEvent.midiData[2] = 100;
        list.events[0] = reinterpret_cast<VstEvent*>(&validEvent);
        midiPlugin.internalAddMidi(reinterpret_cast<const VstEvents*>(&list));
        assert(midiPlugin.midiCount() == 1);
    }
    return 0;
}
