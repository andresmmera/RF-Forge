#include "blocks/ScopeBlock.h"

namespace rf {

ScopeBlock::ScopeBlock(int id) : Block(id) {
    addParameter(Parameter::choice("display", "Display (window)",
                                   {"Spectrum 1", "Spectrum 2", "Spectrum 3", "Spectrum 4", "Spectrum 5", "Spectrum 6"}, "Spectrum 1"));
    addParameter(Parameter::choice("visible", "Show trace", {"Yes", "No"}, "Yes"));

    QStringList presets = {"Off"};
    presets += ChannelPresets::names();
    presets << "Custom";
    addParameter(Parameter::choice("channelPreset", "Channel / ACLR", presets, "Off"));
    addParameter(Parameter::choice("channelReference", "Channel position is", {"Offset from window centre", "Absolute frequency"}, "Offset from window centre"));
    addParameter(Parameter::number("channelOffsetMHz", "Channel position (offset or frequency)", "MHz", 0.0, -100000.0, 100000.0, 4));
    addParameter(Parameter::number("adjCount", "Adjacent channels per side", "", 1, 1, 3, 0));
    addParameter(Parameter::choice("evm", "EVM and constellation", {"Off", "On"}, "Off"));
    // Custom plan only:
    addParameter(Parameter::number("channelBwMHz", "Channel bandwidth", "MHz", 18.0, 0.001, 5000.0, 4));
    addParameter(Parameter::number("adjSpacingMHz", "Adjacent channel spacing", "MHz", 20.0, 0.001, 5000.0, 4));
    addParameter(Parameter::number("adjBwMHz", "Adjacent channel bandwidth", "MHz", 18.0, 0.001, 5000.0, 4));
}

bool ScopeBlock::isParameterVisible(const QString& key) const {
    if (key == "display" || key == "visible" || key == "channelPreset") return true;
    const QString preset = text("channelPreset");
    if (preset == "Off") return false;
    if (key == "channelReference" || key == "channelOffsetMHz" || key == "adjCount") return true;
    if (key == "evm") return hasOfdmPreset();
    return preset == "Custom";  // the remaining keys define a custom plan
}

QString ScopeBlock::summary() const {
    const QString preset = text("channelPreset");
    const QString line2 = (preset == "Off") ? QString(isShown() ? "(trace shown)" : "(trace hidden)")
                                            : (measuresEvm() ? "ACLR, EVM: " : "ACLR: ") + preset;
    return text("display") + "\n" + line2;
}

ChannelPlan ScopeBlock::channelPlan() const {
    const QString preset = text("channelPreset");
    ChannelPlan plan;
    if (preset == "Off") return plan;
    if (preset == "Custom") {
        plan.bandwidthHz = number("channelBwMHz") * 1e6;
        plan.spacingHz = number("adjSpacingMHz") * 1e6;
        plan.adjacentBandwidthHz = number("adjBwMHz") * 1e6;
    } else {
        plan = ChannelPresets::byName(preset);
    }
    plan.enabled = true;
    plan.absolutePosition = text("channelReference") == "Absolute frequency";
    plan.offsetHz = number("channelOffsetMHz") * 1e6;
    plan.adjacentCount = static_cast<int>(number("adjCount"));
    return plan;
}

Signal ScopeBlock::process(const Signal* input, QStringList&) const { return *input; }

}  // namespace rf
