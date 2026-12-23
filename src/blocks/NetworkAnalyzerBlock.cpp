#include "blocks/NetworkAnalyzerBlock.h"

namespace rf {

NetworkAnalyzerBlock::NetworkAnalyzerBlock(int id) : Block(id) {
    addParameter(Parameter::choice("display", "Display (window)", {"Network 1", "Network 2", "Network 3", "Network 4"}, "Network 1"));
    addParameter(Parameter::number("startMHz", "Start frequency", "MHz", 2000.0, 0.001, 100000.0, 3));
    addParameter(Parameter::number("stopMHz", "Stop frequency", "MHz", 2300.0, 0.001, 100000.0, 3));
    addParameter(Parameter::number("points", "Sweep points", "", 401, 2, 20001, 0));
}

QString NetworkAnalyzerBlock::summary() const {
    return QString("%1 - %2 MHz\n%3 points")
        .arg(number("startMHz"), 0, 'f', 1)
        .arg(number("stopMHz"), 0, 'f', 1)
        .arg(static_cast<int>(number("points")));
}

/// Transparent if a time-domain signal ever reaches it.
Signal NetworkAnalyzerBlock::process(const Signal* input, QStringList&) const { return *input; }

}  // namespace rf
