#include "blocks/NoiseFigureAnalyzerBlock.h"

namespace rf {

NoiseFigureAnalyzerBlock::NoiseFigureAnalyzerBlock(int id) : Block(id) {
    addParameter(Parameter::choice("display", "Display (window)", {"Noise 1", "Noise 2", "Noise 3", "Noise 4"}, "Noise 1"));
    addParameter(Parameter::number("startMHz", "Start frequency", "MHz", 2100.0, 0.001, 100000.0, 3));
    addParameter(Parameter::number("stopMHz", "Stop frequency", "MHz", 2180.0, 0.001, 100000.0, 3));
    addParameter(Parameter::number("points", "Sweep points", "", 201, 2, 20001, 0));
}

QString NoiseFigureAnalyzerBlock::summary() const {
    return QString("%1 - %2 MHz\n%3 points")
        .arg(number("startMHz"), 0, 'f', 1)
        .arg(number("stopMHz"), 0, 'f', 1)
        .arg(static_cast<int>(number("points")));
}

/// Transparent if a time-domain signal ever reaches it.
Signal NoiseFigureAnalyzerBlock::process(const Signal* input, QStringList&) const { return *input; }

}  // namespace rf
