#include "core/NoiseAnalysis.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/NetworkAnalysis.h"
#include "core/Units.h"
#include "dsp/Noise.h"

namespace rf {
namespace {

/// What the noise figure of the path leaves out.
void addNotes(const DevicePath& path, double freqHz, const QString& prefix, QStringList& log) {
    for (const DevicePath::Hop& h : path.hops) {
        const QString name = prefix + h.block->name();
        switch (h.block->kind()) {
            case Block::Kind::Adc:
                if (h.block->number("samplingRateMHz") <= 0.0) log << name + ": set its sampling rate to include the quantization noise";
                break;
            case Block::Kind::Antenna: log << name + ": the noise that the antenna receives is not included"; break;
            case Block::Kind::Cell:
                if (h.block->isPassive() && std::abs(h.block->twoPortBetween(freqHz, h.inPort, h.outPort).s21) > 1.0) {
                    log << name + ": the cell has gain but no noise figure, so it counts as noiseless; set it in its Nonlinear Parameters block";
                }
                break;
            default: break;
        }
        freqHz = h.block->translatedFrequency(freqHz);
    }
}

}  // namespace

double noiseTemperatureK(double noiseFigureDb) { return kReferenceTemperatureK * (dbToPowerRatio(noiseFigureDb) - 1.0); }

NoiseAnalysisResult runNoiseAnalysis(const Circuit& circuit) {
    NoiseAnalysisResult result;
    for (const auto& analyzer : circuit.blocks()) {
        if (analyzer->kind() != Block::Kind::NoiseAnalyzer) continue;
        try {
            const DevicePath path = findDevicePath(circuit, analyzer->id());
            result.log << analyzer->name() + ": DUT = " + path.description();
            const double start = analyzer->number("startMHz") * 1e6, stop = analyzer->number("stopMHz") * 1e6;
            const int points = static_cast<int>(analyzer->number("points"));
            if (stop <= start) throw std::runtime_error("stop frequency must be above start frequency");

            NoiseSweep sweep;
            sweep.analyzerId = analyzer->id();
            sweep.analyzerName = analyzer->name();
            for (int i = 0; i < points; ++i) {
                const double f0 = start + (stop - start) * i / (points - 1);
                double f = f0;  // frequency at the input of the current block
                double gain = 1.0, noiseGain = 1.0, factor = 1.0;
                for (const DevicePath::Hop& h : path.hops) {
                    const double g = std::max(std::norm(h.block->twoPortBetween(f, h.inPort, h.outPort).s21), 1e-30);
                    factor += (dbToPowerRatio(h.block->measuredNoiseFigureDb(f, h.inPort, h.outPort)) - 1.0) / noiseGain;
                    gain *= g;
                    noiseGain *= g * dbToPowerRatio(h.block->stageSpec(f).noiseFoldingDb);
                    f = h.block->translatedFrequency(f);
                }
                sweep.freqHz.push_back(f0);
                sweep.noiseFigureDb.push_back(10.0 * std::log10(factor));
                sweep.gainDb.push_back(10.0 * std::log10(gain));
            }
            const std::size_t middle = sweep.freqHz.size() / 2;
            result.log << QString("%1: noise figure %2 dB, gain %3 dB at %4 MHz")
                              .arg(analyzer->name())
                              .arg(sweep.noiseFigureDb[middle], 0, 'f', 2)
                              .arg(sweep.gainDb[middle], 0, 'f', 2)
                              .arg(sweep.freqHz[middle] / 1e6, 0, 'f', 3);
            addNotes(path, sweep.freqHz[middle], analyzer->name() + ": note: ", result.log);
            result.sweeps.push_back(std::move(sweep));
        } catch (const std::exception& e) {
            result.log << analyzer->name() + ": ERROR - " + QString::fromUtf8(e.what());
        }
    }
    return result;
}

}  // namespace rf
