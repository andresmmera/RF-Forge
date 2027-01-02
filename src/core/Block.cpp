#include "core/Block.h"

#include <cmath>
#include <stdexcept>

#include <QDir>
#include <QFileInfo>

#include "dsp/FrequencyResponse.h"
#include "dsp/Noise.h"

namespace rf {

namespace {
const char* const kFileSource = "Touchstone file";
}

// ---- Ports ----------------------------------------------------------------------

QString Block::inputName(int index) const {
    return inputCount() == 1 ? QString("In") : QString("In %1").arg(index + 1);
}
QString Block::outputName(int index) const {
    return outputCount() == 1 ? QString("Out") : QString("Out %1").arg(index + 1);
}

// ---- Parameters -----------------------------------------------------------------

bool Block::setParameter(const QString& key, const QVariant& value) {
    for (Parameter& p : parameters_) {
        if (p.key == key) {
            p.value = value;
            return true;
        }
    }
    return false;
}

void Block::setChoices(const QString& key, const QStringList& choices) {
    for (Parameter& p : parameters_) {
        if (p.key == key) p.choices = choices;
    }
}

const Parameter& Block::require(const QString& key) const {
    for (const Parameter& p : parameters_) {
        if (p.key == key) return p;
    }
    throw std::logic_error("Unknown block parameter: " + key.toStdString());
}

bool Block::hasParameter(const QString& key) const {
    for (const Parameter& p : parameters_) {
        if (p.key == key) return true;
    }
    return false;
}

double Block::number(const QString& key) const { return require(key).value.toDouble(); }
QString Block::text(const QString& key) const { return require(key).value.toString(); }

bool Block::shouldShowParameter(const QString& key) const {
    if (key == "sparamFile" && hasParameter("sparamSource")) return text("sparamSource") == kFileSource;
    return isParameterVisible(key);
}

void Block::enableSParameterFile() {
    if (hasParameter("sparamSource")) return;
    addParameter(Parameter::choice("sparamSource", "S-parameters", {"Built-in model", kFileSource}, "Built-in model"));
    addParameter(Parameter::filePath("sparamFile", "Touchstone file (.sNp)", QString(),
                                     "Touchstone (*.s1p *.s2p *.s3p *.s4p *.s5p *.s6p *.snp);;All files (*)"));
}

bool Block::usesSParameterFile() const {
    return hasParameter("sparamSource") && text("sparamSource") == kFileSource && !text("sparamFile").isEmpty();
}

namespace {
QString& dataDirectory() {
    static QString dir;
    return dir;
}
}  // namespace

void Block::setDataDirectory(const QString& directory) { dataDirectory() = directory; }

const Touchstone& Block::touchstone() const {
    QString path = text("sparamFile");
    if (QFileInfo(path).isRelative() && !dataDirectory().isEmpty()) path = QDir(dataDirectory()).filePath(path);
    if (!touchstone_ || path != touchstonePath_) {
        touchstone_ = std::make_shared<const Touchstone>(Touchstone::load(path));  // may throw
        touchstonePath_ = path;
    }
    return *touchstone_;
}

// ---- Small signal -----------------------------------------------------------------

TwoPort Block::modelTwoPort(double) const {
    throw std::logic_error(typeName().toStdString() + " has no S-parameter model");
}

TwoPort Block::modelTwoPortBetween(double freqHz, int, int) const { return modelTwoPort(freqHz); }

TwoPort Block::twoPortBetween(double freqHz, int inputPort, int outputPort) const {
    if (usesSParameterFile()) return touchstone().twoPortAt(freqHz);
    return modelTwoPortBetween(freqHz, inputPort, outputPort);
}

double Block::measuredNoiseFigureDb(double freqHz, int inputPort, int outputPort) const {
    if (!isPassive()) return noiseFigureDb(freqHz);
    return std::max(0.0, -20.0 * std::log10(std::max(std::abs(twoPortBetween(freqHz, inputPort, outputPort).s21), 1e-15)));
}

StageSpec Block::stageSpec(double centerFreqHz) const {
    StageSpec spec;
    const double s21 = std::abs(twoPortBetween(centerFreqHz, 0, 0).s21);
    spec.gainDb = 20.0 * std::log10(std::max(s21, 1e-12));
    spec.noiseFigureDb = noiseFigureDb(centerFreqHz);
    return spec;
}

Signal Block::shapeByFile(const Signal& input, double* gainDbAtReference) const {
    const Touchstone& t = touchstone();
    // Real passband signals have no single centre frequency: use fs/4 (mid-band).
    const double reference = input.isReal ? input.sampleRateHz / 4.0 : input.centerFreqHz;
    const double g0 = std::max(std::abs(t.twoPortAt(reference).s21), 1e-12);
    *gainDbAtReference = 20.0 * std::log10(g0);
    return applyAmplitudeResponse(input, [&](double f) { return std::abs(t.twoPortAt(f).s21) / g0; });
}

void Block::addPassiveNoise(Signal& output, const Signal& input, double transmission, unsigned salt) const {
    if (!input.noiseEnabled || transmission >= 1.0) return;
    addThermalNoise(output, kT0 * (1.0 - transmission), 7919u * static_cast<unsigned>(id()) + salt);
}

// ---- Execution ----------------------------------------------------------------------

Signal Block::process(const Signal*, QStringList&) const {
    throw std::logic_error(typeName().toStdString() + " must implement process() or processPorts()");
}

std::vector<Signal> Block::processPorts(const std::vector<const Signal*>& inputs, QStringList& log) const {
    return {process(inputs.empty() ? nullptr : inputs.front(), log)};
}

std::vector<Signal> Block::run(const std::vector<const Signal*>& inputs, QStringList& log) const {
    const Signal* first = inputs.empty() ? nullptr : inputs.front();
    const bool singlePath = inputs.size() == 1 && outputCount() == 1 && first;

    // 1. The block's own thermal noise, referred to its input (noise figure model).
    Signal noisy;
    if (singlePath && first->noiseEnabled) {
        const double reference = first->isReal ? first->sampleRateHz / 4.0 : first->centerFreqHz;
        const double factor = dbToPowerRatio(injectedNoiseFigureDb(reference));
        if (factor > 1.000001) {
            noisy = *first;
            addThermalNoise(noisy, kT0 * (factor - 1.0), 7919u * static_cast<unsigned>(id()) + 17u);
            first = &noisy;
        }
    }

    // 2. A Touchstone file replaces the model of purely linear blocks.
    if (usesSParameterFile() && !handlesSParameterFile()) {
        if (singlePath) {
            const Touchstone& t = touchstone();
            Signal out = applyComplexResponse(*first, [&](double f) { return t.twoPortAt(f).s21; });
            out.noiseEnabled = first->noiseEnabled;
            out.phaseNoiseEnabled = first->phaseNoiseEnabled;
            return {out};
        }
        log << "note: the S-parameter file is used by the network analyzer only (multi-port block)";
    }

    // 3. The block's behaviour.
    std::vector<const Signal*> args = inputs;
    if (singlePath) args[0] = first;
    std::vector<Signal> outputs = processPorts(args, log);

    bool noiseFlag = false, phaseNoiseFlag = true;
    for (const Signal* in : inputs) {
        noiseFlag = noiseFlag || (in && in->noiseEnabled);
        phaseNoiseFlag = phaseNoiseFlag && (!in || in->phaseNoiseEnabled);
    }
    if (!inputs.empty()) {
        for (Signal& s : outputs) {
            s.noiseEnabled = noiseFlag;
            s.phaseNoiseEnabled = phaseNoiseFlag;
        }
    }
    return outputs;
}

}  // namespace rf
