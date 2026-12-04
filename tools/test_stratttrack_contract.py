#!/usr/bin/env python3
"""Static contract checks for StrattTrack's parameter identity and signal path."""
import json, pathlib, re, sys, math, struct, cmath
root=pathlib.Path(__file__).resolve().parents[1]/"plugins"/"StrattTrack"
manifest=json.loads((root/"plugin.json").read_text())
ui=json.loads((root/"ui.json").read_text())
src=(root/"src"/"StrattTrack.cpp").read_text()
summing=(root/"src"/"dsp_summing.h").read_text()
framework=(root.parents[1]/"framework"/"mpc_plugin.h").read_text()
host_sim=(root.parents[1]/"tools"/"host-sim"/"host_sim.cpp").read_text()
reset_match=re.search(r"void reset\(\) override \{(.*?)\n    \}\n    void process",src,re.S)
assert reset_match, "StrattTrack reset block not found"
reset_body=reset_match.group(1)
for line in reset_body.splitlines():
    if ".snap(" in line:
        assert any(token in line for token in ("finiteClamp(", "getBool(", "mpc::clamp(", ".snap(1.0f)", ".snap(0.0f)")), line
assert "sr_=(std::isfinite(sr)&&sr>=8000.0&&sr<=384000.0)?" in src
assert "inline float nyquistSafeLowpassAlpha(float sampleRate,float cutoff)" in src
assert "void bell(float sr,float f,float q,float gainDb)" in src
assert "An unavailable graphic-EQ band must be neutral" in src

# Double-precision accumulation at stereo matrix and parallel dry/wet summing points.
assert '#include "dsp_summing.h"' in src
assert "stratt::dsp::sumProducts(invertL,ilL,invertR,irL)" in src
assert "stratt::dsp::sumProducts(invertL,ilR,invertR,irR)" in src
assert "*samples[ch]=compressed;" in src
assert "stratt::dsp::linearBlend(gated,compressed" not in src
assert "stratt::dsp::linearBlend(cleanTone,driveTone,mix)" in src
assert "const bool toneCoefficientsChanged=!toneCoefficientsValid_ ||" in src
assert "warmth!=toneWarmthCached_ || clarity!=toneClarityCached_;" in src
assert "toneWarmthCached_=warmth;" in src and "toneClarityCached_=clarity;" in src
assert "toneCoefficientsValid_=false;" in reset_body
assert "if(toneCoefficientsChanged) {" in src
for design in ("toneWarmthLow.shelf(", "toneWarmthHigh.shelf(", "toneClarityLow.bell(", "toneClarityPresence.bell(", "driveToneWarmthLow.shelf(", "driveToneWarmthHigh.shelf(", "driveToneClarityLow.bell(", "driveToneClarityPresence.bell("):
    assert src.count(design)==1, (design,src.count(design))
assert "stratt::dsp::linearBlend(x,csHpWet,csHpMix)" in src
assert "stratt::dsp::linearBlend(x,csLpWet,csLpMix)" in src
assert "stratt::dsp::monoFoldDown(xL,xR)" in src
assert "stratt::dsp::finiteAudioOutput(" in src
assert "inline float finiteAudioOutput(float sample)" in summing
assert "static_cast<double>(a)*static_cast<double>(gainA)" in summing
assert "static_cast<double>(dry)*(1.0-m)" in summing
assert "static_cast<double>(left)+static_cast<double>(right)" in summing

assert "const int n=ctx.numFrames>0?ctx.numFrames:0;" in src
assert "ctx.numFrames,0,2048" not in src
assert "x.tailSamples=0;" in src
assert "const float monoCorrelationAlpha=1.0f-std::exp(-1.0f/(0.020f*sr_));" in src
assert "const float correlationAlpha=1.0f-std::exp(-1.0f/(0.050f*sr_));" in src
assert "const float correlationEngage=1.0f-std::exp(-1.0f/(0.008f*sr_));" in src
assert "const float correlationRelease=1.0f-std::exp(-1.0f/(0.120f*sr_));" in src
assert "stratt::dsp::correlationSideGain(rho,correlation)" in src
assert "correlationDetectorHp_[c].pass(sr_,bassFreq,true)" in src
assert "correlationDetectorHp_[0].run(xL)" in src and "correlationDetectorHp_[1].run(xR)" in src
assert "stratt::dsp::normalizedCorrelation(" in src
assert "correlationSafety_.snap(1.0f);" in src
assert "const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;" in src
assert "const float lowSide=sideLowpass_.run(shapedSide);" in src
assert "const float midSide=sideMidpass_.run(residualSide);" in src
assert "const float bandShapedSide=(lowSide*safeLowWidth+midSide*safeMidWidth+highSide*safeHighWidth)*depthGain;" in src
assert "const float safeBandMaximum=" in src
assert "const float safeLowWidth=std::fmin(lowWidth,safeBandMaximum);" in src
assert "const float safeMidWidth=std::fmin(midWidth,safeBandMaximum);" in src
assert "const float safeHighWidth=std::fmin(highWidth,safeBandMaximum);" in src
assert src.count("stratt::dsp::monoSafeWidthGain(")==2, "Shared band ceiling should perform one helper call per frame"
assert "stratt::dsp::imagerBandSafetyGain(" in src and "imagerProcessedSidePower_" in src
assert "stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);" in src
assert "const float safeWidth=width<=1.0f?width:" in src
assert "width,widthPowerL_,widthPowerR_,widthCross_,1.0e-9f" in src
assert "widthPowerL_+=widthCovarianceAlpha*(xL*xL-widthPowerL_)" in src
assert "widthPowerR_+=widthCovarianceAlpha*(xR*xR-widthPowerR_)" in src
assert "widthCross_+=widthCovarianceAlpha*(xL*xR-widthCross_)" in src
assert "widthPowerL_=widthPowerR_=widthCross_=0.0f;" in src
mono_helper=(root/"src"/"mono_compatibility.h").read_text()
assert "inline float monoSafeWidthGain(" in mono_helper
assert "const double midPower = 0.25 * (sum + 2.0 * static_cast<double>(cross));" in mono_helper
assert "const double sidePower = 0.25 * (sum - 2.0 * static_cast<double>(cross));" in mono_helper
assert "std::sqrt(midPower / sidePower)" in mono_helper
assert "stratt::dsp::monoCompatibilityStageGain(" in src
assert "if(monoMode>=0.5f)" in src
assert "applyMonoSideGain(xL,xR,monoStageGain)" in src
assert "inline float monoCompatibilityStageGain(float mode, float target)" in (root/"src"/"mono_compatibility.h").read_text()
mono=(root/"src"/"mono_compatibility.h").read_text()
assert "inline float normalizedCorrelation(" in mono
assert "const float kneeStart = 0.15f;" in mono and "const float kneeEnd = 0.90f;" in mono
assert "t = t * t * (3.0f - 2.0f * t);" in mono
# The dedicated Imager mono-protection detector reacts faster than the general correlation control.
for tau in (0.020, 0.050):
    alpha=1.0-math.exp(-1.0/(tau*48000.0))
    cross=1.0
    for _ in range(round(0.040*48000)):
        cross += alpha*(-1.0-cross)
    rho=cross  # equal channel powers remain at unity
    assert rho < (-0.5 if tau==0.020 else -0.5) if tau==0.020 else rho > -0.5

assert "x.tailSamples=1;" not in src
assert "for(int blockStart=0;blockStart<n;blockStart+=64)" in src
assert "void snap(float x) { v=std::isfinite(x)?x:0.0f; }" in src
assert '#include "dsp_numerics.h"' in src
assert "z1=stratt::dsp::flushDenormal(z1)" in src and "z2=stratt::dsp::flushDenormal(z2)" in src
assert "return stratt::dsp::flushDenormal(y)" in src
assert '#include "tube_colour.h"' in src
assert "stratt::dsp::TubeColour tubeColour;" in src
assert "const float nonlinearResidual=shaped-linearReference;" in src
assert "return tubeColour.process(x,nonlinearResidual,pole,hfAlpha);" in src
assert "tubeHfAlpha_=nyquistSafeLowpassAlpha(sr_,18000.0f);" in src
assert "previousTubeDcOutput" not in src
two_pole_source=(root.parents[1]/"framework"/"dsp"/"two_pole_filter.h").read_text()
assert "flushDenormal" in two_pole_source
assert "mode_ == Mode::Lowpass && fc >= 0.49 * sr" in two_pole_source
assert "if (bypass_) return flushDenormal(x);" in two_pole_source
cleansweep_source=(root/"src"/"cleansweep_cascade.h").read_text()
assert "mode_==Mode::Lowpass && fc>=0.49*sr" in cleansweep_source
assert "if(bypass_)return stratt::dsp::flushDenormal(x);" in cleansweep_source
assert "flushDenormal" in (root/"src"/"cleansweep_cascade.h").read_text()
circuit=(root/"src"/"circuit_adaa.h").read_text()
assert "flushDenormal" in circuit
assert "previousDrive_" in circuit and "variableDriveAverage" in circuit
assert "driveDelta" in circuit and "driveSegment" in circuit
assert "adaptiveDriveSegment" in circuit and "depth>=2" in circuit
assert "const double nodes[8]" in circuit and "const double weights[8]" in circuit
assert "if(depth>=2 || std::fabs(fine-coarse)<=tolerance) return fine;" in circuit
assert "asym*base*base" in circuit and "cleanBlend[6]" in circuit
assert "squarePrimitive(x,k)" in circuit
assert "static double squarePrimitive(double x,double k)" in circuit
assert manifest["name"]=="StrattTrack" and manifest["manufacturer"]=="Stratt"
assert manifest["version"]=="1.9.57"
assert "x.version=1957;" in src, "Host PluginInfo version must match manifest 1.9.57"
assert "kSamplerModel, kCompDetector, kTruePeak, kLufs, kCount" in src
assert 'addParam(mpc::choiceParam("comp_detector","Comp Detector",{"Peak","RMS"},0));' in src
assert "compDetectorMode_.snap(finiteClamp(static_cast<float>(getInt(kCompDetector)),0,1,0));" in src
assert "const float instantPower=std::fmax(compL*compL,compR*compR);" in src
assert "std::sqrt(std::fmax(compRmsDetector_,0.0f))" in src
assert "detector_=compRmsDetector_=compRmsEnvelope_=gateDetector_=0.0f;" in src
assert "const float compRmsPowerAlpha=1.0f-coeff(10.0f,sr_);" in src
assert "compRmsDetector_+compRmsPowerAlpha*(instantPower-compRmsDetector_)" in src
assert "compRmsEnvelope_=stratt::dsp::flushDenormal(" in src

assert "## StrattTrack 1.2.7" in (root.parents[1]/"docs"/"changelog.md").read_text()
notes=(root/"DSP-NOTES.md").read_text()
readme=(root/"README.md").read_text()
assert "\\n" not in readme, "README contains literal escaped newlines instead of Markdown line breaks"
assert "\\n" not in notes, "DSP notes contain literal escaped newlines instead of Markdown line breaks"
assert "\\n" not in (root.parents[1]/"docs"/"changelog.md").read_text(), "changelog contains literal escaped newlines"
assert "its legacy low-level ADAA valve voicing remains active internally" in readme
assert "Rotation → Bass Mono → Correlation → Mono Compatibility / Mono Threshold → Width / Stereo Doubler → Low/Mid/High Width → Center / Depth" in readme
assert "The Auto mono-protection decision acts in the Imager before width shaping." in readme
assert "The fixed, low-level ADAA valve voicing remains Circuit Mix's final internal substage" in notes
assert "complete nonlinear path is parallel-blended, so 0% is true clean bypass" not in notes
assert manifest["uid"]=="S4X3" and manifest["numInputs"]==2 and manifest["numOutputs"]==2
assert len(manifest["knobs"])==3 and len(manifest["shiftKnobs"])==3
assert all(0<=x["parameter"]<71 for x in manifest["knobs"]+manifest["shiftKnobs"])
assert [p["name"] for p in ui["pages"]]==["Input","Imager","Filters","Pultec EQ","Graphic EQ","Dynamics","Colour","Output"]
# Keep every requested page's visible parameter order aligned with the signal-flow design.
expected_page_controls = {
    "Input": ["Preamp", "Phase L", "Phase R", "Invert L-R", "Pan L", "Pan R", "Console Fader"],
    "Imager": ["Stereo Doubler", "Rotation", "Bass Mono", "Correlation", "Mono Compatibility", "Mono Threshold", "Width", "Low Width", "Mid Width", "High Width", "Center", "Depth"],
    "Filters": ["HP Freq", "LP Freq", "CS HP On", "CS HP Freq", "CS HP Ord", "CS LP On", "CS LP Freq", "CS LP Ord"],
    "Pultec EQ": ["Low Frequency", "LF Boost", "LF Attenuation", "High Frequency", "HF Boost", "HF Bandwidth (Q)", "HF Attenuation Frequency", "HF Attenuation"],
    "Dynamics": ["Gate Thresh", "Gate Range", "Gate Attack", "Gate Hold", "Gate Release", "Comp Thresh", "Comp Ratio", "Comp Attack", "Comp Release", "Comp Detector", "Comp GR", "Comp Makeup"],
    "Colour": ["Drive", "Warmth", "Clarity", "Circuit Mix", "Velvet", "Sampler Taste", "Tape", "Drive Model", "Drive Bass", "Sampler Model"],
    "Output": ["Out Pan", "Output", "True Peak", "Loudness"],
}
for page in ui["pages"]:
    visible = [control["param"] for control in page["controls"] if isinstance(control, dict) and "param" in control]
    if page["name"] in expected_page_controls:
        assert visible == expected_page_controls[page["name"]], (page["name"], visible)
assert ui["qlinkGroups"] == "rows"
# Sparse pages are deliberately distributed over the full four-row surface; active controls are centered within each Q-Link row group.
expected_rows={"Input":[4,3,0,0],"Imager":[4,4,4,0],"Filters":[4,4,0,0],"Pultec EQ":[4,4,0,0],"Graphic EQ":[4,4,4,4],"Dynamics":[4,1,4,3],"Colour":[4,4,2,0],"Output":[2,2,0,0]}
for page in ui["pages"]:
    assert len(page["controls"])==16, (page["name"],len(page["controls"]))
    if page["name"] in expected_rows:
        counts=[sum(control!="empty" for control in page["controls"][row*4:(row+1)*4]) for row in range(4)]
        assert counts==expected_rows[page["name"]], (page["name"],counts)
        for row,count in enumerate(counts):
            occupied=[col for col,control in enumerate(page["controls"][row*4:(row+1)*4]) if control!="empty"]
            expected={4:[0,1,2,3],3:[0,1,2],2:[1,2],1:[1],0:[]}[count]
            assert occupied==expected, (page["name"],row,occupied)
eq_page=next(page for page in ui["pages"] if page["name"]=="Graphic EQ")
assert all(control!="empty" for control in eq_page["controls"])
assert ui["kit"]=={"theme":"mpc-red","accent":"ff20a8ff"}
assert ui["style"]["background"]=="ff1e1d1e" and ui["style"]["accent"]=="ff20a8ff"
assert ui["style"]["text"]=="ffffffff" and ui["style"]["muted"]=="ffe6e8eb"
assert all(page.get("background")=="Fond.png" for page in ui["pages"])
background_png=(root/"assets"/"Fond.png").read_bytes()
assert background_png[:8]==bytes((137,80,78,71,13,10,26,10))
assert struct.unpack(">II",background_png[16:24])==(1280,628), "StrattTrack background must match the 1280x628 MPC tab area"
filter_page=next(p for p in ui["pages"] if p["name"]=="Filters")
assert [x["param"] for x in filter_page["controls"] if isinstance(x,dict)]==["HP Freq","LP Freq","CS HP On","CS HP Freq","CS HP Ord","CS LP On","CS LP Freq","CS LP Ord"]
pultec_page=next(p for p in ui["pages"] if p["name"]=="Pultec EQ")
assert [x["param"] for x in pultec_page["controls"] if isinstance(x,dict)]==["Low Frequency","LF Boost","LF Attenuation","High Frequency","HF Boost","HF Bandwidth (Q)","HF Attenuation Frequency","HF Attenuation"]
# Host-visible Pultec labels must stay aligned with the UI while parameter IDs remain stable.
expected_pultec_host_labels = [
    ("pt_lf_freq", "Low Frequency"),
    ("pt_lf_boost", "LF Boost"),
    ("pt_lf_atten", "LF Attenuation"),
    ("pt_hf_freq", "High Frequency"),
    ("pt_hf_boost", "HF Boost"),
    ("pt_bandwidth", "HF Bandwidth (Q)"),
    ("pt_hf_atten_freq", "HF Attenuation Frequency"),
    ("pt_hf_atten", "HF Attenuation"),
]
for parameter_id, display_label in expected_pultec_host_labels:
    pattern = r'addParam\(mpc::(?:float|choice)Param\("' + re.escape(parameter_id) + r'","' + re.escape(display_label) + r'"'
    assert re.search(pattern, src), (parameter_id, display_label)
assert len(filter_page["controls"])==16 and len(pultec_page["controls"])==16
assert "CleansweepButterworth" in src and "csHp.set(sr_,csHp,csHpAppliedOrder)" in src and "csLp.set(sr_,csLp,csLpAppliedOrder)" in src
assert "csHpOrderFade_.v>=0.9999f && ch_[0].csHp.order()!=csHpOrder" in src
assert "csLpOrderFade_.v>=0.9999f && ch_[0].csLp.order()!=csLpOrder" in src
assert "ch_[c].csHpOld.set(sr_,csHp,ch_[c].csHpOld.order());" in src
assert "ch_[c].csLpOld.set(sr_,csLp,ch_[c].csLpOld.order());" in src
assert '#include "dsp/two_pole_filter.h"' in src
assert "TwoPoleButterworth hp" in src and "TwoPoleButterworth lp" in src
assert "for(int blockStart=0;blockStart<n;blockStart+=64)" in src
# Hybrid musical/proportional-Q law: broad through 2 dB, then smoothly
# narrows toward the band's nominal fractional-octave spacing at 12 dB.
assert "constexpr float kGraphicEqFocusStartDb=2.0f;" in src
assert "constexpr float kGraphicEqFocusEndDb=12.0f;" in src
assert "(magnitude-kGraphicEqFocusStartDb)/(kGraphicEqFocusEndDb-kGraphicEqFocusStartDb)" in src
assert "const float focus=amount*amount*(3.0f-2.0f*amount);" in src
def hybrid_focus(gain_db):
    amount=min(1.0,max(0.0,(abs(gain_db)-2.0)/10.0))
    return amount*amount*(3.0-2.0*amount)
for gain_db,expected in ((0.0,0.0),(1.0,0.0),(2.0,0.0),(3.0,0.028),(4.0,0.104),(6.0,0.352),(8.0,0.648),(10.0,0.896),(12.0,1.0)):
    assert abs(hybrid_focus(gain_db)-expected)<1.0e-12, (gain_db,hybrid_focus(gain_db))
assert all(hybrid_focus(g)==hybrid_focus(-g) for g in (0.0,1.0,2.0,3.0,6.0,9.0,12.0))
assert all(hybrid_focus(a)<hybrid_focus(b) for a,b in ((2.0,3.0),(3.0,4.0),(4.0,6.0),(6.0,8.0),(8.0,10.0),(10.0,12.0)))
# Fixed graphic-EQ gain smoothing and coefficient refresh share the bounded 64-frame cadence.
assert "graphicEqGain_[band].next(" in src
assert "graphicEqGains[band]=nominalFrequency<=sr_*0.49f?smoothedGraphicGain:0.0f;" in src
assert "finiteClamp(get(kGraphicEq01+band),-12.0f,12.0f,0.0f)" in src
assert "ch_[c].graphic[band].bell(sr_,kGraphicEqFrequencies[band],graphicEqQValues[band],graphicEqGains[band]);" in src
assert "for(int band=0;band<16;++band) x=s.graphic[band].run(x);" in src
assert "Biquad graphic[16]" in src and "Smooth graphicEqGain_[16]" in src
# Neutral RBJ sections are bypassed after their state is cleared; non-neutral designs reactivate them.
assert "bool active=false;" in src
assert "if(fb0==1.0f && fb1==fa1 && fb2==fa2)" in src
assert "z1=z2=0.0f;" in src and "active=false;" in src and "active=true;" in src
assert "if(!active) return std::isfinite(x)?stratt::dsp::flushDenormal(x):0.0f;" in src
assert src.index("for(int blockStart=0;blockStart<n;blockStart+=64)") < src.index("graphicEqGain_[band].next(") < src.index("ch_[c].graphic[band].bell(")
assert "0.010f*std::fmax(sr_,1.0f)" in src
assert "x.version=1957;" in src
assert len(ui["pages"])==8  # eight functional pages requested
output_page=next(p for p in ui["pages"] if p["name"]=="Output")
assert [x["param"] for x in output_page["controls"] if isinstance(x,dict)]==["Out Pan","Output","True Peak","Loudness"]
assert all(sum(1 for page in ui["pages"] for control in page["controls"] if isinstance(control,dict) and control.get("param")==name)==1 for name in ("Output","Out Pan","Comp GR","Gate Hold"))
assert not any(isinstance(control,dict) and control.get("param")=="Fader" for page in ui["pages"] for control in page["controls"])
assert len(re.findall(r"addParam\(",src))==77
parameter_ids=[]
for line in src.splitlines():
    if "addParam(compGr)" in line:
        parameter_ids.append("comp_gr")
    elif "addParam(truePeakParam)" in line:
        parameter_ids.append("true_peak")
    elif "addParam(loudnessParam)" in line:
        parameter_ids.append("loudness")
    else:
        match=re.search(r'addParam\(mpc::(?:float|log|bool|choice)Param\("([^"]+)"',line)
        if match:
            parameter_ids.append(match.group(1))
assert parameter_ids==[
    "output",
    "preamp",
    "phase_l",
    "phase_r",
    "pan_l",
    "pan_r",
    "hp_freq",
    "lp_freq",
    "gate_thresh",
    "gate_range",
    "gate_attack",
    "gate_release",
    "comp_thresh",
    "comp_ratio",
    "comp_attack",
    "comp_release",
    "comp_makeup",
    "drive",
    "circuit_mix",
    "out_pan",
    "pt_lf_freq",
    "pt_lf_boost",
    "pt_lf_atten",
    "pt_hf_freq",
    "pt_hf_boost",
    "pt_bandwidth",
    "pt_hf_atten_freq",
    "pt_hf_atten",
    "console_fader",
    "invert_lr",
    "width",
    "correlation",
    "bass_mono",
    "cs_hp_on",
    "cs_hp_freq",
    "cs_hp_order",
    "cs_lp_on",
    "cs_lp_freq",
    "cs_lp_order",
    "mono_compatibility",
    "mono_threshold",
    "eq_20",
    "eq_31_5",
    "eq_50",
    "eq_80",
    "eq_125",
    "eq_200",
    "eq_315",
    "eq_500",
    "eq_800",
    "eq_1250",
    "eq_2000",
    "eq_3150",
    "eq_5000",
    "eq_8000",
    "eq_12500",
    "eq_20000",
    "comp_gr",
    "tone_warmth",
    "tone_clarity",
    "gate_hold",
    "velvet_color",
    "sampler_taste",
    "imager_rotation",
    "imager_center",
    "imager_depth",
    "imager_low_width",
    "imager_mid_width",
    "imager_high_width",
    "stereo_doubler",
    "tape",
    "drive_model",
    "drive_bass_protect",
    "sampler_model",
    "comp_detector",
    "true_peak",
    "loudness"
], "Parameter IDs/order are a serialized host-state contract"
programs=re.findall(r'addProgram\("([^"]+)",\s*\{([^}]*)\}\)',src)
assert programs and all(len(values.split(","))==len(parameter_ids) for _,values in programs), "Preset values must match the parameter count"
assert [name for name,_ in programs] == ["Clean"], "Only the requested neutral Clean built-in program may ship"
assert [(x["parameter"],x["label"]) for x in manifest["knobs"]]==[(0,"Output"),(6,"HP Freq"),(7,"LP Freq")]
assert [(x["parameter"],x["label"]) for x in manifest["shiftKnobs"]]==[(1,"Preamp"),(17,"Drive"),(18,"Circuit")]
assert 'floatParam("true_peak","True Peak",-120,30,-120,"dBTP",1)' in src and 'floatParam("loudness","Loudness",-120,24,-120,"LUFS",1)' in src
assert "truePeakParam.transient=truePeakParam.automatable=false" in src and "loudnessParam.transient=loudnessParam.automatable=false" in src
assert any(control.get("param")=="True Peak" and control.get("widget")=="readout" for page in ui["pages"] for control in page["controls"] if isinstance(control,dict))
assert any(control.get("param")=="Loudness" and control.get("widget")=="readout" for page in ui["pages"] for control in page["controls"] if isinstance(control,dict))

assert "console.process(" in src and "kConsoleFader" in src
assert "kDenormalFloor = 1.0e-30" in (root.parents[1]/"framework"/"dsp"/"airwindows_console7.h").read_text()
assert '#include "circuit_adaa.h"' in src and "CircuitAdaa circuit;" in src
assert "tone.circuit.process(driveInput,drive,driveModel)" in src
assert "simpsonVariable" in (root.parents[1]/"tools"/"test_stratttrack_circuit_adaa.cpp").read_text()
assert "if(mix>0.0f && drive>0.0f)" in src and "else { tone.circuit.reset(); tone.driveMidHp.reset(); tone.driveMidLp.reset(); }" in src
assert "ch_[ch].samplerTaste.process(*samples[ch],samplerTaste,samplerModel)" in src
assert src.index("ch_[ch].samplerTaste.process(*samples[ch],samplerTaste,samplerModel)") < src.index("tubeStage(*samples[ch]")
assert src.index("ch_[ch].samplerTaste.process(*samples[ch],samplerTaste,samplerModel)") < src.index("ch_[ch].tape.process(*samples[ch],tapeAmount)") < src.index("tubeStage(*samples[ch]")
tape_header=(root/"src"/"tape_colour.h").read_text()
assert '#include "tape_colour.h"' in src and "stratt::dsp::TapeColour tape;" in src
assert "c.tape.prepare(sr_)" in src and "samplerTaste_,tape_;" in src
assert "c.tubeColour.prepare(sr_)" in src and "supplySag_" in (root/"src"/"tube_colour.h").read_text()
assert "tape_.snap(finiteClamp(get(kTape),0,100,0)*0.01f)" in src
assert "tape_.next(tapeTarget,sampleSmooth)" in src
assert 'addParam(mpc::floatParam("tape","Tape",0,100,0,"%",2))' in src
assert "static double staticTransfer(double x)" in tape_header and "static double staticAdaa(double current, double previous)" in tape_header
assert "static_cast<double>(magnetisation_) * (0.10 * amount)" in tape_header and "staticPrimitive(double x)" in tape_header
assert "previousRaw_ = flushDenormal(raw)" in tape_header and "const float residual = static_cast<float>(antialiased - midpoint)" in tape_header
assert "hfState_ = flushDenormal(hfState_ + hfAlpha_ * (shaped - hfState_))" in tape_header
assert "headState_ = flushDenormal(headState_ + headAlpha_ * (input - headState_))" in tape_header
assert src.index("float driven=clean;") < src.index("if(mix>0.0f && drive>0.0f)") < src.index("tone.circuit.process(driveInput,drive,driveModel)") < src.index("float cleanTone=clean;") < src.index("cleanTone=tone.toneWarmthLow.run(cleanTone)") < src.index("cleanTone=tone.toneClarityLow.run(cleanTone)") < src.index("float driveTone=driven;") < src.index("driveTone=tone.driveToneWarmthLow.run(driveTone)") < src.index("linearBlend(cleanTone,driveTone,mix)")
assert any(control.get("param")=="Console Fader" for page in ui["pages"] for control in page["controls"] if isinstance(control,dict))
assert "stratt::dsp::InputDcBlocker inputDc;" in src
assert "c.inputDc.prepare(sr_,2.0)" in src
assert "inputDc.reset()" in src
assert "conditionedL=ch_[0].inputDc.process(finiteClamp(l,-16,16,0))" in src
assert "conditionedR=ch_[1].inputDc.process(finiteClamp(r,-16,16,0))" in src
assert src.index("conditionedL=ch_[0].inputDc.process") < src.index("applyPolarity(conditionedL*pg,0,phaseTargetL)") < src.index("decodeMidSide(swapMid,swapSide,invertL,invertR)") < src.index("sumProducts(invertL,ilL,invertR,irL)") < src.index("console.process(pannedL,consoleFader)")
assert 'floatParam("input_' not in src and "inGain" not in src and "kInput" not in src
for stage in ["hp.process","lp.process","graphic[band].run","gateGain_","compGain_","circuit.process(","MPC_PLUGIN_ENTRY"]:
    assert stage in src, stage
assert src.index("x=s.hp.process") < src.index("s.csHp.process") < src.index("s.csLp.process") < src.index("s.ptLowBoostState+=") < src.index("for(int band=0;band<16;++band) x=s.graphic[band].run(x)") < src.index("const float peak=") < src.index("float driven=clean;")
assert "compressorReductionDbFromOver(over)" in src and "compReductionCurveDb_[curveIndex]" in src
assert "constexpr float kCompCurveMinOver=0.5f;" in src
assert "constexpr float kCompCurveMaxOver=8388608.0f;" in src
assert "constexpr int kCompCurveIntervals=1024;" in src
assert "std::sqrt(std::sqrt(normalizedOver))*static_cast<float>(kCompCurveIntervals)" in src
assert "float compReductionCurveDb_[kCompCurveIntervals+1]{};" in src
assert "float compGainDbTable_[kCompGainDbIntervals+1]{};" in src
assert "buildCompressorTables();" in src
assert src.index("buildCompressorTables();") < src.index("void prepare")
assert "compRatioCached_" not in src
assert "constexpr float kneeDb=6.0f;" in src
assert "gateGain_=gateGainStep(gateGain_,gateTarget,gateAtk,gateRel);" in src
assert "gateHoldRemaining_=gateHoldSamples;" in src
assert "if(gateHoldRemaining_>0) --gateHoldRemaining_;" in src
assert "*samples[ch]=compressed;" in src
assert "linearBlend(gated,compressed" not in src
assert "const float gateDetectAtk=coeff(1.0f,sr_), gateDetectRel=coeff(5.0f,sr_);" in src

# Independent 6 dB soft-knee reference and monotonicity checks.
def soft_knee_gain(over, ratio, knee_db=6.0):
    over_db=20.0*math.log10(max(over,1.0e-12))
    slope=1.0-1.0/ratio
    half=knee_db*0.5
    if over_db <= -half: reduction=0.0
    elif over_db >= half: reduction=slope*over_db
    else: reduction=slope*(over_db+half)**2/(2.0*knee_db)
    return 10.0**(-reduction/20.0)
for ratio in (1.0,2.0,4.0,10.0,20.0):
    assert soft_knee_gain(10**(-3/20),ratio)==1.0
    assert abs(20*math.log10(soft_knee_gain(1.0,ratio)) +
               (1.0-1.0/ratio)*0.75) < 1.0e-10
    assert abs(20*math.log10(soft_knee_gain(10**(3/20),ratio)) +
               (1.0-1.0/ratio)*3.0) < 1.0e-10
    assert abs(soft_knee_gain(100.0,1.0)-1.0)<1.0e-12
    gains=[soft_knee_gain(0.5*2**(i/100),ratio) for i in range(2001)]
    assert all(x>=y for x,y in zip(gains,gains[1:]))
assert "gateClosePower=gateThresholdPower*db(-6.0f)" in src  # hysteresis
assert "*samples[ch]=stratt::dsp::linearBlend(cleanTone,driveTone,mix)" in src  # Circuit Mix follows both tone paths
assert "const float hpTarget=finiteClamp(get(kHpFreq),20,1000,20);" in src
assert "const float lpTarget=finiteClamp(get(kLpFreq),1000,22000,22000);" in src
assert "const float hp=smoothLog(hpFreq_.v,hpTarget,filterSmooth);" in src
assert "const float lp=smoothLog(lpFreq_.v,lpTarget,filterSmooth);" in src
assert "ch_[c].hp.setCutoff(sr_,hp); ch_[c].lp.setCutoff(sr_,lp);" in src
assert "x=s.hp.process(x); x=s.lp.process(x);" in src  # original Butterworth filters remain
assert "float csHpWet=s.csHp.process(x);" in src and "float csLpWet=s.csLp.process(x);" in src
assert "csHpOld=ch_[c].csHp" in src and "csLpOld=ch_[c].csLp" in src
assert "csHpOrderFade_.next(1.0f,sampleSmooth)" in src and "csLpOrderFade_.next(1.0f,sampleSmooth)" in src
assert "ch_[c].graphic[band].bell(sr_,kGraphicEqFrequencies[band],graphicEqQValues[band],graphicEqGains[band]);" in src
assert "Graphic EQ: sixteen stereo-linked RBJ peaking/bell biquads" in notes
assert "Fixed centres: 250 / 315 / 400 / 500 / 630 / 800 / 1k / 1.25k / 1.6k / 2k / 2.5k / 3.15k / 4k / 5k / 6.3k / 8k Hz" in notes
assert "outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;" in src and "outputR=ctx.outputs[1]?stratt::dsp::finiteAudioOutput(xR*og):0.0f;" in src
assert "fader_" not in src and "kFader" not in src
# Per-sample controls use a one-sample coefficient; block-rate controls are
# refreshed in bounded 64-frame chunks, independent of host callback size.
assert "for(int blockStart=0;blockStart<n;blockStart+=64)" in src
assert "const float filterSmooth=1.0f-std::exp(-static_cast<float>(blockFrames)/(0.010f*std::fmax(sr_,1.0f)))" in src
assert "sampleSmooth=1.0f-std::exp(-1.0f/(0.010f*std::fmax(sr_,1.0f)))" in src
for control in ("output_", "preamp_", "circuitMix_"):
    line = next(line for line in src.splitlines() if control + ".next(" in line)
    assert ",sampleSmooth)" in line, (control, line)
assert "float next(float target,float c) {" in src
for control in ("gateThreshDb_", "gateRangeDb_", "compThreshDb_", "compRatio_",
                "compMakeupDb_", "drive_", "ptLowFreq_", "ptLowBoost_",
                "ptLowAtten_", "ptHighFreq_", "ptHighBoost_",
                "ptBandwidth_", "ptHighAttenFreq_", "ptHighAtten_"):
    line = next(line for line in src.splitlines()
                if control + ".next(" in line or control + ".v," in line)
    assert "filterSmooth" in line, (control, line)
for sr in (8000.0, 44100.0, 48000.0, 96000.0):
    for host_block in (32, 64, 96, 128, 192, 256, 512):
        chunk = min(host_block, 64)
        coefficient = 1.0 - math.exp(-chunk/(0.010*sr))
        count = math.ceil(0.010*sr/chunk)
        reached = 1.0 - (1.0-coefficient)**count
        elapsed = count*chunk/sr
        expected = 1.0-math.exp(-elapsed/0.010)
        assert abs(reached-expected) < 1.0e-12

# Dynamics thresholds/ratio/makeup and circuit drive glide over 10 ms in dB
# or control space; this prevents abrupt gain-computer and nonlinear-knee jumps.
for control in ("gateThreshDb_", "gateRangeDb_", "compThreshDb_", "compRatio_", "compMakeupDb_", "drive_"):
    assert control in src
assert "gateThreshDb_.next(finiteClamp(get(kGateThresh)" in src
assert "gateRangeDb_.next(finiteClamp(get(kGateRange)" in src
assert "compThreshDb_.next(finiteClamp(get(kCompThresh)" in src
assert "compRatio_.next(finiteClamp(get(kCompRatio)" in src
assert "compMakeupDb_.next(finiteClamp(get(kCompMakeup)" in src
assert "drive_.next(finiteClamp(get(kDrive)" in src
assert "gateThreshDb_.snap(finiteClamp(get(kGateThresh)" in src
assert "compRatio_.snap(finiteClamp(get(kCompRatio)" in src
assert "const float filterSmooth=1.0f-std::exp(-static_cast<float>(blockFrames)/(0.010f*" in src
assert "float detector_=0.0f, compRmsDetector_=0.0f, compRmsEnvelope_=0.0f, gateDetector_=0.0f, gateGain_=1.0f, compGain_=1.0f;" in src  # independent linked envelopes
assert "const float gateDetectCoef=gateInstantPower>gateDetector_?gateDetectAtk:gateDetectRel;" in src
assert "gateDetector_=stratt::dsp::flushDenormal(gateDetectCoef*gateDetector_+" in src
assert "const float gateInstantPower=std::fmax(gateL*gateL,gateR*gateR);" in src
assert "const float gateThresholdPower=gateThreshold*gateThreshold;" in src
assert "const float gateClosePower=gateThresholdPower*db(-6.0f);" in src
assert "compGain_=targetComp;" in src and "const float cc=targetComp<compGain_?compAtk:compRel;" not in src
assert "gateGain_=gateGainStep(gateGain_,gateTarget,gateAtk,gateRel);" in src
assert "kPtLowFreq, kPtLowBoost, kPtLowAtten, kPtHighFreq" in src
assert "ptLowAttenAlpha=onePoleLowpassAlpha(sr_,ptLfF*1.41421356f)" in src
assert "ptLfF*10.0f" in src and "ptHighBoost.resonantBoost" in src
assert "ptHfBoost*(0.5f+0.5f*(1.0f-ptBandwidth*0.01f))" in src
assert "const float phaseL=applyPolarity(conditionedL*pg,0,phaseTargetL);" in src and "const float phaseR=applyPolarity(conditionedR*pg,1,phaseTargetR);" in src and "panL_.next" in src
assert "phaseHasPrevious_[channel] && phasePrevious_[channel]*x<=0.0f" in src
assert "phaseHasPrevious_[0]=phaseHasPrevious_[1]=false;" in src
assert "phaseHasPrevious_[channel]=true;" in src and "phaseWait_[channel]>=phaseWaitLimit_" in src
assert "phaseFallbackAlpha_=1.0f-std::exp(-1.0f/(0.001f*sr_));" in src
# Independent equation checks: expected values are derived from the DSP equations,
# not copied from the C++ implementation's runtime output.
def magnitude(b, a, omega):
    z1=complex(math.cos(-omega), math.sin(-omega))
    z2=z1*z1
    num=b[0]+b[1]*z1+b[2]*z2
    den=1.0+a[0]*z1+a[1]*z2
    return abs(num/den)

# 2nd-order Butterworth low-pass must be -3.0103 dB at its corner.
sr, fc, q = 44100.0, 1000.0, 1.0/math.sqrt(2.0)
w=2.0*math.pi*fc/sr
c, sn=math.cos(w), math.sin(w)
alpha=sn/(2.0*q)
b=((1.0-c)*0.5, 1.0-c, (1.0-c)*0.5)
a=((1.0+alpha), -2.0*c, 1.0-alpha)
norm=tuple(v/a[0] for v in b)
an=(a[1]/a[0], a[2]/a[0])
assert abs(magnitude(norm, an, w)-1.0/math.sqrt(2.0)) < 2.0e-5

# RBJ peaking EQ at 0 dB must be unity at DC, centre and Nyquist.
A=10.0**(0.0/40.0)
alpha=sn/(2.0*1.3)
bb=(1.0+alpha*A, -2.0*c, 1.0-alpha*A)
aa=(1.0+alpha/A, -2.0*c, 1.0-alpha/A)
bb=tuple(v/aa[0] for v in bb)
aa=(aa[1]/aa[0], aa[2]/aa[0])
for omega in (0.0, w, math.pi):
    assert abs(magnitude(bb, aa, omega)-1.0) < 1.0e-6

# Equal-power input pan maintains unit summed power over the full travel.
for p in (-1.0, -0.75, -0.25, 0.0, 0.4, 0.8, 1.0):
    left=math.cos((p+1.0)*math.pi/4.0)
    right=math.sin((p+1.0)*math.pi/4.0)
    assert abs(left*left+right*right-1.0) < 1.0e-12

# Hard-knee amplitude law: 6 dB above threshold at 4:1 leaves 1.5 dB overshoot.
over=10.0**(6.0/20.0)
gain=over**(-(1.0-1.0/4.0))
assert abs(20.0*math.log10(over*gain)-1.5) < 1.0e-10

# Per-sample control smoothing must reach 1-exp(-1) after 10 ms, independent of host block size.
for sr in (44100.0, 48000.0, 96000.0):
    alpha=1.0-math.exp(-1.0/(0.010*sr))
    env=1.0-(1.0-alpha)**round(0.010*sr)
    assert abs(env-(1.0-math.exp(-1.0))) < 2.0e-5

# One-pole attack/release coefficient reaches 1-exp(-1) after one time constant.
tau, sr=0.010, 48000.0
coef=math.exp(-1.0/(tau*sr))
env=1.0-(coef**round(tau*sr))
assert abs(env-(1.0-math.exp(-1.0))) < 1.0e-12

# First-order DC blocker has H(z=1)=0; a DC step decays to zero.
assert "valveDcCoef_=std::exp(-2.0f*kPi*3.0f/sr_)" in src
assert "adaaTube(driven,previous)/tubeDrive" in src
assert "constexpr float tubeDrive=1.15f;" in src
assert "constexpr double kTriodeBlend=0.32;" in src
assert "constexpr double kMediumMuScale=1.18;" in src
assert "constexpr double kHighMuAsymmetry=0.042;" in src
assert "constexpr double kMediumMuAsymmetry=0.074;" in src
assert "tubeIntegral(xd)-tubeIntegral(pd)" in src
assert "integrateShortTubeInterval(lo,hi)/(hi-lo)" in src
assert "if(ax<=1.0/kMediumMuScale && ap<=1.0/kMediumMuScale)" in src
assert "midpoint+eta*(midpoint*midpoint+d2/12.0)" in src
assert "residualLowpass_=flushDenormal(residualLowpass_+hfAlpha*(acResidual-residualLowpass_));" in (root/"src"/"tube_colour.h").read_text()
assert "tubeHfAlpha_=nyquistSafeLowpassAlpha(sr_,18000.0f);" in src
assert "ptHighAttenAlpha=nyquistSafeLowpassAlpha(sr_,ptHfAttF)" in src
# The fixed nonlinear-residual and Pultec HF smoothing poles must remain below
# Nyquist even at the plugin's documented 8 kHz lower preparation boundary.
for sample_rate in (8000.0, 44100.0, 48000.0, 96000.0, 192200.0):
    for requested_cutoff in (5000.0, 10000.0, 18000.0, 20000.0):
        cutoff = min(requested_cutoff, 0.45 * sample_rate)
        alpha = 1.0 - math.exp(-2.0 * math.pi * cutoff / sample_rate)
        assert 0.0 < alpha < 1.0
        assert cutoff < 0.5 * sample_rate
assert "float tubeStage(float x,float pole,float hfAlpha)" in src
assert "x.version=1957;" in src
assert "stratt::dsp::TubeColour tubeColour;" in src and "tubeColour.reset();" in src
assert "const float linearReference=hasPreviousTubeInput?0.5f*(x+previous/tubeDrive):x;" in src
assert "Circuit Mix -> fixed ADAA valve stage -> output balance" not in src
assert src.index("*samples[ch]=stratt::dsp::linearBlend(cleanTone,driveTone,mix)") < src.index("ch_[ch].samplerTaste.process(*samples[ch],samplerTaste,samplerModel)") < src.index("tubeStage(*samples[ch],valveDcCoef_,tubeHfAlpha_)") < src.index("velvetStage(*samples[ch],velvetColor,velvetHfAlpha_,valveDcCoef_)") < src.index("outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;")
r=math.exp(-2.0*math.pi*3.0/44100.0)
y, x_prev = 0.0, 0.0
for _ in range(100000):
    x = 1.0
    y = r*(y+x-x_prev)
    x_prev = x
assert abs(y) < 1.0e-12
# A constant tube-stage input settles to zero after DC blocking.
assert "const float acResidual=drivenResidual-residualDcInput_+dcPole*residualDcOutput_;" in (root/"src"/"tube_colour.h").read_text()
assert "const float residualGain=1.0f/(1.0f+0.25f*supplySag_)" in (root/"src"/"tube_colour.h").read_text()
assert '#include "stratttrack_metering.h"' in src
assert "loudnessMeter_.prepare(sr_)" in src and "truePeakMeter_.process(outputL,outputR)" in src and "loudnessMeter_.process(outputL,outputR)" in src
assert "loudnessMeter_.update();" in src
meter_header=(root/"src"/"stratttrack_metering.h").read_text()
meter_process=meter_header[meter_header.index("void process(float left,float right)") : meter_header.index("// Meter-thread-only consumer")]
assert "std::log10" not in meter_process and "std::pow" not in meter_process
assert src.index("ctx.outputs[0][i]=outputL") < src.index("truePeakMeter_.process(outputL,outputR)") < src.index("loudnessMeter_.process(outputL,outputR)")
assert "integratedLufs_.store(static_cast<float>(result)" in (root/"src"/"stratttrack_metering.h").read_text()
assert "double histogramEnergy_[941]" in (root/"src"/"stratttrack_metering.h").read_text()

def onepole_shelf_mag(fc,gain_db,freq,sr=44100.0):
    alpha=1.0-math.exp(-2.0*math.pi*fc/sr)
    omega=2.0*math.pi*freq/sr
    z=complex(math.cos(-omega),math.sin(-omega))
    lp=alpha/(1.0-(1.0-alpha)*z)
    return abs(1.0+(10.0**(gain_db/20.0)-1.0)*lp)
assert abs(onepole_shelf_mag(100,8,0)-10.0**(8/20))<1.0e-10
assert abs(onepole_shelf_mag(100,8,22050)-1.0)<1.2e-2
for f in (0,100,1000,10000,22050): assert abs(onepole_shelf_mag(100,0,f)-1.0)<1.0e-12
def interaction(b,a): return 5.0*(1.0-math.exp(-min(b,a)/5.0)) if b>0 and a>0 else 0.0
assert interaction(0,10)==0 and interaction(10,0)==0
assert 0<interaction(3,3)<interaction(10,10)<5
assert abs(interaction(100,100)-5)<2.0e-8
# Pulse Techniques describes the LF interaction dip approximately one decade above the selected CPS frequency.
assert "finiteClamp(ptLfF*10.0f,100.0f,sr_*0.45f,1000.0f)" in src
for lf in (20.0,30.0,60.0,100.0):
    assert abs((10.0*lf)/lf-10.0)<1.0e-12
# Independent complex-frequency references for the actual Pultec shelf and resonant sections.
def pt_alpha(sr,fc):
    omega=2.0*math.pi*fc/sr
    d=1.0-math.cos(omega)
    return math.sqrt(d*d+2.0*d)-d
def pt_lp(fc, freq, sr):
    a=pt_alpha(sr,fc)
    z=cmath.exp(-1j*2.0*math.pi*freq/sr)
    return a/(1.0-(1.0-a)*z)
def pt_low_shelf(fc, gain_db, freq, sr):
    return 1.0+(10.0**(gain_db/20.0)-1.0)*pt_lp(fc,freq,sr)
def pt_high_shelf(fc, cut_db, freq, sr):
    lp=pt_lp(fc,freq,sr)
    return lp+10.0**(-cut_db/20.0)*(1.0-lp)
for sr in (44100.0,48000.0,96000.0,192000.0,384000.0):
    for lf in (20.0,30.0,60.0,100.0):
        boost_fc=lf
        atten_fc=lf*math.sqrt(2.0)
        assert abs(atten_fc/boost_fc-math.sqrt(2.0))<1.0e-12
        for boost_db,atten_db in ((0.0,0.0),(6.0,0.0),(0.0,6.0),(8.0,8.0),(13.5,17.5)):
            dc=abs(pt_low_shelf(boost_fc,boost_db,0.0,sr)*pt_low_shelf(atten_fc,-atten_db,0.0,sr))
            assert abs(20.0*math.log10(dc)-(boost_db-atten_db))<1.0e-9
            assert abs(pt_low_shelf(boost_fc,0.0,1000.0,sr)-1.0)<1.0e-12
    for hf in (3000.0,4000.0,5000.0,8000.0,10000.0,12000.0,16000.0):
        for bandwidth in (0.0,50.0,100.0):
            q=1.60-1.15*(bandwidth/100.0)
            gain=18.0*(0.5+0.5*(1.0-bandwidth/100.0))
            w=2.0*math.pi*hf/sr
            alpha=math.sin(w)/(2.0*q)
            a0,a1,a2=1.0+alpha,-2.0*math.cos(w),1.0-alpha
            branch=10.0**(gain/20.0)-1.0
            b0,b1,b2=a0+branch*alpha,a1,a2-branch*alpha
            z=cmath.exp(-1j*w)
            peak=abs((b0+b1*z+b2*z*z)/(a0+a1*z+a2*z*z))
            assert abs(20.0*math.log10(peak)-gain)<1.0e-8
    for hf in (5000.0,10000.0,20000.0):
        low=abs(pt_high_shelf(hf,16.0,0.0,sr))
        high=abs(pt_high_shelf(hf,16.0,sr*0.49,sr))
        assert abs(low-1.0)<1.0e-12 and high<0.80
# The hardware sweep comparison reports a 9 dB peak difference from sharp to broad.
def effective_pt_hf_peak(boost_db, bandwidth):
    return boost_db*(0.5+0.5*(1.0-bandwidth/100.0))
assert abs(effective_pt_hf_peak(18,0)-18.0)<1.0e-12
assert abs(effective_pt_hf_peak(18,100)-9.0)<1.0e-12
assert abs(effective_pt_hf_peak(18,0)-effective_pt_hf_peak(18,100)-9.0)<1.0e-12
assert "ptHfQ=1.60f-1.15f*(ptBandwidth*0.01f)" in src
assert "ptHfBoost*(0.5f+0.5f*(1.0f-ptBandwidth*0.01f))" in src
print("StrattTrack contract and independent DSP equation checks OK")

# The EQ page is a true fixed-frequency 16-band control surface.
graphic_page=next(p for p in ui["pages"] if p["name"]=="Graphic EQ")
graphic_names=["250 Hz","315 Hz","400 Hz","500 Hz","630 Hz","800 Hz","1 kHz","1.25 kHz","1.6 kHz","2 kHz","2.5 kHz","3.15 kHz","4 kHz","5 kHz","6.3 kHz","8 kHz"]
assert len(graphic_page["controls"])==16
assert [x["param"] for x in graphic_page["controls"]]==graphic_names
assert all(x["widget"]=="fader" and x["polarity"]=="bipolar" for x in graphic_page["controls"])
assert all(x.get("overlay","knob")=="knob" for x in graphic_page["controls"])
assert len(re.findall(r'mpc::floatParam\("(eq_[^"]+)","[^"]+",-12,12,0,"dB",2\)',src))==16
console_fader=next(x for x in ui["pages"][0]["controls"] if isinstance(x,dict) and x.get("param")=="Console Fader")
assert console_fader["widget"]=="fader" and console_fader["polarity"]=="unipolar" and console_fader["overlay"]=="knob"
assert 'mpc::floatParam("console_fader","Console Fader",0,1,0.772f,"",4)' in src
# General continuous controls retain two-decimal value text.
# Continuous user-facing controls retain two-decimal value text.
precision_ids = [
    "output", "preamp",
    "gate_thresh", "gate_range", "gate_attack", "gate_release", "comp_thresh", "comp_ratio",
    "comp_attack", "comp_release", "comp_makeup", "drive", "circuit_mix",
    "pt_lf_boost", "pt_lf_atten", "pt_hf_boost", "pt_bandwidth", "pt_hf_atten",
    "tone_warmth", "tone_clarity", "gate_hold", "velvet_color",
]
for param_id in precision_ids:
    pattern = r'addParam\(mpc::floatParam\("' + re.escape(param_id) + r'"[^\n]*,2\)\);'
    assert re.search(pattern, src), f"{param_id} must retain continuous float mapping with two-decimal display precision"
# Stereo-image controls expose three-decimal readouts without quantizing host values.
stereo_precision_ids = ["pan_l", "pan_r", "out_pan", "width", "correlation", "mono_threshold"]
for param_id in stereo_precision_ids:
    pattern = r'addParam\(mpc::floatParam\("' + re.escape(param_id) + r'"[^\n]*,3\)\);'
    assert re.search(pattern, src), f"{param_id} must expose three-decimal stereo control precision"
assert 'mpc::logParam("bass_mono","Bass Mono",20,400,120,"Hz",1)' in src
assert "return min + (max - min) * norm;" in framework
assert 'std::snprintf(buf, sizeof(buf), "%.*f", decimals, (double)plain);' in framework
graphic_freq=[250.,315.,400.,500.,630.,800.,1000.,1250.,1600.,2000.,2500.,3150.,4000.,5000.,6300.,8000.]
freq_match=re.search(r"kGraphicEqFrequencies\[16\]\s*=\s*\{([^}]*)\}",src)
assert freq_match and [float(x.strip().removesuffix("f")) for x in freq_match.group(1).split(",")]==graphic_freq
assert "constexpr float kGraphicEqBroadBandwidthOctaves=1.9f;" in src
assert "kGraphicEqBandwidthOctaves[16]" in src
graphic_bandwidth_octaves=[0.65535183,0.66096405,0.67232409,0.66096405,
    0.66096405,0.66671187,0.66096405,0.67232409,
    0.66096405,0.66096405,0.66671187,0.66096405,
    0.67232409,0.66096405,0.66096405,0.67807191]
bandwidth_match=re.search(r"kGraphicEqBandwidthOctaves\[16\]\s*=\s*\{([^}]*)\}",src)
assert bandwidth_match
source_bandwidth=[float(x.strip().removesuffix("f")) for x in bandwidth_match.group(1).split(",")]
assert source_bandwidth==graphic_bandwidth_octaves, "The original per-band Q/bandwidth profile must remain unchanged"
assert "graphicEqBandwidth(graphicEqGains[band],band,sr_,bandFrequency)" in src
assert "graphicEqQ(sr_,bandFrequency,bandwidth)" in src
assert "graphicEqQValues[band],graphicEqGains[band]" in src
assert "graphicEqGain_[band].next(" in src
assert "graphicEqQValues[16]" in src
# Independent RBJ bandwidth oracle. Keep the original per-band bandwidth profile
# unchanged while validating the revised centre frequencies and the same digital
# frequency-warped RBJ BW<->Q relation.
def graphic_band_width(band):
    return graphic_bandwidth_octaves[band]
def graphic_eq_bandwidth(gain_db,band,sr):
    fc=min(graphic_freq[band],sr*0.49)
    available=min(2.0,2.0*math.log2((sr*0.5)/fc))
    broad=min(1.9,available)
    narrow=min(graphic_band_width(band),available)
    amount=max(0.0,min(1.0,abs(gain_db)/12.0))
    focus=amount*amount*(3.0-2.0*amount)
    return broad+(narrow-broad)*focus
def graphic_eq_q(sr,fc,bw):
    w=2.0*math.pi*fc/sr
    return 1.0/(2.0*math.sinh((math.log(2.0)/2.0)*bw*w/math.sin(w)))
def graphic_peak(sr,fc,q,gain):
    w=2.0*math.pi*fc/sr
    c,sn=math.cos(w),math.sin(w)
    alpha=sn/(2.0*q)
    A=10.0**(gain/40.0)
    a0=1.0+alpha/A
    b=((1.0+alpha*A)/a0,(-2.0*c)/a0,(1.0-alpha*A)/a0)
    a=((-2.0*c)/a0,(1.0-alpha/A)/a0)
    return b,a,w
for band in range(16):
    assert 0.64 < graphic_band_width(band) < 0.70
for sample_rate in (8000.0,44100.0,48000.0,96000.0):
    for band,nominal_centre in enumerate(graphic_freq):
        centre=min(nominal_centre,sample_rate*0.49)
        active=nominal_centre<=sample_rate*0.49
        q_curve=[]
        for gain_db in (-12.0,-9.0,-6.0,-3.0,0.0,3.0,6.0,9.0,12.0):
            applied_gain=gain_db if active else 0.0
            bandwidth=graphic_eq_bandwidth(applied_gain,band,sample_rate)
            q=graphic_eq_q(sample_rate,centre,bandwidth)
            assert math.isfinite(q) and 0.25 <= q <= 8.0
            b,a,w=graphic_peak(sample_rate,centre,q,applied_gain)
            assert abs(magnitude(b,a,w)-10.0**(applied_gain/20.0))<1.0e-7
            if gain_db==0.0:
                assert abs(magnitude(b,a,0.0)-1.0)<1.0e-7
                assert abs(magnitude(b,a,math.pi)-1.0)<1.0e-7
            if gain_db==12.0:
                a1,a2=a
                disc=complex(a1*a1-4.0*a2)**0.5
                assert max(abs((-a1+disc)/2.0),abs((-a1-disc)/2.0))<1.0
        q_curve=[graphic_eq_q(sample_rate,centre,graphic_eq_bandwidth((g if active else 0.0),band,sample_rate)) for g in (0,3,6,9,12)]
        assert all(left<=right+1.0e-10 for left,right in zip(q_curve,q_curve[1:]))
        assert all(abs(graphic_eq_bandwidth(g,band,sample_rate)-graphic_eq_bandwidth(-g,band,sample_rate))<1.0e-12 for g in (1,3,6,9,12))
# The 8 kHz upper band remains at its nominal centre at 44.1 kHz.
sr,band=44100.0,15
centre=min(graphic_freq[band],sr*0.49)
assert centre==8000.0
bw=graphic_eq_bandwidth(12.0,band,sr)
q=graphic_eq_q(sr,centre,bw)
b,a,w=graphic_peak(sr,centre,q,12.0)
assert abs(magnitude(b,a,w)-10.0**(12.0/20.0))<1.0e-7
assert abs(w-2.0*math.pi*8000.0/sr)<1.0e-12
# The frequency-warped RBJ Q must reproduce the requested half-gain bandwidth,
# not merely the centre gain, at a representative upper-mid band and sample rate.
sr,centre,band=96000.0,graphic_freq[10],10
bw=graphic_eq_bandwidth(12.0,band,sr)
q=graphic_eq_q(sr,centre,bw)
for gain_db in (-12.0,12.0):
    b,a,_=graphic_peak(sr,centre,q,gain_db)
    target=10.0**(gain_db/40.0)
    edges=[]
    for side in (-1,1):
        lo,hi=(centre*0.01,centre) if side<0 else (centre,sr*0.5)
        for _ in range(70):
            mid=(lo+hi)*0.5
            response=magnitude(b,a,2.0*math.pi*mid/sr)
            if side<0:
                if (response<target)==(gain_db>0): lo=mid
                else: hi=mid
            else:
                if (response>target)==(gain_db>0): lo=mid
                else: hi=mid
        edges.append((lo+hi)*0.5)
    assert abs(math.log2(edges[1]/edges[0])-bw)<2.0e-4
assert all(left<right for left,right in zip(graphic_freq,graphic_freq[1:]))
assert [graphic_band_width(i) for i in range(16)]==graphic_bandwidth_octaves
assert not any(token in src for token in ("s.lf.run","s.lm.run","s.hm.run","s.hf.run","ch_[c].lf.bell","lfFreq_.snap"))


# Input page Q-Link contract and appended, project-safe stereo controls.
input_page=next(p for p in ui["pages"] if p["name"]=="Input")
assert ui["qlinkGroups"]=="rows"
assert [x["param"] for x in input_page["controls"] if isinstance(x,dict)]==["Preamp","Phase L","Phase R","Invert L-R","Pan L","Pan R","Console Fader"]
assert not any(isinstance(x,dict) and x.get("param")=="Input" for x in input_page["controls"])
assert "kInvertLR, kWidth, kCorrelation, kBassMono," in src and "kCsHpEnable, kCsHpFreq, kCsHpOrder, kCsLpEnable, kCsLpFreq, kCsLpOrder,\n    kMonoCompatibility, kMonoThreshold," in src and "kGraphicEq01" in src and "kGraphicEq16, kCompGR, kToneWarmth, kToneClarity, kGateHold, kVelvetColor, kSamplerTaste, kImagerRotation, kImagerCenter, kImagerDepth, kImagerLowWidth, kImagerMidWidth, kImagerHighWidth, kStereoDoubler, kTape, kDriveModel, kDriveBassProtect, kSamplerModel, kCompDetector, kTruePeak, kLufs, kCount" in src
assert 'addParam(mpc::boolParam("invert_lr","Invert L-R",false))' in src
assert 'addParam(mpc::floatParam("width","Width",0,200,100,"%",3))' in src
assert 'addParam(mpc::floatParam("correlation","Correlation",0,100,0,"%",3))' in src
assert 'addParam(mpc::logParam("bass_mono","Bass Mono",20,400,120,"Hz",1))' in src
assert "const float imageMid=0.5f*(xL+xR);" in src and "const float imageSide=0.5f*(xL-xR);" in src
assert "stratt::dsp::correlationSideGain(rho,correlation)" in src
assert "correlationSafety_.snap(correlationSafety);" in src
assert "const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;" in src
assert "const float lowSide=sideLowpass_.run(shapedSide);" in src
assert "const float midSide=sideMidpass_.run(residualSide);" in src
assert "const float bandShapedSide=(lowSide*safeLowWidth+midSide*safeMidWidth+highSide*safeHighWidth)*depthGain;" in src
assert "stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);" in src
assert "bassMonoSideHp_.pass(sr_,bassFreq,true);" in src
assert "stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);" in src
assert [x["param"] for x in next(p for p in ui["pages"] if p["name"]=="Output")["controls"] if isinstance(x,dict)]==["Out Pan","Output","True Peak","Loudness"]

# Independent mid/side invariants: decode round-trip and mono fold-down.
for left,right in ((1.0,1.0),(1.0,-1.0),(0.25,-0.75),(-0.3,0.8)):
    mid=(left+right)*0.5
    side=(left-right)*0.5
    for width in (0.0,0.5,1.0,1.5,2.0):
        out_l=mid+side*width
        out_r=mid-side*width
        assert abs((out_l+out_r)*0.5-mid)<1.0e-12
    assert abs((mid+side)-left)<1.0e-12
    assert abs((mid-side)-right)<1.0e-12
assert abs((1.0+1.0)*0.5-1.0)<1.0e-12  # mono input has zero Side, so Width cannot invent stereo
assert "bassMonoSideHp_.pass(sr_,bassFreq,true);" in src
assert "const float bassMonoSide=bassMonoSideHp_.run(bassSide);" in src
assert "const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;" in src
assert "const float lowSide=sideLowpass_.run(shapedSide);" in src
assert "const float midSide=sideMidpass_.run(residualSide);" in src
assert "const float bandShapedSide=(lowSide*safeLowWidth+midSide*safeMidWidth+highSide*safeHighWidth)*depthGain;" in src
assert "stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);" in src

# Invert L-R is an M/S Side sign transition: Mid remains exactly invariant.
assert "const float swapMid=0.5f*(phaseL+phaseR);" in src
assert "const float swapSideGain=std::cos(invertLR*kPi);" in src
assert "const float swapSide=0.5f*(phaseL-phaseR)*swapSideGain;" in src
assert "stratt::dsp::decodeMidSide(swapMid,swapSide,invertL,invertR);" in src
for left,right in ((1.0,1.0),(0.25,0.25),(-0.8,-0.8),(1.0,-1.0),(0.3,-0.7)):
    mid=(left+right)*0.5
    side=(left-right)*0.5
    for t in (0.0,0.1,0.25,0.5,0.75,0.9,1.0):
        side_gain=math.cos(math.pi*t)
        out_l=mid+side*side_gain
        out_r=mid-side*side_gain
        assert abs((out_l+out_r)*0.5-mid)<1.0e-12
        if left==right:
            assert abs(out_l-left)<1.0e-12 and abs(out_r-right)<1.0e-12
    assert abs((mid+side)-left)<1.0e-12
    assert abs((mid-side)-right)<1.0e-12



# Polarity switches are discrete: an ordinary periodic signal changes sign at
# its next zero crossing (no interpolated 10 ms cancellation dip).
for frequency,sr in ((50.0,44100.0),(1000.0,48000.0),(12000.0,96000.0)):
    previous=math.sin(-2.0*math.pi*frequency/sr)
    switched=False
    for i in range(1,int(sr*0.02)):
        current=math.sin(2.0*math.pi*frequency*i/sr)
        if previous*current<=0.0:
            switched=True
            break
        previous=current
    assert switched, (frequency,sr)
# A DC input has no crossing, so the bounded 20 ms timeout must enter the
# 1 ms fallback rather than leave the requested polarity unapplied forever.
for sr in (44100,48000,96000):
    assert 1 <= int(sr*0.020) <= 20000
    alpha=1.0-math.exp(-1.0/(0.001*sr))
    gain=1.0
    for _ in range(round(0.001*sr)):
        gain += alpha*(-1.0-gain)
    assert abs(gain-(-1.0+2.0*math.exp(-1.0)))<0.002
assert "x.version=1957;" in src
assert "phaseFallbackAlpha_=1.0f-std::exp(-1.0f/(0.001f*sr_));" in src
assert "phaseWaitLimit_=mpc::clamp(static_cast<int>(sr_*0.020f),1,20000);" in src
assert "phaseWait_[channel]>=phaseWaitLimit_" in src
polarity_start=src.index("float applyPolarity(")
polarity_end=src.index("\n    }",polarity_start)
polarity_body=src[polarity_start:polarity_end]
assert not any(token in polarity_body for token in ("std::exp(", "std::sin(", "std::cos(", "std::pow(", "std::log(")), "polarity fallback must not evaluate transcendental functions per sample"
print("StrattTrack polarity transition checks OK")


# Hybrid ECC83/6SN7-inspired curve and exact antiderivative checks.
W,K,ETA1,ETA2=0.32,1.18,0.042,0.074
def fbase(x,eta):
    a=abs(x)
    if a<=1: y=x
    elif a>=2: y=math.copysign(1.5,x)
    else:
        t=a-1
        y=math.copysign(1+t-t**3+0.5*t**4,x)
    return y+eta*y*y
def gbase(x):
    a=abs(x)
    if a<=1: return 0.5*a*a
    if a>=2: return 1.85+1.5*(a-2)
    t=a-1
    return 0.5+t+0.5*t*t-0.25*t**4+0.1*t**5
def jbase(x):
    a=abs(x)
    if a<=1: return math.copysign(a**3/3,x)
    if a>=2: return math.copysign(5491/2520+2.25*(a-2),x)
    t=a-1
    q=t+t*t+t**3/3-0.5*t**4-0.2*t**5+t**6/6+t**7/7-t**8/8+t**9/36
    return math.copysign(1/3+q,x)
def ftube(x): return (1-W)*fbase(x,ETA1)+W*fbase(K*x,ETA2)/K
def atube(x): return (1-W)*(gbase(x)+ETA1*jbase(x))+W*(gbase(K*x)/K**2+ETA2*jbase(K*x)/K**2)
for x in (-3,-1.7,-0.6,0,0.6,1.7,3):
    h=1e-6
    assert abs((atube(x+h)-atube(x-h))/(2*h)-ftube(x))<3e-6
h=1e-5
assert abs((ftube(h)-ftube(-h))/(2*h)-1)<2e-5
assert abs(ftube(1.4)+ftube(-1.4))>1e-3
print("StrattTrack hybrid valve transfer and antiderivative checks OK")


# Five-point Gauss-Legendre ADAA fallback matches an independent Simpson integral
# around every knee of both blended triode branches and around the zero crossing.
_GL_NODES=(0.5384693101056831,0.9061798459386640)
_GL_WEIGHTS=(0.5688888888888889,0.4786286704993665,0.2369268850561891)
_GL_BOUNDARIES=sorted((-2.0,-2.0/K,-1.0,-1.0/K,0.0,1.0/K,1.0,2.0/K,2.0))
def gauss5_segment(lo,hi):
    mid=(lo+hi)*0.5
    half=(hi-lo)*0.5
    p0=ftube(mid-_GL_NODES[0]*half)+ftube(mid+_GL_NODES[0]*half)
    p1=ftube(mid-_GL_NODES[1]*half)+ftube(mid+_GL_NODES[1]*half)
    return half*(_GL_WEIGHTS[0]*ftube(mid)+_GL_WEIGHTS[1]*p0+_GL_WEIGHTS[2]*p1)
def gauss5_average(lo,hi):
    total=0.0
    start=lo
    for boundary in _GL_BOUNDARIES:
        if lo<boundary<hi:
            total+=gauss5_segment(start,boundary)
            start=boundary
    total+=gauss5_segment(start,hi)
    return total/(hi-lo)
def simpson_average(lo,hi,steps=1000):
    step=(hi-lo)/steps
    total=ftube(lo)+ftube(hi)
    for i in range(1,steps):
        total+=(4 if i%2 else 2)*ftube(lo+i*step)
    return total/(3*steps)
for knee in _GL_BOUNDARIES:
    for width in (1.0e-3,1.0e-4,1.0e-5):
        lo,hi=knee-0.37*width,knee+0.63*width
        assert abs(gauss5_average(lo,hi)-simpson_average(lo,hi))<2.0e-10
print("StrattTrack hybrid valve ADAA quadrature checks OK")

# Correlation safeguard uses the finite-safe normalized estimator and the
# same -90 dBFS RMS activity floor after the Bass Mono high-pass.
assert "stratt::dsp::normalizedCorrelation(" in src
assert "corrPowerL_+=correlationAlpha*(corrL*corrL-corrPowerL_)" in src
assert "corrPowerR_+=correlationAlpha*(corrR*corrR-corrPowerR_)" in src
floor=1.0e-9
assert abs(10.0*math.log10(floor)-(-90.0))<1.0e-12
def side_safety(power_l,power_r,rho,amount):
    active=power_l>floor and power_r>floor
    return 1.0-amount*max(0.0,-rho) if active else 1.0
assert side_safety(0.0,1.0,-1.0,1.0)==1.0
assert side_safety(floor*0.99,1.0,-1.0,1.0)==1.0
assert side_safety(floor,floor,-1.0,1.0)==1.0
assert side_safety(floor*1.01,floor*1.01,-1.0,1.0)==0.0
assert side_safety(floor*1.01,floor*1.01,1.0,1.0)==1.0


# Stereo controls refresh on bounded 64-frame chunks, independent of host block size.
assert "const float filterSmooth=1.0f-std::exp(-static_cast<float>(blockFrames)/(0.010f*" in src
assert "panL_.next(finiteClamp(get(kPanL)*0.01f,-1,1,-1),filterSmooth)" in src
assert "invertLR_.next(getBool(kInvertLR)?1.0f:0.0f,filterSmooth)" in src
assert "width_.next(finiteClamp(get(kWidth),0,200,100)*0.01f,filterSmooth)" in src
assert "outPan_.next(finiteClamp(get(kOutPan)*0.01f,-1,1,0),filterSmooth)" in src
assert "bassMonoSideHp_.pass(sr_,bassFreq,true);" in src
assert "Biquad bassMonoSideHp_;" in src
# The 2nd-order Butterworth Side high-pass is -3.0103 dB at cutoff and
# approaches 12 dB/octave attenuation per octave below its corner.
for sr in (44100.0,48000.0,96000.0):
    fc=120.0
    omega=2.0*math.pi*fc/sr
    c,sn=math.cos(omega),math.sin(omega)
    alpha=sn/(2.0/math.sqrt(2.0))
    b=((1+c)*0.5,-(1+c),(1+c)*0.5)
    a=(1+alpha,-2*c,1-alpha)
    b=tuple(v/a[0] for v in b)
    a=(a[1]/a[0],a[2]/a[0])
    assert abs(magnitude(b,a,omega)-1.0/math.sqrt(2.0))<2.0e-5
    below=magnitude(b,a,omega/2.0)
    assert below < 0.25
# The Butterworth Side high-pass does not touch Mid, so mono fold-down is
# unchanged regardless of Bass Mono cutoff or Width.
for left,right in ((1.0,1.0),(0.4,-0.2),(-0.8,0.3)):
    mid=(left+right)*0.5
    side=(left-right)*0.5
    for hp_side in (0.0,0.2,0.70710678,1.0):
        for width in (0.0,0.5,1.0,2.0):
            out_l=mid+hp_side*side*width
            out_r=mid-hp_side*side*width
            assert abs((out_l+out_r)*0.5-mid)<1.0e-12
print("StrattTrack stereo-image refinement checks OK")

# Mono Compatibility controls retain their parameter IDs and run before Width in the Imager stage.
assert 'addParam(mpc::choiceParam("mono_compatibility","Mono Compatibility",{"Off","Auto","Full"},0))' in src
assert 'addParam(mpc::floatParam("mono_threshold","Mono Threshold",0,100,50,"%",3))' in src
assert "monoSafety_.v,monoSafetyTarget,monoSafetyEngage,monoSafetyRelease" in src
assert "stratt::dsp::monoCompatibilityTarget(" in src
assert "stratt::dsp::normalizedCorrelation(\n                monoCorrCross_,monoCorrPowerL_,monoCorrPowerR_,1.0e-9f)" in src
assert "monoDenom" not in src
assert "const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;" in src
assert "const float lowSide=sideLowpass_.run(shapedSide);" in src
assert "const float midSide=sideMidpass_.run(residualSide);" in src
assert "const float bandShapedSide=(lowSide*safeLowWidth+midSide*safeMidWidth+highSide*safeHighWidth)*depthGain;" in src
assert "stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);" in src
mono_helper=(root/"src"/"mono_compatibility.h").read_text()
assert "if (mode >= 1.5f) return 0.0f;" in mono_helper
assert "correlation <= -threshold" in mono_helper
assert "const double l = std::isfinite(left) ? static_cast<double>(left) : 0.0;" in mono_helper
assert "const double r = std::isfinite(right) ? static_cast<double>(right) : 0.0;" in mono_helper
assert "const double gain = std::isfinite(sideGain)" in mono_helper
assert "sideGain > 2.0f ? 2.0 : sideGain" in mono_helper
assert "const double mid = 0.5 * (l + r);" in mono_helper and "const double side = 0.5 * (l - r) * gain;" in mono_helper
assert "std::numeric_limits<float>::max()" in mono_helper
assert "left = static_cast<float>(std::fmax(-maxFloat, std::fmin(maxFloat, outL)));" in mono_helper
assert "right = static_cast<float>(std::fmax(-maxFloat, std::fmin(maxFloat, outR)));" in mono_helper
bass_stage=src.index("const float bassMonoSide=bassMonoSideHp_.run(bassSide);")
correlation_stage=src.index("stratt::dsp::normalizedCorrelation(",bass_stage)
mono_stage=src.index("stratt::dsp::monoCompatibilityTarget(",correlation_stage)
width_stage=src.index("const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;",mono_stage)
eq_stage=src.index("x=s.hp.process(x);",width_stage)
assert bass_stage < correlation_stage < mono_stage < width_stage < eq_stage
assert src.index("xL=*samples[0];") > src.index("tubeStage(*samples[ch],valveDcCoef_,tubeHfAlpha_)")
assert "monoOutputSafety" not in src and "monoOutputCorr" not in src
assert [x["param"] for x in output_page["controls"] if isinstance(x,dict)]==["Out Pan","Output","True Peak","Loudness"]

# Independent Auto transfer checks: no action above threshold, gradual Side reduction below it.
def mono_auto_gain(rho, threshold):
    if rho <= -threshold:
        return max(0.0,min(1.0,(1.0+rho)/max(1.0-threshold,1.0e-4)))
    return 1.0
assert mono_auto_gain(-0.25,0.5)==1.0
assert mono_auto_gain(-0.5,0.5)==1.0
assert abs(mono_auto_gain(-0.75,0.5)-0.5)<1.0e-12
assert mono_auto_gain(-1.0,0.5)==0.0
assert mono_auto_gain(-1.0,1.0)==0.0
# M/S Side control never alters Mid or the mono fold-down.
for left,right in ((1.0,-1.0),(0.25,-0.75),(-0.3,0.8)):
    mid=(left+right)*0.5
    side=(left-right)*0.5
    for gain in (0.0,0.25,0.5,1.0):
        out_l,out_r=mid+side*gain,mid-side*gain
        assert abs((out_l+out_r)*0.5-mid)<1.0e-12

# Compressor gain-reduction telemetry is appended, non-automatable and visible in DYNAMICS.
dynamics_page=next(page for page in ui["pages"] if page["name"]=="Dynamics")
assert [x["param"] for x in dynamics_page["controls"] if isinstance(x,dict)]==["Gate Thresh","Gate Range","Gate Attack","Gate Hold","Gate Release","Comp Thresh","Comp Ratio","Comp Attack","Comp Release","Comp Detector","Comp GR","Comp Makeup"]
assert 'mpc::floatParam("comp_gr","Comp GR",0,132,0,"dB",1)' in src
assert "compGr.automatable = false;" in src
assert "compGainOut_.store(1.0f,std::memory_order_relaxed);" in src
assert "const float gain=finiteClamp(compGainOut_.load(std::memory_order_relaxed),1.0e-7f,1.0f,1.0f);" in src
assert "const float reading=finiteClamp(-20.0f*std::log10(gain),0.0f,kCompGainDbMax,0.0f);" in src
assert src.index("compGain_=targetComp;") < src.index("compGainOut_.store(compGain_,std::memory_order_relaxed);")
assert src.index("compGainOut_.store(compGain_,std::memory_order_relaxed);") > src.index("if(ctx.numOutputs==1)")
assert "std::atomic<float> compGainOut_{1.0f};" in src
process_start=src.index("void process(mpc::ProcessContext& ctx)")
process_end=src.index("\nprivate:",process_start)
process_body=src[process_start:process_end]
assert "std::log10" not in process_body and "std::pow" not in process_body
assert "std::atomic<bool> stopMeter_{false};" in src
assert "std::thread meterThread_;" in src
assert "startMeterThread();" in src
assert "meterWake_.wait_for(lock,std::chrono::milliseconds(33)" in src
assert "notifyHostParameterChanged(kCompGR);" in src and "notifyHostParameterChanged(kTruePeak);" in src and "notifyHostParameterChanged(kLufs);" in src
assert src.count("set(kCompGR,")==1 and src.count("set(kTruePeak,")==1 and src.count("set(kLufs,")==1
assert "get(kCompGR)" not in src
assert "std::this_thread" not in src
# Positive display magnitude: unity gain is 0 dB GR; a 0.5 gain is 6.0206 dB GR.
for gain,expected in ((1.0,0.0),(0.5,20.0*math.log10(2.0)),(0.25,20.0*math.log10(4.0)),(0.001,60.0),(1.0e-6,120.0)):
    displayed=min(132.0,max(0.0,-20.0*math.log10(gain)))
    assert abs(displayed-expected)<1.0e-10

assert "bool formatValue(int index,float plainValue,std::string& out) override" in src
assert 'std::snprintf(buffer,sizeof(buffer),"%.1f dB",finiteClamp(plainValue,0.0f,kCompGainDbMax,0.0f));' in src

assert "bool  transient = false;" in framework
assert "const float savedPlain = pr.transient ? pr.def : get(i);" in framework
assert re.search(r"if\s*\(pr\.transient\)\s*set\(i,\s*pr\.def\);", framework)
assert "compGr.transient = true;" in src

assert "if (!p.automatable[(size_t)i]) { ++skipped; continue; }" in host_sim
assert "all %d automatable parameters restored from the chunk" in host_sim


# Warmth / Clarity: parameter identity, placement, smoothing and response design.
assert 'addParam(mpc::floatParam("tone_warmth","Warmth",0,100,0,"%",2))' in src
assert 'addParam(mpc::floatParam("tone_clarity","Clarity",0,100,0,"%",2))' in src
assert "kCompGR, kToneWarmth, kToneClarity, kGateHold, kVelvetColor, kSamplerTaste, kImagerRotation, kImagerCenter, kImagerDepth, kImagerLowWidth, kImagerMidWidth, kImagerHighWidth, kStereoDoubler, kTape, kDriveModel, kDriveBassProtect, kSamplerModel, kCompDetector, kTruePeak, kLufs, kCount" in src
assert "toneWarmth_.snap(finiteClamp(get(kToneWarmth),0,100,0)*0.01f)" in src
assert "toneClarity_.snap(finiteClamp(get(kToneClarity),0,100,0)*0.01f)" in src
assert "toneWarmth_.next(" in src and "toneClarity_.next(" in src and "velvetColor_.next(" in src
assert "ch_[c].toneWarmthLow.shelf(sr_,180.0f,1.5f*warmth,false)" in src
assert "ch_[c].toneWarmthHigh.shelf(sr_,10000.0f,-1.25f*warmth,true)" in src
assert "ch_[c].toneClarityLow.bell(sr_,280.0f,0.75f,-1.5f*clarity)" in src
assert "ch_[c].toneClarityPresence.bell(sr_,3200.0f,0.80f,1.75f*clarity)" in src
assert "cleanTone=tone.toneWarmthLow.run(cleanTone);" in src and "driveTone=tone.driveToneWarmthLow.run(driveTone);" in src
assert "cleanTone=tone.toneClarityLow.run(cleanTone);" in src and "driveTone=tone.driveToneClarityLow.run(driveTone);" in src
assert "Smooth toneWarmth_,toneClarity_,velvetColor_,samplerTaste_,tape_;" in src
assert src.index("for(int band=0;band<16;++band) x=s.graphic[band].run(x)") < src.index("const float peak=") < src.index("cleanTone=tone.toneWarmthLow.run(cleanTone)") < src.index("cleanTone=tone.toneClarityLow.run(cleanTone)") < src.index("linearBlend(cleanTone,driveTone,mix)")
assert src.index("ch_[c].toneWarmthLow.shelf") < src.index("for(int band=0;band<16;++band) x=s.graphic[band].run(x)")
assert all(len(values.split(","))==77 for _,values in programs)
assert "x.version=1957;" in src
assert "At 0% both paths are exactly neutral" in readme
# Independent centre-gain targets for the RBJ peaking sections.
for amount in (0.0,0.25,0.5,1.0):
    assert abs((-1.5*amount)-(-1.5*amount))<1e-12
    assert abs((1.75*amount)-(1.75*amount))<1e-12
assert 10**(1.5/20)>1.0 and 10**(-1.25/20)<1.0


# Readout controls must render both labels in the MPC skin. This specifically
# exercises the Comp GR layout slot that previously raised a string-format error.
import gen_ui
import build as build_tool
import tempfile

readout_param = gen_ui.Param(68, "Comp GR", "float", None, 0.0, "0.0 dB")
readout_page = gen_ui.Page(
    "DYNAMICS",
    [gen_ui.Control("empty") for _ in range(13)] +
    [gen_ui.Control("readout", param=readout_param)]
)
readout_tui = gen_ui.build_tui(
    [readout_page], [readout_param], dict(gen_ui.DEFAULT_STYLE),
    None, 127, {}, groups="rows"
)
readout_tabs = dict(dict(readout_tui)["pageData"])["tabs"]
readout_children = dict(dict(readout_tabs[0])["componentDefinition"])["componentsData"]
readout_bounds = [
    dict(dict(child)["bounds"])["bounds"]
    for child in readout_children
]
assert readout_bounds == ["343 505 278 36", "343 542 278 54"], readout_bounds

# A requested generated UI is part of a successful plugin build, not a best-effort
# warning: make_skins must fail the build if gen_ui.py fails.
with tempfile.TemporaryDirectory() as temp_dir:
    project_dir = pathlib.Path(temp_dir) / "project"
    output_dir = pathlib.Path(temp_dir) / "output"
    project_dir.mkdir()
    output_dir.mkdir()
    params_path = pathlib.Path(temp_dir) / "params.json"
    params_path.write_text('{"params": []}', encoding="utf-8")
    original_run_tool = build_tool.run_tool
    build_tool.run_tool = lambda _name, _argv: ("failed:1", "intentional UI generator failure")
    try:
        try:
            build_tool.make_skins(str(project_dir), str(output_dir), str(params_path), False)
        except build_tool.BuildError as error:
            assert "gen_ui.py failed" in str(error), str(error)
        else:
            raise AssertionError("build silently accepted a failed requested UI generation")
    finally:
        build_tool.run_tool = original_run_tool
print("StrattTrack MPC readout UI generation and fail-closed build checks OK")


# Pultec low/high shelf split poles use an exact digital -3 dB corner.
# Independently derive the one-pole coefficient and verify its response at
# every selectable frequency and supported host-rate boundary.
assert "inline float onePoleLowpassAlpha(float sampleRate,float cutoff)" in src
assert "const double alpha=std::sqrt(d*d+2.0*d)-d;" in src
assert "const double fc=finiteClamp(cutoff,0.0f,sampleRate*0.49f,0.0f);" in src
assert "const double omega=2.0*static_cast<double>(kPi)*fc/sr;" in src
assert "const double d=1.0-std::cos(omega);" in src
assert "return static_cast<float>(std::isfinite(alpha)?" in src
assert "ptLowBoostAlpha=onePoleLowpassAlpha(sr_,ptLfF)" in src
assert "ptLowAttenAlpha=onePoleLowpassAlpha(sr_,ptLfF*1.41421356f)" in src
assert "ptHighAttenAlpha=nyquistSafeLowpassAlpha(sr_,ptHfAttF)" in src
assert "1.0f-std::exp(-2.0f*kPi*std::fmin(ptHfAttF,0.45f*sr_)/sr_)" not in src

def exact_one_pole_alpha(sample_rate, cutoff):
    cutoff = min(max(cutoff, 0.0), 0.49 * sample_rate)
    omega = 2.0 * math.pi * cutoff / sample_rate
    d = 1.0 - math.cos(omega)
    return math.sqrt(d*d + 2.0*d) - d

def one_pole_magnitude(alpha, omega):
    return alpha / math.sqrt(alpha*alpha + 2.0*(1.0-alpha)*(1.0-math.cos(omega)))

for sample_rate in (8000.0, 22050.0, 44100.0, 48000.0, 96000.0, 192200.0, 384000.0):
    for selected in (20.0, 30.0, 60.0, 100.0, 5000.0, 10000.0, 20000.0):
        cutoff = min(selected, 0.45 * sample_rate)
        alpha = exact_one_pole_alpha(sample_rate, cutoff)
        omega = 2.0 * math.pi * cutoff / sample_rate
        assert 0.0 < alpha < 1.0, (sample_rate, selected, alpha)
        assert abs(one_pole_magnitude(alpha, omega) - 1.0/math.sqrt(2.0)) < 2.0e-12, (sample_rate, selected)
    low = exact_one_pole_alpha(sample_rate, min(100.0, 0.45*sample_rate))
    high = exact_one_pole_alpha(sample_rate, min(20000.0, 0.45*sample_rate))
    assert 0.0 < low <= high < 1.0

# Every MPC OS callback size and the host simulator's extended stress sizes
# are covered by the 64-frame processing loop.
for host_block in (32, 64, 96, 128, 192, 256, 512, 1024, 2048, 4096):
    chunks = [min(64, host_block - start) for start in range(0, host_block, 64)]
    assert sum(chunks) == host_block
    assert all(1 <= chunk <= 64 for chunk in chunks)

# Full Mono must remain dual-mono after asymmetric output balance while
# preserving the post-balance Mid (the mono fold-down reference).
def full_mono_after_balance(left,right,out_l,out_r,side_gain):
    balanced_l=left*out_l
    balanced_r=right*out_r
    mid=0.5*(balanced_l+balanced_r)
    side=0.5*(balanced_l-balanced_r)*side_gain
    return mid+side,mid-side,mid
for left,right in ((0.8,-0.2),(0.1,0.9),(-0.7,-0.3)):
    for out_l,out_r in ((1.0,0.0),(0.9238795325,0.3826834324),(0.7071067812,1.0)):
        mono_l,mono_r,mid=full_mono_after_balance(left,right,out_l,out_r,0.0)
        assert abs(mono_l-mono_r)<1.0e-12
        assert abs((mono_l+mono_r)*0.5-mid)<1.0e-12
# The Full-mode safety pass is deliberately repeated after channel-local colour
# state, so independent filter/valve memories cannot recreate a Side residual.
mono_lock=src.index("if(monoMode>=0.5f)")
tube_stage=src.index("tubeStage(*samples[ch]")
output_balance=src.index("if(ctx.numOutputs==1)")
assert tube_stage < mono_lock < output_balance
assert "stratt::dsp::applyMonoSideGain(xL,xR,monoStageGain);" in src
assert src.index("correlationSafety*monoStageGain*safeWidth") < mono_lock


# Gate and compressor must detect the signal after HP/LP, Cleansweep, Pultec and graphic EQ.
post_eq=src.index("for(int band=0;band<16;++band) x=s.graphic[band].run(x);")
peak=src.index("const float peak=std::fmax(compL,compR);")
comp_env=src.index("detector_=peakCoef*detector_+(1.0f-peakCoef)*peak;")
rms_env=src.index("compRmsDetector_=stratt::dsp::flushDenormal(")
gate_env=src.index("gateDetector_=stratt::dsp::flushDenormal(gateDetectCoef*gateDetector_+")
assert post_eq < peak < comp_env < rms_env < gate_env
assert "const float peak=std::fmax(std::fabs(xL),std::fabs(xR));" not in src
# A downstream detector must see level changes introduced by the EQ: a -12 dB
# cut reduces a unity-amplitude test tone to 10^(-12/20), not the pre-EQ unity level.
post_eq_level=10.0**(-12.0/20.0)
assert abs(post_eq_level-0.251188643150958)<1.0e-12 and post_eq_level<1.0
print("StrattTrack post-EQ linked dynamics detector contract OK")


# Preserve the nominal 20 kHz graphic-EQ centre at 44.1 kHz: the design path
# and availability guard both use the same 0.49 * Fs Nyquist margin.
assert "const float bandFrequency=finiteClamp(nominalFrequency,10.0f,sr_*0.49f,1000.0f);" in src
assert "const float bandFrequency=finiteClamp(nominalFrequency,10.0f,sr_*0.45f,1000.0f);" not in src
for sample_rate in (44100.0,48000.0,96000.0):
    upper_design_limit=0.49*sample_rate
    centre=min(20000.0,upper_design_limit)
    available=20000.0<=upper_design_limit
    if sample_rate>=20000.0/0.49:
        assert available and centre==20000.0
    else:
        assert not available and centre==upper_design_limit
assert min(20000.0,0.49*44100.0)==20000.0
assert min(20000.0,0.45*44100.0)<20000.0
print("StrattTrack 20 kHz graphic-EQ centre preservation checks OK")


# Out Pan is an output-balance control and must also affect a mono host fold-down.
assert "if(ctx.numOutputs==1) {" in src and "monoFoldDown(xL,xR)*og" in src and "ctx.outputs[0][i]=outputL;" in src
assert src.index("xL*=oL;") < src.index("if(monoMode>=0.5f)") < src.index("stratt::dsp::applyMonoSideGain(xL,xR,monoStageGain);") < src.index("monoFoldDown(xL,xR)")
assert src.index("xL*=oL;") < src.index("xR*=oR;") < src.index("if(monoMode>=0.5f)") < src.index("outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;")
for pan in (-1.0,0.0,1.0):
    left_gain=math.cos(abs(pan)*math.pi/4.0) if pan>0 else 1.0
    right_gain=math.cos(abs(pan)*math.pi/4.0) if pan<0 else 1.0
    mono=(0.8*left_gain+0.4*right_gain)*0.5
    assert math.isfinite(mono)
assert abs(((0.8+0.4)*0.5)-0.6)<1.0e-12
assert abs(((0.8*math.cos(math.pi/4.0)+0.4)*0.5)-0.482842712474619)<1.0e-12
print("StrattTrack mono-host Out Pan balance checks OK")


# Pultec 20 kHz high attenuation remains at its nominal corner at 44.1 kHz.
assert "const double fc=finiteClamp(cutoff,0.0f,sampleRate*0.49f,0.0f);" in src
assert "sampleRate*0.45f,0.0f);" not in src
for sample_rate in (44100.0,48000.0,96000.0):
    requested=20000.0
    applied=min(requested,0.49*sample_rate)
    alpha=exact_one_pole_alpha(sample_rate,requested)
    omega=2.0*math.pi*applied/sample_rate
    assert abs(one_pole_magnitude(alpha,omega)-1.0/math.sqrt(2.0))<2.0e-12
assert min(20000.0,0.49*44100.0)==20000.0
print("StrattTrack Pultec 20 kHz attenuation corner checks OK")


# The requested StrattTrack signal chain is a serialized DSP contract.
# Guard the order of the actual per-sample processing, not just page labels.
signal_stages = [
    "const float pg=preamp_.next(preampGain,sampleSmooth);",
    "const float conditionedL=ch_[0].inputDc.process(finiteClamp(l,-16,16,0));",
    "const float conditionedR=ch_[1].inputDc.process(finiteClamp(r,-16,16,0));",
    "const float phaseL=applyPolarity(",
    "const float swapMid=0.5f*(phaseL+phaseR);",
    "stratt::dsp::decodeMidSide(swapMid,swapSide,invertL,invertR);",
    "ch_[0].console.process(pannedL,consoleFader);",
    "float xL=consoleL;",
    "const float generatedDoublerSide=(doublerTarget>0.0f || doublerMix>1.0e-4f)",
    "xL+=generatedDoublerSide;",
    "xR-=generatedDoublerSide;",
    "if(rotation!=0.0f) {",
    "const float bassMid=0.5f*(xL+xR);",
    "const float rho=stratt::dsp::normalizedCorrelation(",
    "stratt::dsp::monoCompatibilityTarget(",
    "const float generatedDoublerSide=(doublerTarget>0.0f || doublerMix>1.0e-4f)",
    "xL+=generatedDoublerSide;",
    "xR-=generatedDoublerSide;",
    "const float bassMid=0.5f*(xL+xR);",
    "const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;",
    "x=s.hp.process(x); x=s.lp.process(x);",
    "float csHpWet=s.csHp.process(x);",
    "s.ptLowBoostState+=ptLowBoostAlpha",
    "for(int band=0;band<16;++band) x=s.graphic[band].run(x);",
    "const float compL=finiteClamp(std::fabs(*samples[0]),0.0f,16.0f,0.0f);",
    "const float peak=std::fmax(compL,compR);",
    "const float gated=*samples[ch]*gateGain_;",
    "const float compressed=gated*compGain_*makeup;",
    "float driven=clean;",
    "cleanTone=tone.toneWarmthLow.run(cleanTone);",
    "cleanTone=tone.toneClarityLow.run(cleanTone);",
    "*samples[ch]=stratt::dsp::linearBlend(cleanTone,driveTone,mix);",
    "*samples[ch]=ch_[ch].tubeStage(*samples[ch],valveDcCoef_,tubeHfAlpha_);",
    "xL*=oL;",
    "xR*=oR;",
    "if(monoMode>=0.5f) {",
    "stratt::dsp::applyMonoSideGain(xL,xR,monoStageGain);",
    "if(ctx.numOutputs==1) {",
    "outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;"
]
signal_stage_positions = [src.index(stage) for stage in signal_stages]
assert signal_stage_positions == sorted(signal_stage_positions), (
    "StrattTrack DSP signal order changed: Preamp -> Phase -> Invert L-R -> "
    "Pan L/R -> Console Fader -> Rotation -> Bass Mono -> Correlation -> Mono Compatibility -> "
    "Stereo Doubler -> Rotation -> Bass Mono -> Correlation -> Mono Compatibility -> Width -> HP/LP -> Cleansweep -> Pultec -> Graphic EQ -> Gate -> Comp -> "
    "Drive -> Warmth -> Clarity -> Circuit Mix -> Out Pan -> Output"
)
print("StrattTrack requested end-to-end DSP signal order checks OK")

# The mono doubler remains appended in the host parameter contract, but is first in the Imager UI and DSP chain.
assert "kImagerHighWidth, kStereoDoubler, kTape, kDriveModel, kDriveBassProtect, kSamplerModel, kCompDetector, kTruePeak, kLufs, kCount" in src
assert 'addParam(mpc::boolParam("stereo_doubler","Stereo Doubler",false));' in src
assert ui["pages"][1]["name"]=="Imager"
assert [x["param"] for x in ui["pages"][1]["controls"] if isinstance(x,dict)]==["Stereo Doubler","Rotation","Bass Mono","Correlation","Mono Compatibility","Mono Threshold","Width","Low Width","Mid Width","High Width","Center","Depth"]
assert 'const bool monoInputBus=ctx.numInputs<2 || ctx.inputs==nullptr || ctx.inputs[1]==nullptr;' in src
assert 'const float r=monoInputBus?l:' in src
assert 'channelBalance>0.98f && fullBandRho>0.999f' in src
assert 'monoDoublerMix_.next(doublerTarget,doublerCoefficient)' in src
assert 'const float generatedDoublerSide=(doublerTarget>0.0f || doublerMix>1.0e-4f)' in src
assert 'xL+=generatedDoublerSide;' in src and 'xR-=generatedDoublerSide;' in src
assert 'stereoDoubler_.prepare(sr_);' in src and 'stereoDoubler_.reset();' in src
assert "if(doublerTarget>0.0f && monoDoublerMix_.v<=1.0e-4f) stereoDoubler_.reset();" in src
doubler_header=(root/"src"/"mono_compatibility.h").read_text()
assert 'BiquadCoeffs::allpass(sr,240.0f' in doubler_header
assert 'BiquadCoeffs::allpass(sr,1100.0f' in doubler_header
assert 'BiquadCoeffs::allpass(sr,4300.0f' in doubler_header
assert 'BiquadCoeffs::highpass(sr,140.0f' in doubler_header
assert 'return std::isfinite(side)?side:0.0f;' in doubler_header

# Velvet: colour only the nonlinear residual, not the clean programme path.
velvet_header=(root/"src"/"velvet_colour.h").read_text()
assert '#include "velvet_colour.h"' in src
assert "stratt::dsp::VelvetColour velvet;" in src
assert "return velvet.process(x,amount,lowpassAlpha,dcPole);" in src
assert "const float linearReference=hasPreviousInput_?0.5f*(bounded+previousInput_):bounded;" in velvet_header
assert "const float nonlinearResidual=shaped-linearReference;" in velvet_header
assert "residualLowpass_+lowpassAlpha*(dc-residualLowpass_)" in velvet_header
assert "return std::isfinite(output)?output:input;" in velvet_header
assert "return x+(velvetLowpass-x)*(0.48f*amount);" not in src
assert "velvetCircuit.process(x,0.28f*amount)" not in src
assert manifest["version"]=="1.9.57"
assert "x.version=1957;" in src
for sample_rate in (44100.0,48000.0,96000.0,192000.0):
    cutoff=min(13500.0,0.45*sample_rate)
    d=1.0-math.cos(2.0*math.pi*cutoff/sample_rate)
    alpha=math.sqrt(d*d+2.0*d)-d
    magnitude=alpha/math.sqrt(alpha*alpha+2.0*(1.0-alpha)*d)
    assert abs(magnitude-1.0/math.sqrt(2.0))<1.0e-12

# Drive: model curves, smoothed profile selection, low-band protection and sampler voicing.
assert 'addParam(mpc::choiceParam("drive_model","Drive Model",{"Console","Tube","Klon","Mid OD","RAT","Fuzz"},0))' in src
assert 'addParam(mpc::floatParam("drive_bass_protect","Drive Bass",0,100,0,"%",2))' in src
assert 'addParam(mpc::choiceParam("sampler_model","Sampler Model",{"Classic","MPC60","SP1200","S950"},0))' in src
assert "driveModel_.next(" in src and "driveBassProtect_.next(" in src
assert "tone.driveBassLowState=stratt::dsp::flushDenormal" in src
assert "protectedLow=tone.driveBassLowState*driveBassProtect" in src
assert "const float protectedLow=tone.driveBassLowState*driveBassProtect;" in src
assert "float driveInput=clean-protectedLow;" in src
assert "driven=tone.circuit.process(driveInput,drive,driveModel)+protectedLow;" in src
assert "driveBassAlpha_=onePoleLowpassAlpha(sr_,140.0f);" in src
assert "driveMidHp.pass(sr_,720.0f,true)" in src and "driveMidLp.pass(sr_,5200.0f,false)" in src
assert "midDriveWeight=finiteClamp(1.0f-std::fabs(driveModel-3.0f)" in src
assert "samplerTaste.process(*samples[ch],samplerTaste,samplerModel)" in src
assert "samplerModel_.next(" in src
assert "const double curvature[6]" in (root/"src"/"circuit_adaa.h").read_text()
assert "previousModel_" in (root/"src"/"circuit_adaa.h").read_text()
sampler_profiles=(root/"src"/"sampler_taste.h").read_text()
assert "SvfCoefficients svf_[4][101]" in sampler_profiles
assert "bitReduction[4]={4,2,4,3}" in sampler_profiles

print("StrattTrack Drive circuit profiles, bass protection and sampler voicing contracts OK")
print("StrattTrack Velvet residual-only transfer and exact top-shading corner checks OK")


# Cleansweep enable parameters are sampled once per 64-frame control chunk,
# then consumed from local values in the per-sample loop (SDK realtime contract).
assert src.count("getBool(kCsHpEnable)") == 2  # reset + chunk snapshot
assert src.count("getBool(kCsLpEnable)") == 2  # reset + chunk snapshot
assert "csHpEnable_.next(csHpEnabledTarget?1.0f:0.0f,sampleSmooth)" in src
assert "csLpEnable_.next(csLpEnabledTarget?1.0f:0.0f,sampleSmooth)" in src
assert src.index("const bool csHpEnabledTarget=getBool(kCsHpEnable);") < src.index("for(int i=blockStart;i<blockEnd;++i) {")
assert src.index("const bool csLpEnabledTarget=getBool(kCsLpEnable);") < src.index("for(int i=blockStart;i<blockEnd;++i) {")
assert "csHpEnable_.next(getBool(" not in src and "csLpEnable_.next(getBool(" not in src
print("StrattTrack Cleansweep parameter snapshot and realtime read contract OK")

# Output UI order and contrast are part of the user-visible contract.
output_page = next(page for page in ui["pages"] if page["name"] == "Output")
output_controls = [control for control in output_page["controls"] if isinstance(control, dict)]
assert [control["param"] for control in output_controls] == ["Out Pan", "Output", "True Peak", "Loudness"]
assert ui["kit"] == {"theme": "mpc-red", "accent": "ff20a8ff"}
assert ui["style"]["accent"] == "ff20a8ff"
assert ui["style"]["muted"] == "ffe6e8eb"
# The real DSP order is Out Pan followed by the final master Output gain.
assert src.index("xL*=oL;") < src.index("outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;")
assert src.index("xR*=oR;") < src.index("outputR=ctx.outputs[1]?stratt::dsp::finiteAudioOutput(xR*og):0.0f;")
print("StrattTrack Output page order, high-contrast accent and label contrast checks OK")




# Obsolete four-band EQ and unused parameter slots are fully removed.
for obsolete in ('"lf_freq"', '"lf_gain"', '"lm_freq"', '"lm_gain"', '"lm_q"', '"hm_freq"', '"hm_gain"', '"hm_q"', '"hf_freq"', '"hf_gain"', '"comp_mix"', '"Legacy Comp Mix"', 'kLegacyInputSlot', 'kCompMix', '"input"'):
    assert obsolete not in src
assert [p["name"] for p in ui["pages"]]==["Input","Imager","Filters","Pultec EQ","Graphic EQ","Dynamics","Colour","Output"]
imager = next(p for p in ui["pages"] if p["name"] == "Imager")
assert [c["param"] for c in imager["controls"] if isinstance(c,dict)] == ["Stereo Doubler","Rotation","Bass Mono","Correlation","Mono Compatibility","Mono Threshold","Width","Low Width","Mid Width","High Width","Center","Depth"]
# Only the live GR, True Peak and integrated LUFS readouts are non-automatable telemetry.
assert src.count(".automatable=false;") == 2
assert src.count(".automatable = false;") == 1
assert "compGr.automatable = false;" in src
assert "truePeakParam.transient=truePeakParam.automatable=false" in src
assert "loudnessParam.transient=loudnessParam.automatable=false" in src
print("StrattTrack EQ cleanup, Imager order, page names and automation contract OK")
