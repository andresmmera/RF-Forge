#include "blocks/InterceptMeterBlock.h"

namespace rf {

InterceptMeterBlock::InterceptMeterBlock(int id) : Block(id) {
    addParameter(Parameter::choice("display", "Display (window)", {"Intercept 1", "Intercept 2", "Intercept 3", "Intercept 4"}, "Intercept 1"));
    addParameter(Parameter::number("inputPowerDbm", "Input power per tone", "dBm", -30.0, -150.0, 60.0));
    addParameter(Parameter::number("centerMHz", "Center frequency", "MHz", 2140.0, 0.001, 100000.0));
    addParameter(Parameter::number("toneSpacingMHz", "Tone spacing", "MHz", 1.0, 0.0001, 1000.0, 4));
}

QString InterceptMeterBlock::summary() const {
    return QString("%1 MHz, %2 dBm/tone\n%3")
        .arg(number("centerMHz"), 0, 'g', 8)
        .arg(number("inputPowerDbm"), 0, 'f', 1)
        .arg(reading_.isEmpty() ? "Press F6 to measure\n" : reading_);
}

/// Transparent if a time-domain signal ever reaches it.
Signal InterceptMeterBlock::process(const Signal* input, QStringList&) const { return *input; }

}  // namespace rf
