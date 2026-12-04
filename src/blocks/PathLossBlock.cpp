#include "blocks/PathLossBlock.h"

#include "dsp/FrequencyResponse.h"

namespace rf {
namespace {

const char* const kFree = "Free space (Friis)";
const char* const kTwoRay = "Two-ray ground";
const char* const kLogDist = "Log-distance";
const char* const kHata = "Okumura-Hata";
const char* const kCost = "COST 231-Hata";
const char* const kUma = "3GPP 38.901 UMa";
const char* const kUmi = "3GPP 38.901 UMi street canyon";
const char* const kInh = "3GPP 38.901 InH office";

constexpr double kC = 299792458.0;

double sq(double x) { return x * x; }
double log10d(double x) { return std::log10(std::max(x, 1e-12)); }

/// Free-space path loss, d in metres, f in Hz.
double fspl(double d, double f) { return 20.0 * log10d(4.0 * kPi * std::max(d, 1e-3) * f / kC); }

}  // namespace

PathLossBlock::PathLossBlock(int id) : Block(id) {
    addParameter(Parameter::choice("model", "Propagation model",
                                   {kFree, kTwoRay, kLogDist, kHata, kCost, kUma, kUmi, kInh}, kFree));
    addParameter(Parameter::number("distanceM", "Distance", "m", 100.0, 1.0, 1e9, 1));
    addParameter(Parameter::number("txHeightM", "Base station / Tx height", "m", 25.0, 0.5, 5000.0, 1));
    addParameter(Parameter::number("rxHeightM", "Terminal / Rx height", "m", 1.5, 0.5, 5000.0, 1));
    addParameter(Parameter::choice("environment", "Environment",
                                   {"Urban small/medium", "Urban large/metropolitan", "Suburban", "Open"},
                                   "Urban small/medium"));
    addParameter(Parameter::choice("los", "Link condition", {"LOS", "NLOS"}, "NLOS"));
    addParameter(Parameter::number("exponent", "Path-loss exponent n", "", 3.0, 1.0, 8.0, 2));
    addParameter(Parameter::number("referenceDistanceM", "Reference distance d0", "m", 1.0, 0.1, 1000.0, 1));
    addParameter(Parameter::number("extraLossDb", "Extra loss (rain, foliage, body, margin)", "dB", 0.0, 0.0, 200.0));
}

bool PathLossBlock::isParameterVisible(const QString& key) const {
    const QString m = text("model");
    if (key == "model" || key == "distanceM" || key == "extraLossDb") return true;
    if (key == "txHeightM" || key == "rxHeightM") return m != kFree && m != kLogDist;
    if (key == "environment") return m == kHata || m == kCost;
    if (key == "los") return m == kUma || m == kUmi || m == kInh;
    if (key == "exponent" || key == "referenceDistanceM") return m == kLogDist;
    return true;
}

double PathLossBlock::lossDbAt(double freqHz) const {
    const double f = std::max(std::abs(freqHz), 1.0);
    const QString model = text("model");
    const double d = number("distanceM");
    const double hb = number("txHeightM"), hm = number("rxHeightM");
    const double fMHz = f / 1e6, fGHz = f / 1e9;
    double loss = 0.0;

    if (model == kFree) {
        loss = fspl(d, f);
    } else if (model == kTwoRay) {
        const double crossover = 4.0 * kPi * hb * hm * f / kC;  // below it the direct ray dominates
        loss = d <= crossover ? fspl(d, f) : 40.0 * log10d(d) - 20.0 * log10d(hb) - 20.0 * log10d(hm);
    } else if (model == kLogDist) {
        const double d0 = number("referenceDistanceM");
        loss = d <= d0 ? fspl(d, f) : fspl(d0, f) + 10.0 * number("exponent") * log10d(d / d0);
    } else if (model == kHata || model == kCost) {
        const QString env = text("environment");
        const bool large = env == "Urban large/metropolitan";
        const double logf = log10d(fMHz), logd = log10d(d / 1000.0), logh = log10d(hb);
        double a;  // mobile antenna height correction
        if (model == kHata && large) {
            a = fMHz <= 300.0 ? 8.29 * sq(log10d(1.54 * hm)) - 1.1 : 3.2 * sq(log10d(11.75 * hm)) - 4.97;
        } else {
            a = (1.1 * logf - 0.7) * hm - (1.56 * logf - 0.8);
        }
        if (model == kHata) {
            loss = 69.55 + 26.16 * logf - 13.82 * logh - a + (44.9 - 6.55 * logh) * logd;
            if (env == "Suburban") loss -= 2.0 * sq(log10d(fMHz / 28.0)) + 5.4;
            if (env == "Open") loss += -4.78 * sq(logf) + 18.33 * logf - 40.94;
        } else {
            loss = 46.3 + 33.9 * logf - 13.82 * logh - a + (44.9 - 6.55 * logh) * logd + (large ? 3.0 : 0.0);
        }
    } else {  // 3GPP TR 38.901
        const double d3 = std::sqrt(sq(std::max(d, 1.0)) + sq(hb - hm));
        const double lf = 20.0 * log10d(fGHz);
        const bool los = text("los") == "LOS";
        double plLos = 0.0, plNlos = 0.0;
        if (model == kInh) {
            plLos = 32.4 + 17.3 * log10d(d3) + lf;
            plNlos = 38.3 * log10d(d3) + 17.30 + 24.9 * log10d(fGHz);
        } else {
            const bool uma = (model == kUma);
            const double he = uma ? 1.0 : 1.0;  // effective environment height (simplified: 1 m)
            const double breakpoint = 4.0 * (hb - he) * (hm - he) * f / kC;
            const double d3sq = sq(breakpoint) + sq(hb - hm);
            if (uma) {
                plLos = d <= breakpoint ? 28.0 + 22.0 * log10d(d3) + lf
                                        : 28.0 + 40.0 * log10d(d3) + lf - 9.0 * log10d(d3sq);
                plNlos = 13.54 + 39.08 * log10d(d3) + lf - 0.6 * (hm - 1.5);
            } else {
                plLos = d <= breakpoint ? 32.4 + 21.0 * log10d(d3) + lf
                                        : 32.4 + 40.0 * log10d(d3) + lf - 9.5 * log10d(d3sq);
                plNlos = 35.3 * log10d(d3) + 22.4 + 21.3 * log10d(fGHz) - 0.3 * (hm - 1.5);
            }
        }
        loss = los ? plLos : std::max(plLos, plNlos);  // NLOS is never better than LOS
    }
    return loss + number("extraLossDb");
}

QString PathLossBlock::validityNote(double freqHz) const {
    const QString m = text("model");
    const double fMHz = freqHz / 1e6, d = number("distanceM");
    if (m == kHata && (fMHz < 150 || fMHz > 1500)) return "Okumura-Hata is valid for 150-1500 MHz";
    if (m == kHata && (d < 1000 || d > 20000)) return "Okumura-Hata is valid for 1-20 km";
    if (m == kCost && (fMHz < 1500 || fMHz > 2000)) return "COST 231-Hata is valid for 1500-2000 MHz";
    if (m == kCost && (d < 1000 || d > 20000)) return "COST 231-Hata is valid for 1-20 km";
    if ((m == kUma || m == kUmi || m == kInh) && (fMHz < 500 || fMHz > 100000)) return "3GPP 38.901 is valid for 0.5-100 GHz";
    if (m == kUma && d > 5000) return "3GPP UMa is specified up to 5 km";
    if (m == kUmi && d > 5000) return "3GPP UMi is specified up to 5 km";
    if (m == kInh && d > 150) return "3GPP InH is specified up to 150 m";
    return QString();
}

QString PathLossBlock::summary() const {
    const double ref = 3.5e9;  // indicative value at 3.5 GHz when the frequency is not known here
    return QString("%1\n%2 m (%3 dB @3.5 GHz)")
        .arg(text("model"))
        .arg(number("distanceM"), 0, 'g', 6)
        .arg(lossDbAt(ref), 0, 'f', 1);
}

double PathLossBlock::noiseFigureDb(double centerFreqHz) const { return lossDbAt(centerFreqHz); }

Signal PathLossBlock::process(const Signal* input, QStringList& log) const {
    const double reference = input->isReal ? input->sampleRateHz / 4.0 : input->centerFreqHz;
    log << QString("path loss %1 dB at %2 MHz").arg(lossDbAt(reference), 0, 'f', 1).arg(reference / 1e6, 0, 'f', 1);
    if (const QString note = validityNote(reference); !note.isEmpty()) log << "warning: " + note;
    return applyAmplitudeResponse(*input, [this](double f) { return dbToAmplitudeRatio(-lossDbAt(f)); });
}

TwoPort PathLossBlock::modelTwoPort(double freqHz) const {
    TwoPort t;
    t.s21 = t.s12 = dbToAmplitudeRatio(-lossDbAt(freqHz)) *
                    std::polar(1.0, -2.0 * kPi * freqHz * number("distanceM") / kC);  // propagation delay
    return t;  // matched
}

}  // namespace rf
