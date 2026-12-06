#!/usr/bin/env python3
"""StrattTrack host/UI/DSP contract after complete Imager removal."""
import json
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parents[1] / "plugins" / "StrattTrack"
manifest = json.loads((root / "plugin.json").read_text(encoding="utf-8"))
ui = json.loads((root / "ui.json").read_text(encoding="utf-8"))
src = (root / "src" / "StrattTrack.cpp").read_text(encoding="utf-8")
framework = (root.parents[1] / "framework" / "mpc_plugin.h").read_text(encoding="utf-8")
host_sim = (root.parents[1] / "tools" / "host-sim" / "host_sim.cpp").read_text(encoding="utf-8")

expected_pages = ["Input", "Filters", "Pultec EQ", "Graphic EQ", "Dynamics", "Colour", "Output"]
expected_controls = {
    "Input": ["Preamp", "Phase L", "Phase R", "Invert L-R", "Pan L", "Pan R", "Console Fader"],
    "Filters": ["HP Freq", "LP Freq", "CS HP On", "CS HP Freq", "CS HP Ord", "CS LP On", "CS LP Freq", "CS LP Ord"],
    "Pultec EQ": ["Low Frequency", "LF Boost", "LF Attenuation", "High Frequency", "HF Boost", "HF Bandwidth (Q)", "HF Attenuation Frequency", "HF Attenuation"],
    "Graphic EQ": ["250 Hz", "315 Hz", "400 Hz", "500 Hz", "630 Hz", "800 Hz", "1 kHz", "1.25 kHz", "1.6 kHz", "2 kHz", "2.5 kHz", "3.15 kHz", "4 kHz", "5 kHz", "6.3 kHz", "8 kHz"],
    "Dynamics": ["Gate Thresh", "Gate Range", "Gate Attack", "Gate Hold", "Gate Release", "Comp Thresh", "Comp Ratio", "Comp Attack", "Comp Release", "Comp Detector", "Comp GR", "Comp Makeup"],
    "Colour": ["Drive", "Drive Model", "Drive Bass", "Warmth", "Clarity", "Circuit Mix", "Sampler Taste", "Sampler Model", "Tape", "Velvet"],
    "Output": ["Out Pan", "Output"],
}
assert [p["name"] for p in ui["pages"]] == expected_pages
assert ui["qlinkGroups"] == "rows"
row_counts = {"Input": [4, 3, 0, 0], "Filters": [4, 4, 0, 0], "Pultec EQ": [4, 4, 0, 0],
              "Graphic EQ": [4, 4, 4, 4], "Dynamics": [4, 1, 4, 3], "Colour": [4, 4, 2, 0], "Output": [2, 0, 0, 0]}
for page in ui["pages"]:
    assert len(page["controls"]) == 16, (page["name"], len(page["controls"]))
    visible = [c["param"] for c in page["controls"] if isinstance(c, dict) and "param" in c]
    assert visible == expected_controls[page["name"]], (page["name"], visible)
    counts = [sum(x != "empty" for x in page["controls"][i * 4:(i + 1) * 4]) for i in range(4)]
    assert counts == row_counts[page["name"]], (page["name"], counts)
assert not any("imager" in p["name"].lower() for p in ui["pages"])
for page in ui["pages"]:
    for control in page["controls"]:
        if isinstance(control, dict):
            assert control.get("param") not in {
                "Stereo Doubler", "Rotation", "Bass Mono", "Correlation",
                "Mono Compatibility", "Mono Threshold", "Width", "Low Width",
                "Mid Width", "High Width", "Center", "Depth"
            }

ids = re.findall(r'addParam\(mpc::(?:floatParam|boolParam|logParam|choiceParam)\("([^"]+)"', src)
ids.insert(52, "comp_gr")  # transient host telemetry is declared separately.
expected_ids = [
    "output", "preamp", "phase_l", "phase_r", "pan_l", "pan_r", "hp_freq", "lp_freq",
    "gate_thresh", "gate_range", "gate_attack", "gate_release", "comp_thresh", "comp_ratio",
    "comp_attack", "comp_release", "comp_makeup", "drive", "circuit_mix", "out_pan",
    "pt_lf_freq", "pt_lf_boost", "pt_lf_atten", "pt_hf_freq", "pt_hf_boost", "pt_bandwidth",
    "pt_hf_atten_freq", "pt_hf_atten", "console_fader", "invert_lr", "cs_hp_on", "cs_hp_freq",
    "cs_hp_order", "cs_lp_on", "cs_lp_freq", "cs_lp_order", "eq_20", "eq_31_5", "eq_50",
    "eq_80", "eq_125", "eq_200", "eq_315", "eq_500", "eq_800", "eq_1250", "eq_2000",
    "eq_3150", "eq_5000", "eq_8000", "eq_12500", "eq_20000", "comp_gr", "tone_warmth",
    "tone_clarity", "gate_hold", "velvet_color", "sampler_taste", "tape", "drive_model",
    "drive_bass_protect", "sampler_model", "comp_detector",
]
assert ids == expected_ids, (len(ids), ids)
assert len(ids) == 63
assert "addParam(mpc::boolParam(\"invert_lr\",\"Invert L-R\",false))" in src
assert "invertLR_.next(getBool(kInvertLR)?1.0f:0.0f,filterSmooth)" in src
assert "stratt::dsp::decodeMidSide(swapMid,swapSide,invertL,invertR);" in src
assert "stratt::dsp::monoFoldDown(xL,xR)*og" in src
assert "stratt::dsp::finiteAudioOutput(" in src
assert "const int n=ctx.numFrames>0?ctx.numFrames:0;" in src
assert "for(int blockStart=0;blockStart<n;blockStart+=64)" in src
assert "graphicEqActiveBands[graphicEqActiveCount++]=band;" in src
assert "x=s.graphic[graphicEqActiveBands[active]].run(x);" in src
# Coefficient caches must key every smoothed Pultec control that affects the
# transfer function and be invalidated on reset; filter memories stay intact.
assert "const bool ptCoefficientsChanged=!ptCoefficientsValid_ ||" in src
assert "ptHfF!=ptHighFrequencyCached_" in src
assert "ptHfQ!=ptHighQCached_" in src
assert "ptHfEffectiveBoost!=ptHighBoostCached_" in src
assert "ptInteractionFrequency!=ptInteractionFrequencyCached_" in src
assert "ptInteractionDb!=ptInteractionDepthCached_" in src
assert "ptCoefficientsValid_=false;" in src
assert "if(ptCoefficientsChanged) {" in src
# The expensive Pultec designs must live exclusively inside the cache miss.
pt_start = src.index("const bool ptCoefficientsChanged=")
pt_end = src.index("// Refresh input/output pan", pt_start)
pt_block = src[pt_start:pt_end]
assert pt_block.count(".resonantBoost(") == 1
assert pt_block.count(".bell(") == 1
assert "if(graphicEqActiveCount==0 || graphicEqActiveBands[0]>0)" in src
assert "x=std::isfinite(x)?stratt::dsp::flushDenormal(x):0.0f;" in src
assert "if(!std::isfinite(x)) x=0.0f;" in src
assert "v=stratt::dsp::flushDenormal(v);" in src
# Recursive Pultec and Peak-detector memories must not linger in subnormal range.
assert "s.ptLowBoostState=stratt::dsp::flushDenormal(" in src
assert "s.ptLowAttenState=stratt::dsp::flushDenormal(" in src
assert "s.ptHighAttenState=stratt::dsp::flushDenormal(" in src
assert "detector_=stratt::dsp::flushDenormal(" in src

# Stateful colour modules clear their wet memories only on the active-to-bypass
# transition, avoiding repeated per-sample resets while preserving clean bypass.
tape = (root / "src" / "tape_colour.h").read_text(encoding="utf-8")
velvet = (root / "src" / "velvet_colour.h").read_text(encoding="utf-8")
assert "if (active_) reset();" in tape and "bool active_ = false;" in tape
assert "if(active_) reset();" in velvet and "bool active_=false;" in velvet
clarity = (root / "src" / "clarity_dynamics.h").read_text(encoding="utf-8")
assert "if(active_) reset();" in clarity and "bool active_=false;" in clarity
assert "if (!p.automatable[(size_t)i]) { ++skipped; continue; }" in host_sim
assert "bool  transient = false;" in framework
assert "compGr.transient = true;" in src
process_start = src.index("void process(")
process_end = src.index("\nprivate:", process_start)
assert "publishPeakMeter(" not in src[process_start:process_end]
reset_start = src.index("void reset() override")
reset_end = src.index("\n    void process(", reset_start)
assert "clarityDynamics_.reset();" in src[reset_start:reset_end]
assert "x.latencySamples=62;" in src
assert "x.tailSamples=0;" in src
# Drive and its optional mid-band filters are reset only on bypass/model edges.
assert "tone.drivePathActive=true;" in src
assert "if(tone.drivePathActive) {" in src
assert "tone.driveMidActive=true;" in src
assert "else if(tone.driveMidActive)" in src
assert all(token not in src.lower() for token in (
    "imager", "stereo_doubler", "stereodoubler", "bass_mono", "mono_compatibility",
    "mono_threshold", "correlation", "kwidth", "kcorrelation", "kbassmono",
    "kimager", "kwidth", "rotation", "imagercenter", "imagerdepth"))
assert not (root / "src" / "mono_compatibility.h").exists()
assert not (root / "src" / "stereo_doubler.h").exists()
assert manifest["uid"] == "S4X3" and manifest["numInputs"] == 2 and manifest["numOutputs"] == 2
assert manifest["version"] == "1.9.64"
assert [(x["parameter"], x["label"]) for x in manifest["knobs"]] == [(0, "Output"), (6, "HP Freq"), (7, "LP Freq")]
assert [(x["parameter"], x["label"]) for x in manifest["shiftKnobs"]] == [(1, "Preamp"), (17, "Drive"), (18, "Circuit Mix")]
programs = re.findall(r'addProgram\("([^"]+)",\s*\{([^}]*)\}\)', src)
assert [name for name, _ in programs] == ["Clean"]
assert all(len(values.split(",")) == len(ids) for _, values in programs)
assert "Peak" not in expected_controls["Output"]
assert "kOutLevel" not in src and "outputPeak" not in src and "publishPeakMeter" not in src
assert "Comp GR" in expected_controls["Dynamics"]
print("StrattTrack seven-page UI, 63-parameter contract, Input inversion, DSP bypass and MPC Sample Q-Link contract OK")
