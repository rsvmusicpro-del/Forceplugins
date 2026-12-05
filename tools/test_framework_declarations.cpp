// Regression tests for framework parameter and program declaration invariants.
#include "mpc_plugin.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
class ValidDeclarations : public mpc::Plugin
{
public:
    ValidDeclarations() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("gain", "Gain", 0.0f, 10.0f, 0.0f)); addProgram("Default", {5.0f}); }
    void process(mpc::ProcessContext&) override {}
};
class DuplicateParameterId : public mpc::Plugin
{
public:
    DuplicateParameterId() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("gain", "Gain", 0.0f, 10.0f, 0.0f)); addParam(mpc::floatParam("gain", "Second", 0.0f, 1.0f, 0.0f)); }
    void process(mpc::ProcessContext&) override {}
};
class EmptyParameterId : public mpc::Plugin
{
public:
    EmptyParameterId() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("", "Empty", 0.0f, 1.0f, 0.0f)); }
    void process(mpc::ProcessContext&) override {}
};
class OversizedParameterId : public mpc::Plugin
{
public:
    OversizedParameterId() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam(std::string(256, 'x').c_str(), "Long", 0.0f, 1.0f, 0.0f)); }
    void process(mpc::ProcessContext&) override {}
};
class IncompleteProgram : public mpc::Plugin
{
public:
    IncompleteProgram() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("gain", "Gain", 0.0f, 10.0f, 0.0f)); addProgram("Incomplete", {}); }
    void process(mpc::ProcessContext&) override {}
};
class InvalidEntryPlugin : public mpc::Plugin
{
public:
    InvalidEntryPlugin() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("", "Invalid", 0.0f, 1.0f, 0.0f)); }
    void process(mpc::ProcessContext&) override {}
};
class NonFiniteDefault : public mpc::Plugin
{
public:
    NonFiniteDefault() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("nan", "NaN", 0.0f, 1.0f, std::numeric_limits<float>::quiet_NaN())); }
    void process(mpc::ProcessContext&) override {}
};
class InvalidLogRange : public mpc::Plugin
{
public:
    InvalidLogRange() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::logParam("log", "Log", 0.0f, 10.0f, 1.0f)); }
    void process(mpc::ProcessContext&) override {}
};
class EmptyChoices : public mpc::Plugin
{
public:
    EmptyChoices() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::choiceParam("empty", "Empty", {}, 0)); }
    void process(mpc::ProcessContext&) override {}
};
class InvalidPresetValue : public mpc::Plugin
{
public:
    InvalidPresetValue() : mpc::Plugin(mpc::PluginInfo{}) { addParam(mpc::floatParam("gain", "Gain", 0.0f, 10.0f, 0.0f)); addProgram("Bad", {std::numeric_limits<float>::quiet_NaN()}); }
    void process(mpc::ProcessContext&) override {}
};
static AEffect* invalidPluginEntry(audioMasterCallback host)
MPC_PLUGIN_ENTRY_BODY(InvalidEntryPlugin)
int main()
{
    assert(invalidPluginEntry(nullptr) == nullptr);
    {
        ValidDeclarations plugin;
        assert(plugin.numParams() == 1 && plugin.numPrograms() == 1);
        plugin.setProgram(0); assert(plugin.get(0) == 5.0f);
        plugin.setNormalised(0, std::numeric_limits<float>::quiet_NaN()); assert(plugin.get(0) == 5.0f);
        plugin.setNormalised(0, std::numeric_limits<float>::infinity()); assert(plugin.get(0) == 5.0f);
        plugin.set(0, std::numeric_limits<float>::quiet_NaN()); assert(plugin.get(0) == 5.0f);
        assert(std::isfinite(plugin.param(0).toPlain(std::numeric_limits<float>::quiet_NaN())));
        assert(std::isfinite(plugin.param(0).toNormalised(std::numeric_limits<float>::infinity())));
    }
    bool rejected = false;
    try { DuplicateParameterId p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { EmptyParameterId p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { OversizedParameterId p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { IncompleteProgram p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { NonFiniteDefault p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { InvalidLogRange p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { EmptyChoices p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    rejected = false; try { InvalidPresetValue p; } catch (const std::invalid_argument&) { rejected = true; } assert(rejected);
    return 0;
}
