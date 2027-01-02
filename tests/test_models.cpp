// Plain-C++ unit tests for the simulation engine (no GUI, no test framework).
// They verify that the amplifier model really reproduces the datasheet
// numbers it is configured with.

#include <cstdio>

#include <QDir>
#include <QJsonDocument>
#include <QFile>

#include "blocks/FilterBlock.h"
#include "blocks/PathLossBlock.h"
#include "blocks/QuadratureMixerBlock.h"
#include "core/BlockFactory.h"
#include "core/CascadeAnalysis.h"
#include "dsp/FilterPrototype.h"
#include "dsp/Noise.h"
#include "dsp/PhaseNoise.h"
#include "dsp/Resample.h"
#include "dsp/Touchstone.h"
#include "blocks/ScopeBlock.h"
#include "blocks/SourceBlock.h"
#include "core/Circuit.h"
#include "core/NetworkAnalysis.h"
#include "core/EvmAnalysis.h"
#include "core/InterceptAnalysis.h"
#include "core/NoiseAnalysis.h"
#include "core/ParameterSweep.h"
#include "core/Project.h"
#include "dsp/ChannelMeasurement.h"
#include "core/Simulator.h"
#include "dsp/AmplifierModel.h"
#include "dsp/Fft.h"
#include "dsp/OfdmGenerator.h"
#include "dsp/Spectrum.h"

using namespace rf;

static int failures = 0;
#define CHECK_NEAR(actual, expected, tolerance, what)                                   \
    do {                                                                                \
        const double a_ = (actual), e_ = (expected);                                    \
        if (std::abs(a_ - e_) > (tolerance)) {                                          \
            std::printf("FAIL %s: got %.4f, expected %.4f\n", what, a_, e_);            \
            ++failures;                                                                 \
        } else {                                                                        \
            std::printf("ok   %s (%.4f)\n", what, a_);                                  \
        }                                                                               \
    } while (0)

/// Power (dBm) in the three Hann-main-lobe bins around `freqHz`.
static double tonePowerDbm(const Spectrum& s, double freqHz) {
    double watts = 0.0;
    for (std::size_t i = 0; i < s.freqHz.size(); ++i) {
        if (std::abs(s.freqHz[i] - freqHz) <= 1.01 * s.binWidthHz) watts += dbmToWatts(s.powerDbm[i]);
    }
    return wattsToDbm(watts);
}

static void testFft() {
    std::vector<Sample> x(64);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = Sample(std::sin(0.3 * i), std::cos(0.1 * i));
    const auto original = x;
    fft(x);
    fft(x, true);
    double err = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) err = std::max(err, std::abs(x[i] - original[i]));
    CHECK_NEAR(err, 0.0, 1e-12, "FFT round trip");
}

static void testOfdmPowerAndSpectrum() {
    OfdmConfig cfg = OfdmPresets::byName("LTE 20 MHz");
    const Signal s = generateOfdm(cfg, 2140e6, -10.0);
    CHECK_NEAR(s.averagePowerDbm(), -10.0, 1e-6, "OFDM average power");
    const Spectrum sp = computeSpectrum(s, 8192);
    double watts = 0.0;
    for (double p : sp.powerDbm) watts += dbmToWatts(p);
    CHECK_NEAR(wattsToDbm(watts), -10.0, 0.05, "Spectrum power calibration");
}

static void testP1dB() {
    const AmplifierModel m({10.0, 15.0, 30.0, 60.0});  // G=10, OP1dB=15, OIP3=30
    const double pin = 15.0 - 10.0 + 1.0;              // input-referred P1dB = 6 dBm
    const double low = dbmToWatts(-40.0), big = dbmToWatts(pin);
    auto gainDb = [&](double pw) {
        const double pout = std::norm(m.amplify(Sample(std::sqrt(pw), 0)));
        return 10.0 * std::log10(pout / pw);
    };
    CHECK_NEAR(gainDb(low), 10.0, 0.01, "Small-signal gain");
    CHECK_NEAR(gainDb(low) - gainDb(big), 1.0, 0.01, "Gain compression at P1dB is 1 dB");
}

static void testIp3() {
    // Two tones at -30 dBm each into G=10 dB, OIP3=30 dBm.
    // Expected IM3 output = 3*Pout - 2*OIP3 = 3*(-20) - 60 = -120 dBm.
    const AmplifierModel m({10.0, 19.36, 30.0, 80.0});
    Signal s;
    s.sampleRateHz = 16384.0;  // 1 Hz bins with a 16384-point FFT
    s.centerFreqHz = 0.0;
    const double a = std::sqrt(dbmToWatts(-30.0));
    for (int n = 0; n < 65536; ++n) {
        const double t = n / s.sampleRateHz;
        const Sample x = a * (std::polar(1.0, 2 * kPi * 100.0 * t) + std::polar(1.0, -2 * kPi * 100.0 * t));
        s.samples.push_back(m.amplify(x));
    }
    const Spectrum sp = computeSpectrum(s, 16384);
    CHECK_NEAR(tonePowerDbm(sp, 100.0), -20.0, 0.1, "Two-tone fundamental output");
    CHECK_NEAR(tonePowerDbm(sp, 300.0), -120.0, 0.5, "IM3 product matches OIP3");
}

/// Source -> Amplifier -> Filter -> Attenuator, as in the GUI demo.
static void testCircuit() {
    Circuit c;
    Block* src = c.addBlock("Source", {});
    Block* amp = c.addBlock("Amplifier", {});
    Block* flt = c.addBlock("Filter", {});
    Block* att = c.addBlock("Attenuator", {});
    c.connect(src->id(), amp->id());
    c.connect(amp->id(), flt->id());
    c.connect(flt->id(), att->id());
    CHECK_NEAR(c.canConnect(src->id(), amp->id()) ? 1 : 0, 0, 0, "Input accepts a single wire");

    const SimulationResult r = runSimulation(c, true);
    CHECK_NEAR(static_cast<double>(r.connectionSignals.size()), 3, 0, "One signal per wire");

    // -10 dBm in, +20 dB gain, +20 dBm OP1dB: peaks compress, so average
    // power ends up below the linear +10 dBm.
    const double ampOut = r.connectionSignals.at(2).averagePowerDbm();
    CHECK_NEAR(ampOut < 10.0 && ampOut > 8.0 ? 1 : 0, 1, 0, "Amplifier compresses OFDM peaks");

    // Compression creates out-of-band regrowth that the band-pass then removes.
    auto offBandDbm = [](const Signal& s) {
        const Spectrum sp = computeSpectrum(s, 8192);
        double w = 0.0;
        for (std::size_t i = 0; i < sp.freqHz.size(); ++i) {
            if (std::abs(sp.freqHz[i] - s.centerFreqHz) > 35e6) w += dbmToWatts(sp.powerDbm[i]);
        }
        return wattsToDbm(w);
    };
    const double regrowth = offBandDbm(r.connectionSignals.at(2));
    const double filtered = offBandDbm(r.connectionSignals.at(3));
    CHECK_NEAR(regrowth - filtered > 10.0 ? 1 : 0, 1, 0, "Filter suppresses regrowth");
}

static Signal multitone(int tones, int notch, bool randomPhases) {
    SourceBlock src(1);
    src.setParameter("thermalNoise", "Off");  // ideal tones
    src.setParameter("mode", "Multitone");
    src.setParameter("toneCount", tones);
    src.setParameter("notchTone", notch);
    src.setParameter("toneSpacingMHz", 1.0);
    src.setParameter("tonePowerDbm", -20.0);
    src.setParameter("phases", randomPhases ? "Random" : "Aligned");
    QStringList log;
    return src.process(nullptr, log);
}

static void testMultitone() {
    // Tones sit on exact bins, so total power is exactly N * tone power.
    CHECK_NEAR(multitone(5, 0, true).averagePowerDbm(), -20.0 + 10 * std::log10(5.0), 0.01, "Multitone total power");
    CHECK_NEAR(multitone(5, 3, true).averagePowerDbm(), -20.0 + 10 * std::log10(4.0), 0.01, "Notched multitone power");

    // The notch (centre tone) is empty; its neighbour at +1 MHz is not.
    const Signal s = multitone(5, 3, true);
    const Spectrum sp = computeSpectrum(s, 8192);
    const double fc = s.centerFreqHz;
    const double hole = bandPowerDbm(sp, fc - 0.1e6, fc + 0.1e6);
    const double tone = bandPowerDbm(sp, fc + 0.9e6, fc + 1.1e6);
    CHECK_NEAR(tone, -20.0, 0.2, "Tone power read via bandPowerDbm");
    CHECK_NEAR(tone - hole > 50.0 ? 1 : 0, 1, 0, "Notch is at least 50 dB deep");

    // Aligned phases give a much peakier waveform than random phases.
    auto papr = [](const Signal& x) {
        double peak = 0.0;
        for (const Sample& v : x.samples) peak = std::max(peak, std::norm(v));
        return 10 * std::log10(peak / x.averagePowerWatts());
    };
    CHECK_NEAR(papr(multitone(16, 0, false)) > papr(multitone(16, 0, true)) + 3 ? 1 : 0, 1, 0,
               "Aligned phases have higher PAPR");
}

static void testMarkerHelpers() {
    const Signal s = multitone(5, 0, true);  // tones at fc-2 .. fc+2 MHz
    const Spectrum sp = computeSpectrum(s, 8192);
    const std::size_t start = nearestBin(sp, s.centerFreqHz - 2e6);
    const std::size_t next = nextPeakBin(sp, start, /*toRight=*/true);
    CHECK_NEAR(sp.freqHz[next], s.centerFreqHz - 1e6, 2.5 * sp.binWidthHz, "Next peak right finds adjacent tone");
    const std::size_t back = nextPeakBin(sp, next, /*toRight=*/false);
    CHECK_NEAR(sp.freqHz[back], s.centerFreqHz - 2e6, 2.5 * sp.binWidthHz, "Next peak left returns");
    CHECK_NEAR(nextPeakBin(sp, nearestBin(sp, s.centerFreqHz + 2e6), true) == nearestBin(sp, s.centerFreqHz + 2e6) ? 1 : 0,
               1, 0, "No peak beyond the last tone");
    CHECK_NEAR(sp.powerDbm[peakBin(sp)] > -35.0 ? 1 : 0, 1, 0, "Peak bin is on a tone");
}

static void testScopePassThrough() {
    Circuit c;
    Block* src = c.addBlock("Source", {});
    Block* amp = c.addBlock("Amplifier", {});
    Block* scope = c.addBlock("Scope", {});
    c.connect(src->id(), amp->id());
    c.connect(src->id(), scope->id());   // tap the same output twice (fan-out)
    c.connect(amp->id(), c.addBlock("Scope", {})->id());
    const SimulationResult r = runSimulation(c, true);
    CHECK_NEAR(static_cast<double>(r.connectionSignals.size()), 3, 0, "Scopes tap outputs (fan-out)");
    // The scope sees exactly what the amplifier sees: the source output.
    CHECK_NEAR(r.connectionSignals.at(1).averagePowerDbm(), r.connectionSignals.at(2).averagePowerDbm(), 1e-9,
               "Scope sees the tapped signal unchanged");
}

static ChannelMeasurement measureLte(const Signal& s) {
    ChannelPlan plan = ChannelPresets::byName("LTE 20 MHz");
    plan.adjacentCount = 2;
    return measureChannels(computeSpectrum(s, 8192), plan);
}

static void testChannelPowerAndAclr() {
    SourceBlock src(1);                       // default: LTE 20 MHz OFDM at -10 dBm
    QStringList log;
    const Signal tx = src.process(nullptr, log);
    const ChannelMeasurement clean = measureLte(tx);
    CHECK_NEAR(clean.channels[0].powerDbm, -10.0, 0.3, "Channel power of an LTE 20 MHz signal");
    CHECK_NEAR(static_cast<double>(clean.channels.size()), 5, 0, "Main + 2 adjacent channels per side");
    CHECK_NEAR(clean.channels[1].aclrDb > 30.0 ? 1 : 0, 1, 0, "Clean OFDM has ACLR above 30 dB");

    // Drive an amplifier into compression: spectral regrowth must degrade ACLR.
    src.setParameter("powerDbm", -5.0);
    const Signal driven = src.process(nullptr, log);
    const AmplifierModel amp({20.0, 20.0, 31.0, 55.0});
    Signal out = driven;
    for (Sample& x : out.samples) x = amp.amplify(x);
    const ChannelMeasurement compressed = measureLte(out);
    std::printf("     (ACLR clean %.1f dB, compressed %.1f dB)\n", clean.channels[1].aclrDb, compressed.channels[1].aclrDb);
    CHECK_NEAR(clean.channels[1].aclrDb - compressed.channels[1].aclrDb > 5.0 ? 1 : 0, 1, 0,
               "Compression degrades ACLR by more than 5 dB");

    // Known case: 5 tones at -20 dBm inside the channel, nothing in the neighbours.
    const Signal tones = multitone(5, 0, true);
    ChannelPlan plan;
    plan.enabled = true;
    plan.bandwidthHz = 5e6;
    plan.spacingHz = 5e6;
    plan.adjacentBandwidthHz = 5e6;
    const ChannelMeasurement m = measureChannels(computeSpectrum(tones, 8192), plan);
    CHECK_NEAR(m.channels[0].powerDbm, -20.0 + 10 * std::log10(5.0), 0.1, "Tone comb channel power");
    CHECK_NEAR(m.channels[2].aclrDb > 60.0 ? 1 : 0, 1, 0, "Empty adjacent channel gives high ACLR");

    // A band beyond the simulated bandwidth is flagged, not silently wrong.
    plan.spacingHz = 500e6;
    const ChannelMeasurement outside = measureChannels(computeSpectrum(tones, 8192), plan);
    CHECK_NEAR(outside.channels[1].inSpan ? 1 : 0, 0, 0, "Out-of-span adjacent channel is flagged");
}

static void testNetworkAnalysis() {
    Circuit c;
    Block* vna = c.addBlock("Network Analyzer", {});
    Block* amp = c.addBlock("Amplifier", {});
    Block* att = c.addBlock("Attenuator", {});
    Block* flt = c.addBlock("Filter", {});
    c.connect(vna->id(), amp->id());
    c.connect(amp->id(), att->id());
    c.connect(att->id(), flt->id());
    c.connect(flt->id(), vna->id());
    vna->setParameter("startMHz", 2000.0);
    vna->setParameter("stopMHz", 2280.0);
    vna->setParameter("points", 281);

    const NetworkAnalysisResult r = runNetworkAnalysis(c);
    CHECK_NEAR(static_cast<double>(r.sweeps.size()), 1, 0, "Network analysis produced one sweep");
    const SParamSweep& s = r.sweeps.front();
    // In the filter passband (2140 MHz, index 140): +20 dB amp, -10 dB pad, -1 dB filter = +9 dB.
    CHECK_NEAR(20 * std::log10(std::abs(s.s(2, 1)[140])), 9.0, 0.5, "Cascaded S21 in the passband");
    // Far out of band the filter attenuates strongly.
    CHECK_NEAR(20 * std::log10(std::abs(s.s(2, 1)[0])) < -20.0 ? 1 : 0, 1, 0, "S21 falls out of band");
    // Out of band the filter reflects: S11 approaches the input match of the amp chain, never above 1.
    bool passive = true;
    for (std::size_t i = 0; i < s.freqHz.size(); ++i) {
        if (std::abs(s.s(1, 1)[i]) > 1.0 + 1e-9 || std::abs(s.s(2, 2)[i]) > 1.0 + 1e-9) passive = false;
    }
    CHECK_NEAR(passive ? 1 : 0, 1, 0, "Reflection coefficients stay <= 1");

    // Matched pads in series: dB losses add exactly.
    Circuit pads;
    Block* v2 = pads.addBlock("Network Analyzer", {});
    Block* a = pads.addBlock("Attenuator", {});
    Block* b = pads.addBlock("Attenuator", {});
    a->setParameter("lossDb", 6.0);
    b->setParameter("lossDb", 4.0);
    pads.connect(v2->id(), a->id());
    pads.connect(a->id(), b->id());
    pads.connect(b->id(), v2->id());
    const SParamSweep p = runNetworkAnalysis(pads).sweeps.front();
    CHECK_NEAR(20 * std::log10(std::abs(p.s(2, 1)[0])), -10.0, 0.01, "6 dB + 4 dB pads = -10 dB");
    CHECK_NEAR(std::abs(p.s(2, 1)[0] - p.s(1, 2)[0]), 0.0, 1e-12, "Passive pads are reciprocal");

    // The analyzer can be wired the other way round: port 1 at the output of the device and port 2 at its input.
    auto measure = [](bool swapped) {
        Circuit k;
        Block* source = k.addBlock("Source", {});
        Block* v = k.addBlock("Network Analyzer", {});
        Block* g = k.addBlock("Amplifier", {});
        Block* f = k.addBlock("Filter", {});
        Block* scope = k.addBlock("Scope", {});
        v->setParameter("points", 41);
        g->setParameter("inputReturnLossDb", 10.0);
        k.connect(g->id(), f->id());
        k.connect(f->id(), scope->id());
        const Pin port1{v->id(), true, 0}, port2{v->id(), false, 0}, in{g->id(), false, 0}, out{f->id(), true, 0};
        CHECK_NEAR(k.join(swapped ? port2 : port1, in) && k.join(out, swapped ? port1 : port2) ? 1 : 0, 1, 0, "An analyzer port is wired to an input or to an output");
        CHECK_NEAR(k.canJoin(port1, {scope->id(), true, 0}) || k.canJoin(port2, {scope->id(), true, 0}) ? 1 : 0, 0, 0, "... once");
        CHECK_NEAR(k.canConnect(source->id(), g->id()) ? 1 : 0, 0, 0, "It occupies the input");
        Circuit copy;
        QString error;
        CHECK_NEAR(copy.fromJson(k.toJson(), &error) && copy.connections().size() == 4 ? 1 : 0, 1, 0, "Analyzer wires are saved");
        CHECK_NEAR(runSimulation(copy, true).connectionSignals.empty() && analyzeCascades(copy).empty() ? 1 : 0, 1, 0, "The analyzer feeds no signal");
        return runNetworkAnalysis(copy).sweeps.at(0);
    };
    const SParamSweep forward = measure(false), backward = measure(true);
    double difference = 0.0;
    for (std::size_t i = 0; i < forward.freqHz.size(); ++i) {
        for (int row = 1; row <= 2; ++row) {
            for (int col = 1; col <= 2; ++col) difference = std::max(difference, std::abs(forward.s(row, col)[i] - backward.s(3 - row, 3 - col)[i]));
        }
    }
    CHECK_NEAR(difference, 0.0, 1e-12, "Swapped analyzer ports swap the S-parameters");
    CHECK_NEAR(std::abs(backward.s(1, 2)[20]) > 5.0 && std::abs(backward.s(2, 1)[20]) < 1.0 ? 1 : 0, 1, 0, "The gain is then S12");

    Circuit sides;  // rules between ports of the same side
    Block* n1 = sides.addBlock("Network Analyzer", {});
    Block* n2 = sides.addBlock("Network Analyzer", {});
    Block* x1 = sides.addBlock("Amplifier", {});
    Block* x2 = sides.addBlock("Amplifier", {});
    CHECK_NEAR(sides.canJoin({x1->id(), true, 0}, {x2->id(), true, 0}) || sides.canJoin({x1->id(), false, 0}, {x2->id(), false, 0}) ? 1 : 0, 0, 0,
               "Two outputs or two inputs of other blocks are not joined");
    CHECK_NEAR(sides.canJoin({n1->id(), true, 0}, {n2->id(), true, 0}) ? 1 : 0, 0, 0, "... nor those of two analyzers");
    sides.join({n1->id(), true, 0}, {x1->id(), true, 0});
    sides.join({n1->id(), false, 0}, {x2->id(), true, 0});
    CHECK_NEAR(sides.connections().size() == 2 && runNetworkAnalysis(sides).sweeps.empty() ? 1 : 0, 1, 0, "Both analyzer ports at outputs: reported, no sweep");

    // A disconnected port is reported instead of crashing.
    Circuit open;
    open.addBlock("Network Analyzer", {});
    CHECK_NEAR(runNetworkAnalysis(open).sweeps.empty() ? 1 : 0, 1, 0, "Unconnected analyzer reports an error");

    // Passivity of the filter model over frequency, with both loss settings.
    FilterBlock filter(1);
    bool filterPassive = true;
    for (double mhz = 1500; mhz < 2800; mhz += 5) {
        const TwoPort t = filter.twoPort(mhz * 1e6);
        if (std::norm(t.s11) + std::norm(t.s21) > 1.0 + 1e-9) filterPassive = false;
    }
    CHECK_NEAR(filterPassive ? 1 : 0, 1, 0, "Filter two-port is passive");

    // Delay turns reflections between mismatched blocks into S11 ripple.
    Circuit rip;
    Block* v3 = rip.addBlock("Network Analyzer", {});
    Block* a1 = rip.addBlock("Amplifier", {});
    Block* l1 = rip.addBlock("Line", {});
    Block* a2 = rip.addBlock("Amplifier", {});
    l1->setParameter("delayNs", 5.0);
    rip.connect(v3->id(), a1->id());
    rip.connect(a1->id(), l1->id());
    rip.connect(l1->id(), a2->id());
    rip.connect(a2->id(), v3->id());
    v3->setParameter("points", 200);
    const SParamSweep rs = runNetworkAnalysis(rip).sweeps.front();
    double lo = 1e9, hi = -1e9;
    for (const Complex& v : rs.s(2, 2)) { lo = std::min(lo, std::abs(v)); hi = std::max(hi, std::abs(v)); }
    CHECK_NEAR(hi - lo > 0.01 ? 1 : 0, 1, 0, "Line delay produces S22 ripple");
}

static void testProject() {
    Project project;
    project.setName("Demo");
    Project::Cell& a = project.addCell("TX");
    Project::Cell& b = project.addCell("Bench");
    Block* src = a.circuit.addBlock("Source", QPointF(10, 20));
    src->setParameter("powerDbm", -3.5);
    src->setParameter("mode", "Multitone");
    Block* amp = a.circuit.addBlock("Amplifier", {});
    a.circuit.connect(src->id(), amp->id());
    b.circuit.addBlock("Network Analyzer", {});
    project.settings = QJsonObject{{"fftSize", 4096}};
    a.displays = QJsonObject{{"Spectrum 1", QJsonObject{{"added", true}}}};
    a.addGraph({"Spectrum 1", QRectF(100, 200, 520, 320)});
    const QByteArray file("\x89PNG\0\xff", 6);  // any bytes: the engine does not read images
    a.addNote({"# Título\n\n**x** < 3 dB", {}, QRectF(20, 40, 360, 90)});
    a.addNote({{}, file, QRectF(60, 80, 200, 100)});

    Project loaded;
    QString error;
    const bool ok = loaded.fromJson(project.toJson(), &error);
    CHECK_NEAR(ok ? 1 : 0, 1, 0, "Project JSON round trip");
    CHECK_NEAR(loaded.cellCount(), 2, 0, "Project keeps all cells");
    CHECK_NEAR(loaded.cell(0).name == "TX" && loaded.cell(1).name == "Bench" ? 1 : 0, 1, 0, "Cell names are kept");
    CHECK_NEAR(static_cast<double>(loaded.cell(0).circuit.connections().size()), 1, 0, "Wires are kept");
    CHECK_NEAR(loaded.cell(0).circuit.blocks()[0]->number("powerDbm"), -3.5, 1e-12, "Parameters are kept");
    CHECK_NEAR(loaded.cell(0).circuit.blocks()[0]->text("mode") == "Multitone" ? 1 : 0, 1, 0, "Choice parameters are kept");
    CHECK_NEAR(loaded.settings["fftSize"].toInt(), 4096, 0, "Project settings are kept");
    CHECK_NEAR(loaded.cell(0).displays == a.displays && loaded.cell(1).displays.isEmpty() ? 1 : 0, 1, 0, "Display settings are kept per cell");
    CHECK_NEAR(loaded.cell(0).graphs.size() == 1 && loaded.cell(0).graphs.at(1).rect == QRectF(100, 200, 520, 320) ? 1 : 0, 1, 0, "Graphs are kept");
    const auto& notes = loaded.cell(0).notes;
    CHECK_NEAR(notes.size() == 2 && notes.at(1).markdown == a.notes.at(1).markdown && notes.at(1).rect == QRectF(20, 40, 360, 90) ? 1 : 0, 1, 0, "Text blocks are kept");
    CHECK_NEAR(notes.size() == 2 && notes.at(2).image == file && notes.at(2).isImage() && !notes.at(1).isImage() ? 1 : 0, 1, 0, "Images are kept");

    // Duplicate: independent copy with a unique name.
    Project::Cell& copy = project.duplicateCell(0);
    CHECK_NEAR(copy.name == "TX copy" ? 1 : 0, 1, 0, "Duplicated cell gets a unique name");
    copy.circuit.removeBlock(copy.circuit.blocks()[0]->id());
    CHECK_NEAR(static_cast<double>(project.cell(0).circuit.blocks().size()), 2, 0, "Duplicate is independent of the original");
    CHECK_NEAR(project.renameCell(1, "TX") ? 1 : 0, 0, 0, "Duplicate names are refused");

    // A legacy single-circuit file (version 1) opens as one cell.
    Circuit legacy;
    legacy.addBlock("Source", {});
    Project fromLegacy;
    CHECK_NEAR(fromLegacy.fromJson(legacy.toJson(), &error) && fromLegacy.cellCount() == 1 ? 1 : 0, 1, 0,
               "Legacy circuit file loads as one cell");
    CHECK_NEAR(fromLegacy.fromJson(QJsonObject{{"foo", 1}}, &error) ? 1 : 0, 0, 0, "Foreign JSON is rejected");
}


// ============================== New features ==============================

static QString writeTemp(const QString& name, const QString& content) {
    const QString path = QDir::temp().filePath(name);
    QFile f(path);
    CHECK_NEAR(f.open(QIODevice::WriteOnly) ? 1 : 0, 1, 0, "File opens");
    f.write(content.toUtf8());
    return path;
}

static Signal tone(double centerHz, double offsetHz, double fs, std::size_t n, double powerDbm) {
    Signal s;
    s.sampleRateHz = fs;
    s.centerFreqHz = centerHz;
    const double a = std::sqrt(dbmToWatts(powerDbm));
    for (std::size_t i = 0; i < n; ++i) s.samples.push_back(a * std::polar(1.0, 2 * kPi * offsetHz * i / fs));
    return s;
}

static void testTouchstone() {
    const Touchstone ri = Touchstone::parse("! test\n# MHz S RI R 50\n1000 0.1 0 0.5 0 0.01 0 0.2 0\n2000 0.2 0 1.0 0 0.02 0 0.3 0\n", 2);
    CHECK_NEAR(std::abs(ri.at(1500e6, 1, 0)), 0.75, 1e-12, "Touchstone: S21 interpolated (RI, MHz)");
    CHECK_NEAR(std::abs(ri.at(1500e6, 0, 0)), 0.15, 1e-12, "Touchstone: S11 column order");
    CHECK_NEAR(std::abs(ri.at(9e9, 1, 0)), 1.0, 1e-12, "Touchstone: held outside the range");
    const Touchstone ma = Touchstone::parse("# GHz S MA R 50\n1 0.5 90 0.1 0 0.1 0 0.5 -90\n", 2);
    CHECK_NEAR(ma.at(1e9, 0, 0).imag(), 0.5, 1e-12, "Touchstone: magnitude/angle format");
    const Touchstone db = Touchstone::parse("# GHz S DB R 50\n1 -20 0 -6.0206 0 -40 0 -20 0\n", 2);
    CHECK_NEAR(std::abs(db.at(1e9, 1, 0)), 0.5, 1e-4, "Touchstone: dB format");
    const Touchstone one = Touchstone::parse("# MHz S RI R 50\n100 0.3 0.4\n", 1);
    CHECK_NEAR(std::abs(one.at(100e6, 0, 0)), 0.5, 1e-12, "Touchstone: one-port file");
    bool threw = false;
    try { Touchstone::parse("# GHz S RI R 50\n1 0.1 0.2 0.3\n", 2); } catch (const std::exception&) { threw = true; }
    CHECK_NEAR(threw ? 1 : 0, 1, 0, "Touchstone: incomplete data is rejected");

    // Every block accepts a file: it replaces the model (analyzer and time domain).
    const QString path = writeTemp("pad6db.s2p", "# GHz S RI R 50\n0.1 0 0 0.5 0 0.5 0 0 0\n10 0 0 0.5 0 0.5 0 0 0\n");
    auto att = BlockFactory::create("Attenuator", 1);
    CHECK_NEAR(att->hasParameter("sparamFile") ? 1 : 0, 1, 0, "Every block with an input has the S-parameter file option");
    att->setParameter("sparamSource", "Touchstone file");
    att->setParameter("sparamFile", path);
    CHECK_NEAR(20 * std::log10(std::abs(att->twoPort(2e9).s21)), -6.02, 0.01, "File replaces the S-parameter model");
    QStringList log;
    const Signal in = tone(2e9, 1e6, 30e6, 65536, -20.0);
    const Signal out = att->run({&in}, log).front();
    CHECK_NEAR(out.averagePowerDbm(), -26.02, 0.05, "File S21 is applied in the time domain");

    // A nonlinear block takes its gain from the file but keeps its compression.
    const QString amp20 = writeTemp("gain20.s2p", "# GHz S RI R 50\n0.1 0 0 10 0 0 0 0 0\n10 0 0 10 0 0 0 0 0\n");
    auto amp = BlockFactory::create("Amplifier", 2);
    amp->setParameter("sparamSource", "Touchstone file");
    amp->setParameter("sparamFile", amp20);
    const Signal weak = tone(2e9, 1e6, 30e6, 65536, -50.0);
    CHECK_NEAR(amp->run({&weak}, log).front().averagePowerDbm(), -30.0, 0.1, "Amplifier gain comes from the file");
    // and an unreadable file is reported as an error, not silently ignored
    amp->setParameter("sparamFile", QDir::temp().filePath("does_not_exist.s2p"));
    bool failed = false;
    try { amp->run({&weak}, log); } catch (const std::exception&) { failed = true; }
    CHECK_NEAR(failed ? 1 : 0, 1, 0, "Missing S-parameter file raises an error");
}

static void testNoise() {
    SourceBlock src(1);
    CHECK_NEAR(src.text("thermalNoise") == "On" ? 1 : 0, 1, 0, "Sources are noisy by default");
    src.setParameter("powerDbm", -150.0);  // signal far below the noise
    src.setParameter("thermalNoise", "On");
    QStringList log;
    const Signal s = src.run({}, log).front();
    const double floor = wattsToDbm(kT0 * s.sampleRateHz);
    CHECK_NEAR(wattsToDbm(kT0), -174.0, 0.05, "kT0 = -174 dBm/Hz");
    CHECK_NEAR(s.averagePowerDbm(), floor, 0.1, "Source noise power = kT0 * bandwidth");

    auto att = BlockFactory::create("Attenuator", 2);
    att->setParameter("lossDb", 10.0);
    CHECK_NEAR(att->run({&s}, log).front().averagePowerDbm(), floor, 0.15, "A passive attenuator keeps the kT0 floor");

    auto amp = BlockFactory::create("Amplifier", 3);
    amp->setParameter("gainDb", 20.0);
    amp->setParameter("noiseFigureDb", 3.0);
    CHECK_NEAR(amp->run({&s}, log).front().averagePowerDbm(), floor + 23.0, 0.15, "Amplifier output noise = kT0 B + G + NF");
}

static void testAntennaNoise() {
    SourceBlock src(1);
    src.setParameter("powerDbm", -150.0);
    src.setParameter("thermalNoise", "On");
    QStringList log;
    const Signal s0 = src.run({}, log).front();
    auto loss = BlockFactory::create("Path Loss", 2);
    loss->setParameter("distanceM", 1e6);                      // roughly 100+ dB of loss
    auto rx = BlockFactory::create("Antenna", 3);
    rx->setParameter("gainDbi", 30.0);
    const Signal afterLoss = loss->run({&s0}, log).front();
    const Signal atTerminals = rx->run({&afterLoss}, log).front();
    const double floor = wattsToDbm(kT0 * s0.sampleRateHz);
    CHECK_NEAR(atTerminals.averagePowerDbm(), floor, 0.3, "Antenna: noise floor = kT_ant B, independent of the gain");
    rx->setParameter("antennaTemperatureK", 58.0);             // cold sky: 7 dB less noise
    CHECK_NEAR(rx->run({&afterLoss}, log).front().averagePowerDbm(), floor - 6.99, 0.3, "Antenna noise temperature scales the floor");
}

static void testSplitCombine() {
    Circuit c;
    Block* src = c.addBlock("Source", {});
    Block* spl = c.addBlock("Splitter", {});
    Block* com = c.addBlock("Combiner", {});
    Block* scope = c.addBlock("Scope", {});
    c.connect(src->id(), 0, spl->id(), 0);
    c.connect(spl->id(), 0, com->id(), 0);
    c.connect(spl->id(), 1, com->id(), 1);
    const Connection* last = c.connect(com->id(), 0, scope->id(), 0);
    CHECK_NEAR(last ? 1 : 0, 1, 0, "Ports can be connected individually");
    const SimulationResult r = runSimulation(c, true);
    // Coherent recombination: 1/2 * 1/2 * (2 paths)^2 = 1, minus 2 x 0.3 dB of excess loss.
    CHECK_NEAR(r.connectionSignals.at(last->id).averagePowerDbm() - src->number("powerDbm"), -0.6, 0.05,
               "Splitter + combiner (coherent sum)");

    spl->setParameter("ways", 4);
    Signal in = tone(1e9, 1e6, 10e6, 4096, 0.0);
    QStringList log;
    const auto outs = spl->run({&in}, log);
    CHECK_NEAR(static_cast<double>(outs.size()), 4, 0, "4-way splitter has 4 outputs");
    CHECK_NEAR(outs[3].averagePowerDbm(), -6.02 - 0.3, 0.05, "4-way split loss = 10 log 4 + excess");

    // Shrinking the splitter removes wires on ports that vanished.
    c.connect(spl->id(), 3, scope->id(), 0);  // scope input already used -> refused
    Block* scope2 = c.addBlock("Scope", {});
    c.connect(spl->id(), 3, scope2->id(), 0);
    spl->setParameter("ways", 2);
    CHECK_NEAR(static_cast<double>(c.pruneConnections().size()), 1, 0, "Wires on removed ports are pruned");

    // Ports survive a save/load round trip.
    Circuit copy;
    QString error;
    CHECK_NEAR(copy.fromJson(c.toJson(), &error) ? 1 : 0, 1, 0, "Circuit with ports reloads");
    bool secondPort = false;
    for (const Connection& w : copy.connections()) secondPort = secondPort || w.fromPort == 1;
    CHECK_NEAR(secondPort ? 1 : 0, 1, 0, "Port indices are saved");

    // Directional coupler.
    auto coupler = BlockFactory::create("Coupler", 9);
    coupler->setParameter("couplingDb", 20.0);
    coupler->setParameter("excessLossDb", 0.0);
    const auto cout = coupler->run({&in}, log);
    CHECK_NEAR(cout[1].averagePowerDbm(), -20.0, 0.01, "Coupler: coupled port is -20 dB");
    CHECK_NEAR(cout[0].averagePowerDbm(), -0.044, 0.01, "Coupler: through port loses 0.044 dB");
}

static void testMixer() {
    auto mixer = BlockFactory::create("Mixer", 1);
    mixer->setParameter("loMHz", 3000.0);
    mixer->setParameter("conversionGainDb", -7.0);
    QStringList log;
    const Signal rfSignal = tone(3500e6, 2e6, 200e6, 65536, -40.0);
    const Signal ifSignal = mixer->run({&rfSignal}, log).front();
    CHECK_NEAR(ifSignal.centerFreqHz, 500e6, 1.0, "Down-conversion moves the centre to |RF - LO|");
    CHECK_NEAR(ifSignal.averagePowerDbm(), -47.0, 0.05, "Mixer conversion gain");
    CHECK_NEAR(mixer->translatedFrequency(3500e6), 500e6, 1.0, "translatedFrequency (analyzer)");

    mixer->setParameter("loMHz", 4000.0);  // LO above RF: the spectrum is mirrored
    const Signal inverted = mixer->run({&rfSignal}, log).front();
    const Spectrum sp = computeSpectrum(inverted, 8192);
    CHECK_NEAR(sp.freqHz[peakBin(sp)], 500e6 - 2e6, 60e3, "High-side LO mirrors the spectrum");

    // Real passband: sum and difference products both appear.
    SourceBlock src(2);
    src.setParameter("mode", "Multitone");
    src.setParameter("representation", "Real passband (wideband)");
    src.setParameter("toneCount", 2);
    src.setParameter("toneSpacingMHz", 10.0);
    src.setParameter("centerMHz", 1000.0);
    src.setParameter("sampleRateMHz", 4000.0);
    src.setParameter("tonePowerDbm", -30.0);
    const Signal rf = src.process(nullptr, log);
    mixer->setParameter("loMHz", 900.0);
    const Signal mixed = mixer->run({&rf}, log).front();
    const Spectrum ms = computeSpectrum(mixed, 65536);
    CHECK_NEAR(bandPowerDbm(ms, 100e6 - 8e6, 100e6 + 8e6) , -30.0 - 7.0 + 10 * std::log10(2.0), 0.3, "Real mixer: difference product");
    CHECK_NEAR(bandPowerDbm(ms, 1900e6 - 8e6, 1900e6 + 8e6), -30.0 - 7.0 + 10 * std::log10(2.0), 0.3, "Real mixer: sum product");

    // Frequency tracking in the network analyzer: LO 3000, IF filter at 500 MHz.
    Circuit c;
    Block* vna = c.addBlock("Network Analyzer", {});
    Block* mx = c.addBlock("Mixer", {});
    Block* flt = c.addBlock("Filter", {});
    mx->setParameter("loMHz", 3000.0);
    flt->setParameter("centerMHz", 500.0);
    flt->setParameter("bandwidthMHz", 100.0);
    vna->setParameter("startMHz", 3300.0);
    vna->setParameter("stopMHz", 3700.0);
    vna->setParameter("points", 401);
    c.connect(vna->id(), mx->id());
    c.connect(mx->id(), flt->id());
    c.connect(flt->id(), vna->id());
    const SParamSweep sw = runNetworkAnalysis(c).sweeps.front();
    CHECK_NEAR(20 * std::log10(std::abs(sw.s(2, 1)[200])) - 20 * std::log10(std::abs(sw.s(2, 1)[0])) > 20.0 ? 1 : 0, 1, 0,
               "Analyzer follows the frequency through a mixer");
}

/// Quadrature mixer without impairments; the tests switch on one at a time.
static std::unique_ptr<Block> idealQuadratureMixer(double loMHz, double gainDb) {
    auto m = BlockFactory::create("Quadrature Mixer", 1);
    const std::vector<std::pair<const char*, double>> values = {{"loMHz", loMHz}, {"conversionGainDb", gainDb}, {"noiseFigureDb", 0.0},
        {"ip1dBDbm", 40.0}, {"iip3Dbm", 50.0}, {"iip2Dbm", 200.0}, {"gainImbalanceDb", 0.0}, {"phaseImbalanceDeg", 0.0}, {"loLeakageDbm", -200.0}};
    for (const auto& [key, value] : values) m->setParameter(key, value);
    return m;
}

static void testQuadratureMixer() {
    QStringList log;
    auto combiner = BlockFactory::create("I/Q Combiner", 2);
    auto receive = [&](Block& mixer, const Signal& rf) {
        const std::vector<Signal> iq = mixer.run({&rf}, log);
        return combiner->run({&iq[0], &iq[1]}, log).front();
    };
    const double fs = 32e6, bin = fs / 16384;
    const Signal above = tone(2140e6, 512 * bin, fs, 65536, -40.0);  // 1 MHz above the LO
    {
        auto m = idealQuadratureMixer(2140.0, 5.0);
        const auto iq = m->run({&above}, log);
        CHECK_NEAR(static_cast<double>(iq.size()), 2, 0, "Quadrature mixer: two outputs");
        CHECK_NEAR(iq[0].isReal && iq[1].isReal ? 1 : 0, 1, 0, "Quadrature mixer: I and Q are real signals");
        CHECK_NEAR(iq[0].averagePowerDbm(), -35.0, 0.01, "Quadrature mixer: conversion gain to I");
        CHECK_NEAR(iq[1].averagePowerDbm(), -35.0, 0.01, "Quadrature mixer: conversion gain to Q");
        const Signal z = receive(*m, above);
        const Spectrum sp = computeSpectrum(z, 16384);
        CHECK_NEAR(tonePowerDbm(sp, 512 * bin), -35.0, 0.01, "I + jQ: a tone above the LO is at positive frequency");
        CHECK_NEAR(tonePowerDbm(sp, -512 * bin) < -150.0 ? 1 : 0, 1, 0, "I + jQ: no image with perfect balance");
        CHECK_NEAR(m->translatedFrequency(2138e6), 2e6, 1.0, "Quadrature mixer: analyzer frequency");

        // The window need not be centred on the LO.
        const Spectrum moved = computeSpectrum(receive(*m, tone(2150e6, -12e6, fs, 65536, -40.0)), 16384);
        CHECK_NEAR(moved.freqHz[peakBin(moved)], -2e6, 5e3, "Window away from the LO: 2138 MHz lands at -2 MHz");
        CHECK_NEAR(bandPowerDbm(moved, -2.1e6, -1.9e6), -35.0, 0.1, "... with its power");
        CHECK_NEAR(bandPowerDbm(moved, 1e6, 3e6) < -100.0 ? 1 : 0, 1, 0, "... and without an image");
    }
    {   // Imbalance: the measured image agrees with the formula.
        auto m = idealQuadratureMixer(2140.0, 0.0);
        m->setParameter("gainImbalanceDb", 0.3);
        m->setParameter("phaseImbalanceDeg", 2.0);
        const Spectrum sp = computeSpectrum(receive(*m, above), 16384);
        const double measured = tonePowerDbm(sp, 512 * bin) - tonePowerDbm(sp, -512 * bin);
        CHECK_NEAR(measured, static_cast<QuadratureMixerBlock&>(*m).imageRejectionDb(), 0.01, "Image rejection: simulation = formula");
        CHECK_NEAR(measured, 32.2, 0.1, "Image rejection for 0.3 dB and 2 degrees");
    }
    {   // LO leakage: DC at both outputs, removed by the combiner on request.
        auto m = idealQuadratureMixer(2140.0, 5.0);
        m->setParameter("loLeakageDbm", -30.0);
        const Signal silence = tone(2140e6, 0.0, fs, 65536, -190.0);
        const auto iq = m->run({&silence}, log);
        CHECK_NEAR(iq[0].averagePowerDbm(), -25.0, 0.01, "LO leakage: DC offset at I");
        CHECK_NEAR(iq[1].averagePowerDbm(), -25.0, 0.01, "LO leakage: DC offset at Q");
        combiner->setParameter("removeDc", "On");
        CHECK_NEAR(receive(*m, silence).averagePowerDbm() < -150.0 ? 1 : 0, 1, 0, "The combiner removes the DC offset");
        combiner->setParameter("removeDc", "Off");
    }
    {   // IIP2: two tones 2 MHz apart, far from the LO; the product is at 2 P - IIP2 + gain.
        auto m = idealQuadratureMixer(2140.0, 5.0);
        m->setParameter("iip2Dbm", 50.0);
        Signal two = tone(2140e6, 4096 * bin, fs, 65536, -20.0);
        const Signal second = tone(2140e6, 5120 * bin, fs, 65536, -20.0);
        for (std::size_t n = 0; n < two.samples.size(); ++n) two.samples[n] += second.samples[n];
        const Spectrum sp = computeSpectrum(m->run({&two}, log)[0], 16384);
        CHECK_NEAR(tonePowerDbm(sp, 1024 * bin), 2 * -20.0 - 50.0 + 5.0, 0.05, "IIP2: second-order product at I");
    }
    {   // Real passband: the same tone, with the sum product at twice the LO.
        Signal real;
        real.isReal = true;
        real.sampleRateHz = 1000e6;
        const double df = 1000e6 / 16384;
        for (int n = 0; n < 65536; ++n) real.samples.push_back(std::sqrt(2.0 * dbmToWatts(-40.0)) * std::cos(2 * kPi * 1700.0 * n / 16384.0));
        auto m = idealQuadratureMixer(1638 * df / 1e6, 5.0);
        const Spectrum sp = computeSpectrum(receive(*m, real), 16384);
        CHECK_NEAR(tonePowerDbm(sp, 62 * df), -35.0, 0.05, "Real passband: difference product at positive frequency");
        CHECK_NEAR(tonePowerDbm(sp, -62 * df) < -100.0 ? 1 : 0, 1, 0, "Real passband: no image");
        CHECK_NEAR(tonePowerDbm(sp, -(1700 + 1638) * df), -35.0, 0.05, "Real passband: sum product");
    }
    {   // Noise: the measured noise figure of mixer + baseband amplifiers agrees with the cascade table.
        Circuit c;
        Block* s = c.addBlock("Source", {});
        s->setParameter("mode", "Two-tone");
        s->setParameter("centerMHz", 2140.0);
        s->setParameter("tonePowerDbm", -150.0);
        s->setParameter("thermalNoise", "On");
        Block* m = c.addBlock("Quadrature Mixer", {});
        m->setParameter("conversionGainDb", 5.0);
        m->setParameter("noiseFigureDb", 10.0);
        m->setParameter("loLeakageDbm", -200.0);
        Block* iq = c.addBlock("I/Q Combiner", {});
        c.connect(s->id(), m->id());
        for (int port = 0; port < 2; ++port) {
            Block* a = c.addBlock("Amplifier", {});
            a->setParameter("noiseFigureDb", 18.0);
            c.connect(m->id(), port, a->id(), 0);
            c.connect(a->id(), 0, iq->id(), port);
        }
        Block* scope = c.addBlock("Scope", {});
        const Connection* w = c.connect(iq->id(), scope->id());
        const Signal out = runSimulation(c, true).connectionSignals.at(w->id);
        const double measured = out.averagePowerDbm() - 25.0 - wattsToDbm(kT0 * out.sampleRateHz);  // gain 5 + 20 dB
        const CascadeResult table = analyzeCascades(c).front();
        CHECK_NEAR(measured, table.stages.back().cumNoiseFigureDb, 0.05, "Zero-IF noise figure: simulation = cascade table");
        CHECK_NEAR(table.stages.back().cumGainDb, 25.0, 0.01, "Zero-IF cascade gain");
    }
}

static void testPropagation() {
    auto make = [](const char* model, double d) {
        auto b = BlockFactory::create("Path Loss", 1);
        b->setParameter("model", model);
        b->setParameter("distanceM", d);
        return b;
    };
    auto fs = make("Free space (Friis)", 1000.0);
    CHECK_NEAR(static_cast<PathLossBlock*>(fs.get())->lossDbAt(1e9), 92.44, 0.02, "FSPL: 1 km at 1 GHz = 92.44 dB");
    auto hata = make("Okumura-Hata", 5000.0);
    hata->setParameter("txHeightM", 50.0);
    hata->setParameter("rxHeightM", 1.5);
    CHECK_NEAR(static_cast<PathLossBlock*>(hata.get())->lossDbAt(900e6), 146.9, 0.2, "Okumura-Hata urban: 5 km, 900 MHz");
    auto uma = make("3GPP 38.901 UMa", 200.0);
    uma->setParameter("los", "NLOS");
    uma->setParameter("txHeightM", 25.0);
    CHECK_NEAR(static_cast<PathLossBlock*>(uma.get())->lossDbAt(3.5e9), 114.5, 0.2, "3GPP UMa NLOS: 200 m at 3.5 GHz");
    uma->setParameter("los", "LOS");
    CHECK_NEAR(static_cast<PathLossBlock*>(uma.get())->lossDbAt(3.5e9), 89.6, 0.2, "3GPP UMa LOS: 200 m at 3.5 GHz");
    auto cost = make("COST 231-Hata", 2000.0);
    cost->setParameter("txHeightM", 30.0);
    CHECK_NEAR(static_cast<PathLossBlock*>(cost.get())->lossDbAt(1800e6) > static_cast<PathLossBlock*>(fs.get())->lossDbAt(1800e6) ? 1 : 0, 1, 0,
               "COST 231 is lossier than free space");
    auto twoRay = make("Two-ray ground", 5000.0);
    twoRay->setParameter("txHeightM", 30.0);
    twoRay->setParameter("rxHeightM", 2.0);
    CHECK_NEAR(static_cast<PathLossBlock*>(twoRay.get())->lossDbAt(900e6), 40 * std::log10(5000.0) - 20 * std::log10(60.0), 0.01,
               "Two-ray: 40 log d - 20 log(ht hr) beyond the crossover");
    auto outOfRange = make("Okumura-Hata", 5000.0);
    CHECK_NEAR(static_cast<PathLossBlock*>(outOfRange.get())->validityNote(3.5e9).isEmpty() ? 1 : 0, 0, 0, "Out-of-range use is flagged");

    // A complete link: Tx power -10 dBm, 10 dBi at both ends, 1 km free space at 2140 MHz.
    Circuit c;
    Block* src = c.addBlock("Source", {});
    src->setParameter("thermalNoise", "Off");  // signal level only
    Block* tx = c.addBlock("Antenna", {});
    Block* ch = c.addBlock("Path Loss", {});
    Block* rx = c.addBlock("Antenna", {});
    Block* scope = c.addBlock("Scope", {});
    tx->setParameter("gainDbi", 10.0);
    rx->setParameter("gainDbi", 10.0);
    ch->setParameter("distanceM", 1000.0);
    c.connect(src->id(), tx->id());
    c.connect(tx->id(), ch->id());
    c.connect(ch->id(), rx->id());
    const Connection* w = c.connect(rx->id(), scope->id());
    const SimulationResult r = runSimulation(c, true);
    CHECK_NEAR(r.connectionSignals.at(w->id).averagePowerDbm(), -10.0 + 10 - 99.05 + 10, 0.15, "Friis link budget through antennas");
}

static void testAdc() {
    auto adc = BlockFactory::create("ADC", 1);
    adc->setParameter("bits", 10);
    adc->setParameter("fullScaleDbm", 0.0);
    QStringList log;
    const Signal full = tone(1e9, 1.234567e6, 100e6, 1 << 16, 0.0);   // exactly full scale
    const Signal q = adc->run({&full}, log).front();
    double noise = 0.0;
    for (std::size_t i = 0; i < full.samples.size(); ++i) noise += std::norm(q.samples[i] - full.samples[i]);
    noise /= static_cast<double>(full.samples.size());
    CHECK_NEAR(10 * std::log10(full.averagePowerWatts() / noise), 6.02 * 10 + 1.76, 0.6, "ADC: SQNR = 6.02 N + 1.76 dB");
    const Signal hot = tone(1e9, 1.234567e6, 100e6, 4096, 6.0);
    log.clear();
    adc->run({&hot}, log);
    bool warned = false;
    for (const QString& l : log) warned = warned || l.contains("clipped");
    CHECK_NEAR(warned ? 1 : 0, 1, 0, "ADC reports clipping");
}

/// The ADC with its own sampling rate: aliasing, and noise over 0..Fs/2.
static void testAdcSampling() {
    auto adc = BlockFactory::create("ADC", 1);
    adc->setParameter("bits", 24);
    adc->setParameter("fullScaleDbm", 0.0);
    adc->setParameter("samplingRateMHz", 400.0);
    QStringList log;
    // Input frequency -> where it must appear with Fs = 400 MS/s.
    for (const auto& [f, alias] : std::vector<std::pair<double, double>>{{103, 103}, {297, 103}, {503, 103}, {703, 97}, {3603, 3}}) {
        const Signal in = tone((f - 3.0) * 1e6, 3e6, 30.72e6, 1 << 15, -10.0);
        const Signal out = adc->run({&in}, log).front();
        // Compare with the cosine itself, away from the ends of the interpolation.
        double error = 0.0;
        const std::size_t from = 1000, to = out.samples.size() - 1000;
        for (std::size_t n = from; n < to; ++n) {
            const double ideal = std::sqrt(2.0 * dbmToWatts(-10.0)) * std::cos(2.0 * kPi * std::fmod(f / 400.0 * static_cast<double>(n), 1.0));
            error = std::max(error, std::abs(out.samples[n].real() - ideal));
        }
        CHECK_NEAR(error / std::sqrt(2.0 * dbmToWatts(-10.0)), 0.0, 1e-3, "Sampled waveform = cosine at the sampling instants");
        const Spectrum s = computeSpectrum(out, 4096);
        CHECK_NEAR(s.freqHz[peakBin(s)] / 1e6, alias, 0.1, "Aliased frequency");
        CHECK_NEAR(adc->translatedFrequency(f * 1e6) / 1e6, alias, 1e-6, "translatedFrequency() agrees");
    }
    {   // A real waveform folds too.
        Signal real;
        real.isReal = true;
        real.sampleRateHz = 2e9;
        for (int n = 0; n < 1 << 16; ++n) real.samples.push_back(0.01 * std::cos(2.0 * kPi * std::fmod(503.0 / 2000.0 * n, 1.0)));
        const Signal out = adc->run({&real}, log).front();
        const Spectrum s = computeSpectrum(out, 4096);
        CHECK_NEAR(s.freqHz[peakBin(s)] / 1e6, 103, 0.1, "Real passband signal: aliased frequency");
    }
    {   // I + jQ at baseband stays complex.
        const Signal in = tone(0.0, -3e6, 30.72e6, 1 << 15, -10.0);
        const Signal out = adc->run({&in}, log).front();
        const Spectrum s = computeSpectrum(out, 4096);
        CHECK_NEAR(out.isReal ? 1 : 0, 0, 0, "A signal without carrier is sampled in I and Q");
        CHECK_NEAR(s.freqHz[peakBin(s)] / 1e6, -3, 0.1, "... and keeps the sign of its frequency");
    }
    {   // The quantization noise agrees with the noise figure.
        const Signal in = tone(500e6, 1.2345e6, 30.72e6, 1 << 16, -1.0);
        const Signal ideal = adc->run({&in}, log).front();
        adc->setParameter("bits", 10);
        const Signal out = adc->run({&in}, log).front();
        double noise = 0.0;
        for (std::size_t n = 0; n < out.samples.size(); ++n) noise += std::norm(out.samples[n] - ideal.samples[n]);
        noise /= static_cast<double>(out.samples.size());
        const double factor = 1.0 + noise / (kT0 * 200e6);
        CHECK_NEAR(adc->noiseFigureDb(0), 10.0 * std::log10(factor), 0.2, "Noise figure of the ADC = its simulated quantization noise");
        const double narrow = adc->noiseFigureDb(0);
        adc->setParameter("samplingRateMHz", 800.0);
        CHECK_NEAR(narrow - adc->noiseFigureDb(0), 3.01, 0.01, "Twice the sampling rate: 3 dB less noise density");
        adc->setParameter("samplingRateMHz", 0.0);
        CHECK_NEAR(adc->noiseFigureDb(0), 0.0, 0.0, "Without a sampling rate the noise figure is not known");
    }
}

/// Simulated noise behind a combiner with one input connected = its loss in the cascade table.
static void testCombinerNoise() {
    Circuit c;
    Block* s = c.addBlock("Source", {});
    s->setParameter("powerDbm", -150.0);
    Block* sum = c.addBlock("Combiner", {});
    Block* amplifier = c.addBlock("Amplifier", {});
    c.connect(s->id(), sum->id());
    c.connect(sum->id(), amplifier->id());
    const int wire = c.connect(amplifier->id(), c.addBlock("Scope", {})->id())->id;
    const Signal out = runSimulation(c, true).connectionSignals.at(wire);
    const CascadeStage table = analyzeCascades(c).front().stages.back();
    CHECK_NEAR(out.averagePowerDbm() - table.cumGainDb - wattsToDbm(kT0 * out.sampleRateHz), table.cumNoiseFigureDb, 0.05,
               "Combiner: simulated noise = noise figure of the cascade table");
}

static void testSimulatedBandwidth() {
    // Mean noise density of a spectrum between two frequencies, in dBm/Hz.
    auto density = [](const Signal& signal, double from, double to) {
        const Spectrum s = computeSpectrum(signal, 8192);
        double sum = 0.0;
        int count = 0;
        for (std::size_t i = 0; i < s.freqHz.size(); ++i) {
            if (s.freqHz[i] < from || s.freqHz[i] > to) continue;
            sum += dbmToWatts(s.powerDbm[i]);
            ++count;
        }
        return wattsToDbm(sum / count / s.binWidthHz);
    };
    auto source = [](Circuit& c, double centerMHz) {
        Block* s = c.addBlock("Source", {});
        s->setParameter("mode", "Two-tone");
        s->setParameter("centerMHz", centerMHz);
        s->setParameter("tonePowerDbm", -100.0);
        return s;
    };
    const double floor = wattsToDbm(kT0);
    {   // Two carriers: noise also between them and beyond.
        Circuit c;
        Block *a = source(c, 2100), *b = source(c, 2200);
        Block* sum = c.addBlock("Combiner", {});
        sum->setParameter("excessLossDb", 0.0);
        c.connect(a->id(), 0, sum->id(), 0);
        c.connect(b->id(), 0, sum->id(), 1);
        const int wire = c.connect(sum->id(), c.addBlock("Scope", {})->id())->id;
        const Signal narrow = runSimulation(c, true).connectionSignals.at(wire);
        CHECK_NEAR(narrow.sampleRateHz / 1e6, 130.72, 0.01, "Automatic: the windows of the sources");
        CHECK_NEAR(density(narrow, 2140e6, 2160e6), floor, 0.3, "The combiner adds the noise between them");
        CHECK_NEAR(density(narrow, 2102e6, 2112e6), floor, 0.3, "... and where only one source has noise");
        b->setParameter("thermalNoise", "Off");
        CHECK_NEAR(density(runSimulation(c, true).connectionSignals.at(wire), 2190e6, 2198e6), floor, 0.3, "... and that of an input without noise");
        b->setParameter("thermalNoise", "On");
        c.setSimulatedBandwidthHz(500e6);
        const Signal wide = runSimulation(c, true).connectionSignals.at(wire);
        CHECK_NEAR(wide.sampleRateHz / 1e6, 500, 1e-6, "Simulated bandwidth of 500 MHz");
        CHECK_NEAR(wide.centerFreqHz / 1e6, 2150, 1e-6, "... centred on the sources");
        CHECK_NEAR(density(wide, 2140e6, 2160e6), floor, 0.3, "Noise floor between the carriers");
        CHECK_NEAR(density(wide, 1910e6, 2050e6), floor, 0.3, "Noise floor below the carriers");
        const Spectrum s = computeSpectrum(wide, 65536);
        CHECK_NEAR(s.powerDbm[nearestBin(s, 2099.5e6)] - s.powerDbm[nearestBin(s, 2200.5e6)], 0.0, 1.5, "Both sources keep their place");

        Circuit copy;
        copy.fromJson(c.toJson(), nullptr);
        CHECK_NEAR(copy.simulatedBandwidthHz(), 500e6, 1e-3, "The bandwidth is saved with the circuit");
        c.setSimulatedBandwidthHz(50e6);
        CHECK_NEAR(runSimulation(c, true).connectionSignals.at(wire).sampleRateHz / 1e6, 130.72, 0.01, "A value too small for the sources is widened");
        c.setSimulatedBandwidthHz(100e9);
        CHECK_NEAR(runSimulation(c, true).log.filter("ERROR").size(), 2, 0, "A bandwidth that does not fit in memory is refused");
    }
    {   // Out-of-band noise folds in the ADC: 1000 MHz of noise into 200 MHz.
        Circuit c;
        Block* s = source(c, 450);
        Block* adc = c.addBlock("ADC", {});
        adc->setParameter("bits", 24);
        adc->setParameter("fullScaleDbm", -60.0);
        adc->setParameter("samplingRateMHz", 400.0);
        c.connect(s->id(), adc->id());
        const int wire = c.connect(adc->id(), c.addBlock("Scope", {})->id())->id;
        c.setSimulatedBandwidthHz(1000e6);
        const SimulationResult r = runSimulation(c, true);
        CHECK_NEAR(r.log.first().contains("0.0 - 1000.0 MHz") ? 1 : 0, 1, 0, "The window does not go below 0 Hz");
        CHECK_NEAR(density(r.connectionSignals.at(wire), 80e6, 120e6), floor + 10.0 * std::log10(5.0), 0.3, "Noise of five Nyquist zones folds together");
        // An anti-aliasing filter leaves that of one.
        Block* filter = c.addBlock("Filter", {});
        filter->setParameter("response", "Band-pass");
        filter->setParameter("centerMHz", 500.0);
        filter->setParameter("bandwidthMHz", 120.0);
        filter->setParameter("order", 7);
        filter->setParameter("insertionLossDb", 0.0);
        c.removeConnection(c.connections().front().id);
        c.connect(s->id(), filter->id());
        c.connect(filter->id(), adc->id());
        CHECK_NEAR(density(runSimulation(c, true).connectionSignals.at(wire), 90e6, 110e6), floor, 0.5, "With a filter: one zone");
    }
    {   // Behind a mixer the sources have windows of their own.
        Circuit c;
        Block *low = source(c, 70), *high = source(c, 2570);
        Block* mixer = c.addBlock("Mixer", {});
        mixer->setParameter("loMHz", 2500.0);
        mixer->setParameter("mode", "Sum (up: RF + LO)");
        Block* sum = c.addBlock("Combiner", {});
        c.connect(low->id(), mixer->id());
        c.connect(mixer->id(), 0, sum->id(), 0);
        c.connect(high->id(), 0, sum->id(), 1);
        const int wire = c.connect(sum->id(), c.addBlock("Scope", {})->id())->id;
        c.setSimulatedBandwidthHz(140e6);
        const Signal out = runSimulation(c, true).connectionSignals.at(wire);
        CHECK_NEAR(out.sampleRateHz / 1e6, 140, 0.01, "Sources on both sides of a mixer do not share a window");
    }
}

/// EVM at the end of a chain of blocks behind an LTE 20 MHz source at 2140 MHz.
static void testEvm() {
    using Settings = std::vector<std::pair<const char*, QVariant>>;
    struct Chain {
        Circuit circuit;
        Block* last = nullptr;
        Block* add(const char* type, const Settings& settings) {
            Block* b = circuit.addBlock(type, {});
            for (const auto& [key, value] : settings) b->setParameter(key, value);
            if (last) circuit.connect(last->id(), b->id());
            return last = b;
        }
        ScopeEvm measure(const Settings& settings = {}) {
            Block* scope = add("Scope", {{"channelPreset", "LTE 20 MHz"}, {"evm", "On"}});
            for (const auto& [key, value] : settings) scope->setParameter(key, value);
            const int wire = circuit.connections().back().id;
            return measureScopeEvm(circuit, scope->id(), runSimulation(circuit, true).connectionSignals.at(wire));
        }
    };
    const Settings quiet = {{"powerDbm", -20.0}, {"thermalNoise", "Off"}, {"symbols", 20}};
    auto db = [](const ScopeEvm& e) { return e.valid ? e.result.evmDb() : 99.0; };
    {
        Chain c;
        c.add("Source", quiet);
        const ScopeEvm e = c.measure();
        CHECK_NEAR(db(e) < -55.0 ? 1 : 0, 1, 0, "EVM of the source itself is negligible");
        CHECK_NEAR(e.sourceName == "Source 1" && e.result.qamOrder == 64 && e.result.points.size() > 1000 ? 1 : 0, 1, 0, "The source is recognized");
    }
    {   // Noise: EVM = -SNR. 1200 subcarriers of 15 kHz at 290 K.
        Chain c;
        c.add("Source", {{"powerDbm", -75.0}, {"symbols", 40}});
        c.add("Amplifier", {{"gainDb", 20.0}, {"noiseFigureDb", 6.0}});
        CHECK_NEAR(db(c.measure()), -(-75.0 - 6.0 - wattsToDbm(kT0 * 18e6)), 0.15, "EVM = -SNR with thermal noise");
    }
    {   // A filter, a mirrored IF, an ADC that samples below the IF, and another window: nothing of this is an error.
        Chain c;
        c.add("Source", quiet);
        c.add("Filter", {{"response", "Band-pass"}, {"centerMHz", 2140.0}, {"bandwidthMHz", 30.0}, {"order", 5}});
        c.add("Mixer", {{"loMHz", 2640.0}, {"iip3Dbm", 60.0}, {"ip1dBDbm", 50.0}});
        c.add("ADC", {{"bits", 16}, {"fullScaleDbm", -15.0}, {"samplingRateMHz", 400.0}});
        const ScopeEvm e = c.measure({{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 100.0}});
        CHECK_NEAR(db(e) < -48.0 ? 1 : 0, 1, 0, "Filter, high-side LO and IF sampling do not add EVM");
    }
    {   // I/Q imbalance: every subcarrier gets the image of its mirror image.
        Chain c;
        c.add("Source", quiet);
        Block* mixer = c.add("Quadrature Mixer", {{"loMHz", 2140.0}, {"gainImbalanceDb", 0.5}, {"phaseImbalanceDeg", 3.0}, {"iip3Dbm", 60.0}, {"ip1dBDbm", 50.0}, {"loLeakageDbm", -200.0}, {"iip2Dbm", 200.0}});
        Block* iq = c.circuit.addBlock("I/Q Combiner", {});
        c.circuit.connect(mixer->id(), 0, iq->id(), 0);
        c.circuit.connect(mixer->id(), 1, iq->id(), 1);
        c.last = iq;
        CHECK_NEAR(db(c.measure()), -28.1, 0.4, "EVM from the I/Q imbalance = image rejection");
    }
    {   // Compression.
        double previous = -99.0;
        for (double power : {-20.0, -10.0, -5.0}) {
            Chain c;
            c.add("Source", {{"powerDbm", power}, {"thermalNoise", "Off"}, {"symbols", 20}});
            c.add("Amplifier", {});
            const double evm = db(c.measure());
            CHECK_NEAR(evm > previous + 5.0 ? 1 : 0, 1, 0, "EVM rises when the amplifier is driven harder");
            previous = evm;
        }
    }
    {   // Which source is received, and what happens without one.
        Chain c;
        Block* wanted = c.add("Source", quiet);
        Block* sum = c.add("Combiner", {});
        Block* blocker = c.circuit.addBlock("Source", {});
        for (const auto& [key, value] : quiet) blocker->setParameter(key, value);
        blocker->setParameter("powerDbm", 0.0);
        c.circuit.connect(blocker->id(), 0, sum->id(), 1);
        CHECK_NEAR(c.measure().sourceName == blocker->name() ? 1 : 0, 1, 0, "The stronger source in the channel is the one received");
        wanted->setParameter("preset", "LTE 10 MHz");
        blocker->setParameter("preset", "LTE 10 MHz");
        c.last = sum;
        CHECK_NEAR(!c.measure().valid && c.measure().message.contains("no LTE 20 MHz source") ? 1 : 0, 1, 0, "Another waveform is reported");
    }
    for (const QString& preset : OfdmPresets::names()) {  // every waveform, also without oversampling
        for (const char* oversampling : {"1", "4"}) {
            Chain c;
            c.add("Source", {{"preset", preset}, {"thermalNoise", "Off"}, {"symbols", 8}, {"oversampling", oversampling}});
            const double evm = db(c.measure({{"channelPreset", preset}}));
            CHECK_NEAR(evm < -40.0 ? 1 : 0, 1, 0, qPrintable(QString("EVM of %1, oversampling %2 (%3 dB)").arg(preset, oversampling).arg(evm, 0, 'f', 1)));
        }
    }
}

static void testPhaseNoise() {
    const PhaseNoise noise{-120.0, 100e3};
    CHECK_NEAR(10 * std::log10(noise.density(1e6)), -120.0, 1e-9, "Phase noise at 1 MHz = parameter");
    CHECK_NEAR(10 * std::log10(noise.density(10e6)), -140.0, 0.1, "... 20 dB per decade lower at 10 MHz");
    CHECK_NEAR(10 * std::log10(noise.density(0.0)), -99.96, 0.01, "... and flat inside the loop");

    // A carrier through a mixer: level of the sidebands.
    auto mixer = BlockFactory::create("Mixer", 3);
    mixer->setParameter("loMHz", 2000.0);
    mixer->setParameter("phaseNoiseDbcHz", -100.0);
    QStringList log;
    const Signal carrier = tone(2100e6, 0.0, 50e6, 1 << 20, -20.0);
    const Spectrum s = computeSpectrum(mixer->run({&carrier}, log).front(), 4096);
    auto level = [&](double from, double to) {  // mean density relative to the carrier, in dBc/Hz
        double sum = 0.0;
        int count = 0;
        for (std::size_t i = 0; i < s.freqHz.size(); ++i) {
            if (s.freqHz[i] < 100e6 + from || s.freqHz[i] > 100e6 + to) continue;
            sum += dbmToWatts(s.powerDbm[i]);
            ++count;
        }
        return wattsToDbm(sum / count / s.binWidthHz) + 27.0;  // the carrier has -27 dBm after the mixer
    };
    CHECK_NEAR(level(0.95e6, 1.05e6), -100.0, 0.7, "Simulated sidebands at 1 MHz");
    CHECK_NEAR(level(-10.5e6, -9.5e6), -120.0, 0.5, "Simulated sidebands at -10 MHz");
    Signal quiet = carrier;
    quiet.phaseNoiseEnabled = false;
    CHECK_NEAR(mixer->run({&quiet}, log).front().phaseNoiseEnabled ? 1 : 0, 0, 0, "The flag of a signal without phase noise is kept");

    // EVM of a zero-IF receiver: the phase error, less the part that is common to a symbol.
    for (const auto& [loop, expected] : std::vector<std::pair<double, double>>{{300e3, 1.0}, {100.0, 0.3}}) {
        Circuit c;
        Block* source = c.addBlock("Source", {});
        source->setParameter("thermalNoise", "Off");
        source->setParameter("powerDbm", -30.0);
        Block* iq = c.addBlock("Quadrature Mixer", {});
        for (const auto& [key, value] : std::vector<std::pair<const char*, double>>{{"gainImbalanceDb", 0}, {"phaseImbalanceDeg", 0}, {"loLeakageDbm", -200}, {"iip2Dbm", 200},
                                                                                    {"phaseNoiseDbcHz", -100}, {"loopBandwidthKHz", loop / 1e3}}) iq->setParameter(key, value);
        Block* sum = c.addBlock("I/Q Combiner", {});
        Block* scope = c.addBlock("Scope", {});
        scope->setParameter("channelPreset", "LTE 20 MHz");
        scope->setParameter("evm", "On");
        c.connect(source->id(), iq->id());
        c.connect(iq->id(), 0, sum->id(), 0);
        c.connect(iq->id(), 1, sum->id(), 1);
        const int wire = c.connect(sum->id(), scope->id())->id;
        const ScopeEvm evm = measureScopeEvm(c, scope->id(), runSimulation(c, true).connectionSignals.at(wire));
        const double rms = PhaseNoise{-100.0, loop}.rmsRadians();
        if (expected == 1.0) CHECK_NEAR(evm.result.evm / rms, 1.0, 0.06, "Wide loop: EVM = phase error");
        else CHECK_NEAR(evm.result.evm / rms < expected ? 1 : 0, 1, 0, "Slow phase errors are corrected in every symbol");
    }
}

static void testSweep() {
    Circuit c;
    Block* source = c.addBlock("Source", {});
    source->setParameter("symbols", 10);
    Block* amplifier = c.addBlock("Amplifier", {});
    Block* scope = c.addBlock("Scope", {});
    scope->setParameter("channelPreset", "LTE 20 MHz");
    scope->setParameter("evm", "On");
    c.connect(source->id(), amplifier->id());
    c.connect(amplifier->id(), scope->id());
    const QJsonObject before = c.toJson();
    auto curve = [](const SweepResult& r, SweepQuantity q) {
        for (const SweepCurve& s : r.curves) if (s.quantity == q) return s;
        return SweepCurve{};
    };
    const SweepResult power = runParameterSweep(c, {source->id(), "powerDbm", -40.0, 0.0, 5}, 8192);
    const SweepCurve channel = curve(power, SweepQuantity::ChannelPower), evm = curve(power, SweepQuantity::Evm), aclr = curve(power, SweepQuantity::Aclr);
    CHECK_NEAR(channel.x.size() == 5 && channel.x[1] == -30.0 && channel.x[4] == 0.0 ? 1 : 0, 1, 0, "Sweep: the values of the parameter");
    CHECK_NEAR(channel.y[1] - channel.y[0], 10.0, 0.02, "Sweep: the output follows the input at low power");
    CHECK_NEAR(channel.y[4] - channel.y[3] < 9.5 ? 1 : 0, 1, 0, "... and is compressed at high power");
    CHECK_NEAR(evm.y[4] > 5.0 * evm.y[1] && aclr.y[4] < aclr.y[1] - 5.0 ? 1 : 0, 1, 0, "... where EVM and ACLR get worse");
    CHECK_NEAR(c.toJson() == before ? 1 : 0, 1, 0, "The schematic is not changed");

    const SweepResult gain = runParameterSweep(c, {amplifier->id(), "gainDb", 10.0, 30.0, 3}, 8192);
    CHECK_NEAR(curve(gain, SweepQuantity::Gain).y[2], 30.0, 1e-6, "Sweep: gain of the cascade table");
    CHECK_NEAR(static_cast<double>(runParameterSweep(c, {amplifier->id(), "gainDb", 10.0, 30.0, 5}, 8192, [](int i) { return i < 2; }).curves.front().x.size()), 2, 0,
               "A stopped sweep keeps its points");
    CHECK_NEAR(static_cast<double>(sweepValues(c, {source->id(), "symbols", 1, 5, 11}).size()), 5, 0, "Whole numbers are not repeated");
    bool refused = false;
    try { sweepValues(c, {source->id(), "preset", 1, 5, 11}); } catch (const std::exception&) { refused = true; }
    CHECK_NEAR(refused ? 1 : 0, 1, 0, "Only numbers can be swept");
}

static void testCascade() {
    Circuit c;
    Block* src = c.addBlock("Source", {});
    Block* a1 = c.addBlock("Attenuator", {});
    Block* amp = c.addBlock("Amplifier", {});
    Block* a2 = c.addBlock("Attenuator", {});
    Block* scope = c.addBlock("Scope", {});
    a1->setParameter("lossDb", 3.0);
    amp->setParameter("gainDb", 20.0);
    amp->setParameter("noiseFigureDb", 2.0);
    amp->setParameter("oip3Dbm", 31.0);
    a2->setParameter("lossDb", 6.0);
    c.connect(src->id(), a1->id());
    c.connect(a1->id(), amp->id());
    c.connect(amp->id(), a2->id());
    c.connect(a2->id(), scope->id());
    const auto results = analyzeCascades(c);
    CHECK_NEAR(static_cast<double>(results.size()), 1, 0, "One cascade per scope");
    const CascadeStage& last = results.front().stages.back();
    CHECK_NEAR(last.cumGainDb, 11.0, 0.01, "Cascade: cumulative gain");
    CHECK_NEAR(last.cumNoiseFigureDb, 5.09, 0.05, "Cascade: Friis noise figure");
    CHECK_NEAR(last.cumOip3Dbm, 25.0, 0.05, "Cascade: output IP3 behind a 6 dB pad");
    CHECK_NEAR(results.front().inputNoiseDbmPerHz, -174.0 + 5.09, 0.06, "Cascade: input noise floor");
}

/// Blocks with several ports count with the gain and the noise of the path that the signal takes.
static void testCascadeThroughMultiports() {
    struct Result { CascadeStage first, last; double simulated; };
    // Source(s) -> block (from input `in` to output `out`) -> amplifier -> scope.
    auto run = [](const char* type, int in, int out, bool secondSource) {
        Circuit c;
        auto source = [&] {
            Block* s = c.addBlock("Source", {});
            s->setParameter("mode", "Two-tone");
            s->setParameter("centerMHz", 990.0);
            s->setParameter("tonePowerDbm", -150.0);
            return s;
        };
        Block* s = source();
        Block* b = c.addBlock(type, {});
        Block* amp = c.addBlock("Amplifier", {});
        Block* scope = c.addBlock("Scope", {});
        amp->setParameter("noiseFigureDb", 2.0);
        c.connect(s->id(), 0, b->id(), in);
        if (secondSource) c.connect(source()->id(), 0, b->id(), 1 - in);
        c.connect(b->id(), out, amp->id(), 0);
        const int wire = c.connect(amp->id(), scope->id())->id;
        const CascadeResult r = analyzeCascades(c).front();
        const Signal x = runSimulation(c, true).connectionSignals.at(wire);
        return Result{r.stages.front(), r.stages.back(), x.averagePowerDbm() - r.stages.back().cumGainDb - wattsToDbm(kT0 * x.sampleRateHz)};
    };
    for (const int port : {0, 1}) {
        const Result splitter = run("Splitter", 0, port, false);
        CHECK_NEAR(splitter.first.spec.noiseFigureDb, 3.31, 0.01, "Cascade: noise figure of a splitter = its loss");
        CHECK_NEAR(splitter.last.cumNoiseFigureDb, 3.31 + 2.0, 0.01, "... in front of an amplifier");
        CHECK_NEAR(splitter.simulated, splitter.last.cumNoiseFigureDb, 0.05, "... as in the simulation");
    }
    const Result through = run("Coupler", 0, 0, false), coupled = run("Coupler", 0, 1, false);
    CHECK_NEAR(through.last.cumNoiseFigureDb, 0.24 + 2.0, 0.01, "Cascade: through path of a coupler");
    CHECK_NEAR(coupled.first.cumGainDb, -20.0, 0.01, "Cascade: gain of the coupled path");
    CHECK_NEAR(coupled.last.cumNoiseFigureDb, 22.0, 0.01, "... and its noise figure");
    CHECK_NEAR(coupled.simulated, 22.0, 0.05, "... as in the simulation");
    const Result low = run("Diplexer", 0, 0, false), high = run("Diplexer", 0, 1, false);
    CHECK_NEAR(low.first.spec.noiseFigureDb, -low.first.spec.gainDb, 1e-9, "Cascade: noise figure of a diplexer = its loss");
    CHECK_NEAR(high.first.spec.noiseFigureDb > low.first.spec.noiseFigureDb ? 1 : 0, 1, 0, "... to the output that the signal uses");
    const Result combiner = run("Combiner", 1, 0, true);
    CHECK_NEAR(combiner.last.cumNoiseFigureDb, 3.31 + 2.0, 0.01, "Cascade: noise figure of a combiner = its loss");
}

static void testNoiseFigureAnalyzer() {
    // Pad, LNA, mixer and IF amplifier between two ports; returns the last block.
    auto receiver = [](Circuit& c, const Pin& from) {
        Block* pad = c.addBlock("Attenuator", {});
        Block* lna = c.addBlock("Amplifier", {});
        Block* mixer = c.addBlock("Mixer", {});
        Block* ifa = c.addBlock("Amplifier", {});
        pad->setParameter("lossDb", 3.0);
        lna->setParameter("gainDb", 12.0);
        lna->setParameter("noiseFigureDb", 2.0);
        mixer->setParameter("noiseFigureDb", 9.0);
        ifa->setParameter("noiseFigureDb", 6.0);
        c.join(from, {pad->id(), false, 0});
        c.connect(pad->id(), lna->id());
        c.connect(lna->id(), mixer->id());
        c.connect(mixer->id(), ifa->id());
        return Pin{ifa->id(), true, 0};
    };
    auto db = [](double x) { return std::pow(10.0, x / 10.0); };
    const double friis = 3.0 + 10 * std::log10(db(2) + (db(9) - 1) / db(12) + (db(6) - 1) / db(12 - 7));

    for (const bool swapped : {false, true}) {
        Circuit c;
        Block* nfa = c.addBlock("Noise Figure Analyzer", {});
        const Pin port1{nfa->id(), true, 0}, port2{nfa->id(), false, 0};
        const Pin out = receiver(c, swapped ? port2 : port1);
        CHECK_NEAR(c.join(out, swapped ? port1 : port2) ? 1 : 0, 1, 0, "The noise figure analyzer is wired in either direction");
        const NoiseAnalysisResult r = runNoiseAnalysis(c);
        CHECK_NEAR(r.sweeps.size() == 1 && r.sweeps[0].freqHz.size() == 201 ? 1 : 0, 1, 0, "One noise sweep");
        CHECK_NEAR(r.sweeps[0].noiseFigureDb[100], friis, 1e-6, "Measured noise figure = Friis formula");
        CHECK_NEAR(r.sweeps[0].gainDb[100], -3.0 + 12 - 7 + 20, 1e-6, "Measured gain");
        CHECK_NEAR(runNetworkAnalysis(c).log.isEmpty() ? 1 : 0, 1, 0, "No complaint about a missing network analyzer");
    }
    {   // The same receiver in the time domain and in the cascade table.
        Circuit c;
        Block* s = c.addBlock("Source", {});
        s->setParameter("mode", "Two-tone");
        s->setParameter("centerMHz", 2140.0);
        s->setParameter("tonePowerDbm", -150.0);
        const Pin out = receiver(c, {s->id(), true, 0});
        Block* scope = c.addBlock("Scope", {});
        const int wire = c.join(out, {scope->id(), false, 0})->id;
        const Signal signal = runSimulation(c, true).connectionSignals.at(wire);
        CHECK_NEAR(signal.averagePowerDbm() - 22.0 - wattsToDbm(kT0 * signal.sampleRateHz), friis, 0.05, "Simulated noise agrees with the noise figure analyzer");
        CHECK_NEAR(analyzeCascades(c).front().stages.back().cumNoiseFigureDb, friis, 1e-6, "... and so does the cascade table");
    }
    // One block between the ports, seen from output `port`.
    auto measure = [](const char* type, int port, double startMHz, double stopMHz, const std::vector<std::pair<const char*, QVariant>>& parameters) {
        Circuit c;
        Block* nfa = c.addBlock("Noise Figure Analyzer", {});
        nfa->setParameter("startMHz", startMHz);
        nfa->setParameter("stopMHz", stopMHz);
        nfa->setParameter("points", 2);
        Block* b = c.addBlock(type, {});
        for (const auto& [key, value] : parameters) b->setParameter(key, value);
        c.connect(nfa->id(), b->id());
        c.connect(b->id(), port, nfa->id(), 0);
        return runNoiseAnalysis(c).sweeps.at(0);
    };
    const NoiseSweep filter = measure("Filter", 0, 2140, 2180, {{"insertionLossDb", 1.0}});
    CHECK_NEAR(filter.noiseFigureDb[0], 1.0, 0.01, "Filter: noise figure = insertion loss in the passband");
    CHECK_NEAR(filter.noiseFigureDb[1], -filter.gainDb[1], 1e-9, "... and = attenuation outside it");
    CHECK_NEAR(measure("Splitter", 1, 2100, 2200, {}).noiseFigureDb[0], 3.31, 0.01, "Splitter: noise figure = loss of the path");
    CHECK_NEAR(measure("Coupler", 1, 2100, 2200, {}).noiseFigureDb[0], 20.0, 0.01, "Coupler: noise figure of the coupled path");
    CHECK_NEAR(measure("Tilt", 0, 2100, 2200, {{"gainStopDb", 5.0}}).noiseFigureDb[0], 0.0, 1e-9, "Passive blocks never have a negative noise figure");
    CHECK_NEAR(noiseTemperatureK(3.0103), 290.0, 0.01, "3 dB is a noise temperature of 290 K");

    Circuit open;
    open.addBlock("Noise Figure Analyzer", {});
    const NoiseAnalysisResult none = runNoiseAnalysis(open);
    CHECK_NEAR(none.sweeps.empty() && none.log.join(' ').contains("no path") ? 1 : 0, 1, 0, "An unconnected analyzer is reported");
}

static void testInterceptMeter() {
    // A device made of the given blocks, measured at 2140 MHz.
    struct Bench {
        Circuit circuit;
        Block* meter = circuit.addBlock("Intercept Point Meter", {});
        Block* last = nullptr;
        Block* add(const char* type, const std::vector<std::pair<const char*, QVariant>>& parameters, int inPort = 0) {
            Block* b = circuit.addBlock(type, {});
            for (const auto& [key, value] : parameters) b->setParameter(key, value);
            circuit.connect(last ? last->id() : meter->id(), 0, b->id(), inPort);
            return last = b;
        }
        InterceptAnalysisResult run() {
            circuit.join({last->id(), true, 0}, {meter->id(), false, 0});
            return runInterceptAnalysis(circuit);
        }
    };
    auto oip = [](const InterceptAnalysisResult& r, int n) {
        const InterceptResult::Order* o = r.results.empty() ? nullptr : r.results.front().order(n);
        return o ? o->oipDbm : std::nan("");
    };
    const std::vector<std::pair<const char*, QVariant>> first = {{"gainDb", 18.0}, {"op1dBDbm", 12.0}, {"oip3Dbm", 24.0}, {"oip2Dbm", 40.0}};
    const std::vector<std::pair<const char*, QVariant>> second = {{"gainDb", 20.0}, {"op1dBDbm", 20.0}, {"oip3Dbm", 31.0}, {"oip2Dbm", 55.0}};
    {
        Bench b;
        b.add("Amplifier", second);
        const InterceptAnalysisResult r = b.run();
        CHECK_NEAR(r.results.at(0).gainDb, 20.0, 0.01, "Meter: gain of an amplifier");
        CHECK_NEAR(oip(r, 3), 31.0, 0.05, "Meter: OIP3 = parameter of the amplifier");
        CHECK_NEAR(r.results.at(0).order(3)->iipDbm, 11.0, 0.05, "Meter: IIP3 = OIP3 - gain");
        CHECK_NEAR(r.results.at(0).order(3)->productDbm, -10.0 - 2.0 * 41.0, 0.1, "Meter: level of the third-order product");
        CHECK_NEAR(oip(r, 2), 55.0, 0.05, "Meter: OIP2 = parameter of the amplifier");
        // The model has c5 such that the gain drops 1 dB at P1dB; 3 f2 - 2 f1 then has the amplitude c5 e^5.
        const double ip1 = dbmToWatts(1.0), c5 = (dbToAmplitudeRatio(-1.0) - 1.0 + ip1 / dbmToWatts(11.0)) / (ip1 * ip1);
        CHECK_NEAR(oip(r, 5), 20.0 + wattsToDbm(1.0 / std::sqrt(std::abs(c5))), 0.05, "Meter: OIP5 from the fifth-order coefficient");
        CHECK_NEAR(r.results.at(0).order(7) ? 1 : 0, 0, 0, "No seventh order in the model of one amplifier");
        CHECK_NEAR(r.log.filter("warning").size(), 0, 0, "Far below compression there is no warning");
        for (const InterceptResult::Curve& curve : r.results.at(0).curves) {
            if (curve.n != 1 && curve.n != 3) continue;
            const auto& x = curve.inputDbm;
            const auto& y = curve.outputDbm;
            CHECK_NEAR((y[5] - y[0]) / (x[5] - x[0]), curve.n, 0.02, "Meter curve: n dB per dB at low power");
            CHECK_NEAR(x.back() > 5.0 && y.back() < y[0] + curve.n * (x.back() - x[0]) - 1.0 ? 1 : 0, 1, 0, "... and compression at high power");
        }
        b.meter->setParameter("inputPowerDbm", -3.0);
        CHECK_NEAR(runInterceptAnalysis(b.circuit).log.filter("close to compression").size(), 1, 0, "An input power that is too high is noticed");
        b.meter->setParameter("inputPowerDbm", -60.0);
        CHECK_NEAR(oip(runInterceptAnalysis(b.circuit), 3), 31.0, 0.05, "OIP3 does not depend on the input power");
        b.meter->setParameter("toneSpacingMHz", 0.1);
        const InterceptAnalysisResult narrow = runInterceptAnalysis(b.circuit);
        CHECK_NEAR(narrow.log.filter("for OIP2 use a tone spacing").size() == 1 && std::isnan(oip(narrow, 2)) ? 1 : 0, 1, 0, "OIP2 needs a larger spacing");
        CHECK_NEAR(oip(narrow, 3), 31.0, 0.05, "... and OIP3 does not");
    }
    {   // A chain with a mixer: same OIP3 as in the cascade table.
        Bench b;
        b.meter->setParameter("inputPowerDbm", -60.0);
        b.add("Splitter", {});
        b.add("Amplifier", first);
        b.add("Filter", {{"response", "Band-pass"}, {"centerMHz", 2140.0}, {"bandwidthMHz", 200.0}, {"insertionLossDb", 1.5}});
        b.add("Mixer", {{"loMHz", 1940.0}, {"conversionGainDb", -7.0}, {"iip3Dbm", 10.0}, {"ip1dBDbm", 0.0}});
        b.add("Amplifier", second);
        const InterceptAnalysisResult r = b.run();
        Circuit c;
        c.fromJson(b.circuit.toJson(), nullptr);
        int start = 0;
        for (const auto& block : c.blocks()) if (block->typeName() == "Splitter") start = block->id();
        c.removeBlock(b.meter->id());
        Block* source = c.addBlock("Source", {});
        c.connect(source->id(), start);
        c.connect(b.last->id(), c.addBlock("Scope", {})->id());
        const CascadeStage table = analyzeCascades(c).front().stages.back();
        CHECK_NEAR(r.results.at(0).gainDb, table.cumGainDb, 0.05, "Meter through a receiver: gain of the cascade table");
        CHECK_NEAR(oip(r, 3), table.cumOip3Dbm, 0.1, "Meter through a receiver: OIP3 of the cascade table");
        CHECK_NEAR(r.results.at(0).order(3)->freqHz / 1e6 > 198 && r.results.at(0).order(3)->freqHz / 1e6 < 202 ? 1 : 0, 1, 0, "The product is at the IF");
        CHECK_NEAR(std::isnan(oip(r, 2)) ? 1 : 0, 1, 0, "No OIP2 through a mixer");
    }
    {   // Filters: the second-order product is far from the carrier and a band-pass filter removes it.
        Bench b;
        b.add("Amplifier", second);
        b.add("Filter", {{"response", "Band-pass"}, {"centerMHz", 2140.0}, {"bandwidthMHz", 200.0}, {"insertionLossDb", 0.0}});
        const InterceptAnalysisResult r = b.run();
        CHECK_NEAR(oip(r, 3), 31.0, 0.1, "A filter after the amplifier leaves OIP3");
        CHECK_NEAR(std::isnan(oip(r, 2)) || oip(r, 2) > 90.0 ? 1 : 0, 1, 0, "... and removes the second-order product");
    }
    {
        Bench b;
        b.add("Attenuator", {{"lossDb", 10.0}});
        const InterceptAnalysisResult r = b.run();
        CHECK_NEAR(r.results.at(0).gainDb, -10.0, 0.01, "Meter: loss of a pad");
        CHECK_NEAR(r.results.at(0).orders.empty() && !r.log.filter("no distortion").isEmpty() ? 1 : 0, 1, 0, "A linear device has no intercept point");
    }
    {   // The LO between the tones: they fold on top of each other.
        Bench b;
        b.add("Mixer", {{"loMHz", 2140.0}});
        CHECK_NEAR(b.run().log.filter("fold on top").size(), 1, 0, "Overlapping tones are refused");
    }
    {   // Through an ADC that samples below the carrier.
        Bench b;
        b.add("Amplifier", second);
        b.add("ADC", {{"bits", 24}, {"fullScaleDbm", 10.0}, {"samplingRateMHz", 400.0}});
        const InterceptAnalysisResult r = b.run();
        CHECK_NEAR(oip(r, 3), 31.0, 0.3, "OIP3 through a sampling ADC");
        CHECK_NEAR(r.results.at(0).order(3)->freqHz / 1e6, 140.0, 2.0, "... at the alias frequency");
    }
    Circuit open;
    open.addBlock("Intercept Point Meter", {});
    CHECK_NEAR(runInterceptAnalysis(open).log.join(' ').contains("no path") ? 1 : 0, 1, 0, "An unconnected meter is reported");
}

static void testNetworkWithSplitterAndFile() {
    Circuit c;
    Block* vna = c.addBlock("Network Analyzer", {});
    Block* spl = c.addBlock("Splitter", {});
    Block* att = c.addBlock("Attenuator", {});
    att->setParameter("lossDb", 10.0);
    c.connect(vna->id(), 0, spl->id(), 0);
    c.connect(spl->id(), 1, att->id(), 0);          // the path leaves through output 2; output 1 is unused
    c.connect(att->id(), 0, vna->id(), 0);
    const SParamSweep s = runNetworkAnalysis(c).sweeps.front();
    CHECK_NEAR(20 * std::log10(std::abs(s.s(2, 1)[0])), -3.31 - 10.0, 0.15, "S21 through one splitter output");

    const QString path = writeTemp("pad6.s2p", "# GHz S RI R 50\n0.1 0 0 0.5 0 0.5 0 0 0\n10 0 0 0.5 0 0.5 0 0 0\n");
    att->setParameter("sparamSource", "Touchstone file");
    att->setParameter("sparamFile", path);
    const SParamSweep f = runNetworkAnalysis(c).sweeps.front();
    CHECK_NEAR(20 * std::log10(std::abs(f.s(2, 1)[0])), -3.31 - 6.02, 0.15, "Touchstone file used in the S-parameter cascade");
}

static void testSheetAndProjectPorts() {
    Project p;
    Project::Cell& cell = p.addCell("TX");
    cell.sheet.title = "Transmitter";
    cell.sheet.author = "A. Engineer";
    cell.sheet.size = "A2";
    Project loaded;
    QString error;
    loaded.fromJson(p.toJson(), &error);
    CHECK_NEAR(loaded.cell(0).sheet.author == "A. Engineer" && loaded.cell(0).sheet.size == "A2" ? 1 : 0, 1, 0,
               "Title block fields are saved with the cell");
}

/// Every shipped example must load and simulate without a block error.
static void testExamples() {
    QStringList files;  // relative to EXAMPLES_DIR: the embedded examples and the extras (not embedded)
    const QDir dir(EXAMPLES_DIR);
    for (const QString& n : dir.entryList({"*.rfproj"}, QDir::Files, QDir::Name)) files << n;
    for (const QString& n : QDir(dir.filePath("extra")).entryList({"*.rfproj"}, QDir::Files, QDir::Name)) files << "extra/" + n;
    CHECK_NEAR(files.size() >= 9 ? 1 : 0, 1, 0, "At least 8 embedded examples and the repeater are shipped");
    for (const QString& name : files) {
        QFile f(dir.filePath(name));
        CHECK_NEAR(f.open(QIODevice::ReadOnly) ? 1 : 0, 1, 0, "File opens");
        QByteArray json = f.readAll();
        json.replace(":/examples", QByteArray(EXAMPLES_DIR));  // resource paths -> real folder
        Project project;
        QString error;
        bool ok = project.fromJson(QJsonDocument::fromJson(json).object(), &error);
        int errors = 0, produced = 0;
        for (int i = 0; ok && i < project.cellCount(); ++i) {
            const SimulationResult sim = runSimulation(project.cell(i).circuit, true);
            const NetworkAnalysisResult net = runNetworkAnalysis(project.cell(i).circuit);
            const NoiseAnalysisResult noise = runNoiseAnalysis(project.cell(i).circuit);
            for (const QString& line : sim.log + net.log + noise.log) errors += line.contains("ERROR") || line.contains("no path");
            produced += static_cast<int>(sim.connectionSignals.size() + net.sweeps.size() + noise.sweeps.size());
        }
        CHECK_NEAR(ok && errors == 0 && produced > 0 ? 1 : 0, 1, 0, qPrintable("Example runs cleanly: " + name));
    }
}

static double filterLossDb(FilterBlock& f, double freqMHz) { return 20 * std::log10(std::abs(f.twoPort(freqMHz * 1e6).s21)); }

static void testFilterFamilies() {
    FilterBlock lp(1);
    lp.setParameter("response", "Low-pass");
    lp.setParameter("centerMHz", 100.0);
    lp.setParameter("order", 5);
    lp.setParameter("insertionLossDb", 0.0);
    lp.setParameter("rippleDb", 0.5);
    lp.setParameter("stopbandDb", 50.0);

    CHECK_NEAR(filterLossDb(lp, 100), -3.01, 0.02, "Butterworth: -3 dB at the cutoff");
    CHECK_NEAR(filterLossDb(lp, 200), -10 * std::log10(1 + std::pow(2.0, 10)), 0.02, "Butterworth: 6n dB per octave");

    lp.setParameter("approximation", "Chebyshev I");
    CHECK_NEAR(filterLossDb(lp, 100), -0.5, 0.01, "Chebyshev I: ripple edge at the cutoff");
    CHECK_NEAR(filterLossDb(lp, 200) < -40 ? 1 : 0, 1, 0, "Chebyshev I is steeper than Butterworth");
    double worst = 0;  // ripple stays within Rp
    for (int f = 1; f <= 100; ++f) worst = std::min(worst, filterLossDb(lp, f));
    CHECK_NEAR(worst, -0.5, 0.01, "Chebyshev I: passband ripple = 0.5 dB");

    lp.setParameter("approximation", "Chebyshev II");
    CHECK_NEAR(filterLossDb(lp, 100), -50.0, 0.05, "Chebyshev II: stopband attenuation at the stop edge");
    CHECK_NEAR(filterLossDb(lp, 20) > -0.05 ? 1 : 0, 1, 0, "Chebyshev II: flat passband");

    lp.setParameter("approximation", "Elliptic");
    CHECK_NEAR(filterLossDb(lp, 100), -0.5, 0.01, "Elliptic: ripple edge at the cutoff");
    const FilterPrototype ell(FilterApproximation::Elliptic, 5, 0.5, 50.0);
    CHECK_NEAR(10 * std::log10(ell.powerGain(ell.stopbandEdge())), -50.0, 0.02, "Elliptic: stopband attenuation at its edge");
    double minAtt = 1e9;  // never better than As beyond the stopband edge
    for (double x = ell.stopbandEdge(); x < 50; x *= 1.01) minAtt = std::min(minAtt, -10 * std::log10(ell.powerGain(x)));
    CHECK_NEAR(minAtt, 50.0, 0.05, "Elliptic: stopband equiripple, at least 50 dB");
    CHECK_NEAR(ell.stopbandEdge() < 1.6 && ell.stopbandEdge() > 1.1 ? 1 : 0, 1, 0, "Elliptic transition is narrow (n = 5)");
    const FilterPrototype butter(FilterApproximation::Butterworth, 5, 0.5, 50.0);
    CHECK_NEAR(ell.powerGain(1.5) < butter.powerGain(1.5) ? 1 : 0, 1, 0, "Elliptic is steeper than Butterworth");

    // Band-stop: deep notch in the centre, flat far away, for every family.
    for (const char* family : {"Butterworth", "Chebyshev I", "Chebyshev II", "Elliptic"}) {
        FilterBlock bs(2);
        bs.setParameter("response", "Band-stop");
        bs.setParameter("approximation", family);
        bs.setParameter("centerMHz", 1000.0);
        bs.setParameter("bandwidthMHz", 20.0);
        bs.setParameter("insertionLossDb", 0.0);
        CHECK_NEAR(filterLossDb(bs, 1000) < -30 && filterLossDb(bs, 1300) > -1.0 ? 1 : 0, 1, 0,
                   qPrintable(QString("Band-stop (%1): notch and passband").arg(family)));
    }
    // Passivity of every family.
    bool passive = true;
    for (const char* family : {"Butterworth", "Chebyshev I", "Chebyshev II", "Elliptic"}) {
        lp.setParameter("approximation", family);
        lp.setParameter("insertionLossDb", 1.0);
        for (int f = 10; f < 400; f += 10) {
            const TwoPort t = lp.twoPort(f * 1e6);
            if (std::norm(t.s11) + std::norm(t.s21) > 1.0 + 1e-9) passive = false;
        }
    }
    CHECK_NEAR(passive ? 1 : 0, 1, 0, "All filter families are passive");
}

static void testCombinerOfDifferentSources() {
    // Three LTE 10 MHz channels of band 20 (796, 806, 816 MHz) into a combiner.
    Circuit c;
    Block* s[3];
    const double centers[3] = {796, 806, 816};
    Block* comb = c.addBlock("Combiner", {});
    comb->setParameter("ways", 3);
    comb->setParameter("excessLossDb", 0.0);
    for (int i = 0; i < 3; ++i) {
        s[i] = c.addBlock("Source", {});
        s[i]->setParameter("preset", "LTE 10 MHz");
        s[i]->setParameter("centerMHz", centers[i]);
        s[i]->setParameter("powerDbm", -30.0);
        s[i]->setParameter("symbols", 20);
        CHECK_NEAR(c.connect(s[i]->id(), 0, comb->id(), i) ? 1 : 0, 1, 0, "Source wired to a combiner input");
    }
    Block* scope = c.addBlock("Scope", {});
    const Connection* w = c.connect(comb->id(), 0, scope->id(), 0);
    const SimulationResult r = runSimulation(c, true);
    bool error = false;
    for (const QString& l : r.log) error = error || l.contains("ERROR");
    CHECK_NEAR(error ? 1 : 0, 0, 0, "Combiner accepts sources with different centre frequencies");
    const Signal& sum = r.connectionSignals.at(w->id);
    CHECK_NEAR(sum.centerFreqHz, 806e6, 1.0, "Combined window is centred on the union");
    CHECK_NEAR(sum.sampleRateHz > 81e6 && sum.sampleRateHz < 82e6 ? 1 : 0, 1, 0, "Combined window covers all three channels");
    // Uncorrelated channels: each loses 10 log 3, the sum equals the mean of the three powers = -30 dBm.
    CHECK_NEAR(sum.averagePowerDbm(), -30.0, 0.3, "Combined power of three independent carriers");
    // Each carrier keeps its own absolute frequency.
    const Spectrum sp = computeSpectrum(sum, 16384);
    for (double f : centers) {
        const double p = bandPowerDbm(sp, f * 1e6 - 4.5e6, f * 1e6 + 4.5e6);
        CHECK_NEAR(p, -30.0 - 10 * std::log10(3.0), 0.8,
                   qPrintable(QString("Carrier at %1 MHz keeps its power and frequency").arg(f)));
    }
    // Different data in every source (per-block seed).
    CHECK_NEAR(r.connectionSignals.size() == 4 ? 1 : 0, 1, 0, "All wires carry signals");
}

static void testResampler() {
    // A tone at +1 MHz offset in a 20 MHz window centred on 100 MHz, moved to a 80 MHz window centred on 110 MHz.
    Signal in = tone(100e6, 1e6, 20e6, 20000, -10.0);
    const Signal out = resampleAndShift(in, 80e6, 110e6, 80000);
    CHECK_NEAR(out.averagePowerDbm(), -10.0, 0.05, "Resampler preserves power");
    const Spectrum sp = computeSpectrum(out, 16384);
    CHECK_NEAR(sp.freqHz[peakBin(sp)], 101e6, 20e3, "Resampler keeps the absolute frequency");
}

static void testWiringBothWays() {
    // Circuit rules are direction independent: the GUI only has to hand over (output, input).
    Circuit c;
    Block* a = c.addBlock("Amplifier", {});
    Block* f = c.addBlock("Filter", {});
    CHECK_NEAR(c.connect(a->id(), 0, f->id(), 0) ? 1 : 0, 1, 0, "Output to input connects");
    CHECK_NEAR(c.canConnect(f->id(), 0, a->id(), 0) ? 1 : 0, 1, 0, "The reverse direction is a different, valid wire");
    auto vna = BlockFactory::create("Network Analyzer", 9);
    CHECK_NEAR(vna->hasParameter("sparamFile") ? 1 : 0, 0, 0, "The network analyzer does not accept Touchstone files");
    CHECK_NEAR(BlockFactory::create("Scope", 10)->hasParameter("display") ? 1 : 0, 1, 0, "Scopes select a display");
    CHECK_NEAR(vna->hasParameter("display") ? 1 : 0, 1, 0, "Analyzers select a display");
}

static void testAbsoluteChannelPosition() {
    // A tone comb centred on 100 MHz; measure a channel at the absolute frequency 105 MHz.
    Signal s = tone(100e6, 5e6, 50e6, 65536, -20.0);
    const Spectrum sp = computeSpectrum(s, 8192);
    ChannelPlan plan;
    plan.enabled = true;
    plan.bandwidthHz = 2e6;
    plan.spacingHz = 10e6;
    plan.adjacentBandwidthHz = 2e6;
    plan.offsetHz = 105e6;
    plan.absolutePosition = true;
    CHECK_NEAR(measureChannels(sp, plan).channels[0].powerDbm, -20.0, 0.3, "Channel at an absolute frequency");
    plan.absolutePosition = false;
    plan.offsetHz = 5e6;  // same place, relative to the window centre
    CHECK_NEAR(measureChannels(sp, plan).channels[0].powerDbm, -20.0, 0.3, "Channel at an offset from the window centre");
    auto scope = BlockFactory::create("Scope", 3);
    scope->setParameter("channelPreset", "LTE 5 MHz");
    scope->setParameter("channelReference", "Absolute frequency");
    scope->setParameter("channelOffsetMHz", 500.0);
    CHECK_NEAR(static_cast<ScopeBlock*>(scope.get())->channelPlan().absolutePosition ? 1 : 0, 1, 0, "Scope selects absolute channel position");
}

static void testMixerImage() {
    // (a) Two tones in one window that contains the LO: RF at 3500 MHz and an image at 2490 MHz.
    Signal two = tone(3000e6, 500e6, 1100e6, 65536, -40.0);
    const Signal image = tone(3000e6, -510e6, 1100e6, 65536, -40.0);
    for (std::size_t i = 0; i < two.samples.size(); ++i) two.samples[i] += image.samples[i];
    auto mixer = BlockFactory::create("Mixer", 1);
    mixer->setParameter("loMHz", 3000.0);
    mixer->setParameter("conversionGainDb", -7.0);
    QStringList log;
    const Signal folded = mixer->run({&two}, log).front();
    const Spectrum sp = computeSpectrum(folded, 16384);
    CHECK_NEAR(bandPowerDbm(sp, 498e6, 502e6), -47.0, 0.3, "Image test: the RF tone lands at the IF");
    CHECK_NEAR(bandPowerDbm(sp, 508e6, 512e6), -47.0, 0.3, "Image test: the image tone folds to |f - LO| (510 MHz)");
    CHECK_NEAR(bandPowerDbm(sp, 0e6, 1e6) < -90 && bandPowerDbm(sp, -520e6 > sp.freqHz.front() ? -520e6 : sp.freqHz.front(), -500e6) < -90 ? 1 : 0, 1, 0,
               "Image test: nothing appears at negative frequency");
    CHECK_NEAR(folded.averagePowerDbm(), -44.0, 0.3, "Image test: both tones are present at the output");

    // (b) System level: wanted LTE 5 MHz at 3500 MHz (-70 dBm), interferer 20 dB stronger at the image 2500 MHz.
    auto ifPower = [](bool withImageFilter) {
        Circuit c;
        Block* wanted = c.addBlock("Source", {});
        Block* interferer = c.addBlock("Source", {});
        for (Block* b : {wanted, interferer}) { b->setParameter("preset", "LTE 5 MHz"); b->setParameter("symbols", 8); }
        wanted->setParameter("centerMHz", 3500.0);
        wanted->setParameter("powerDbm", -70.0);
        interferer->setParameter("centerMHz", 2500.0);
        interferer->setParameter("powerDbm", -50.0);
        Block* comb = c.addBlock("Combiner", {});
        comb->setParameter("excessLossDb", 0.0);
        Block* mix = c.addBlock("Mixer", {});
        mix->setParameter("loMHz", 3000.0);
        Block* iff = c.addBlock("Filter", {});
        iff->setParameter("centerMHz", 500.0);
        iff->setParameter("bandwidthMHz", 20.0);
        iff->setParameter("insertionLossDb", 0.0);
        Block* scope = c.addBlock("Scope", {});
        c.connect(wanted->id(), 0, comb->id(), 0);
        c.connect(interferer->id(), 0, comb->id(), 1);
        Block* last = comb;
        if (withImageFilter) {
            Block* f = c.addBlock("Filter", {});
            f->setParameter("centerMHz", 3500.0);
            f->setParameter("bandwidthMHz", 300.0);
            f->setParameter("order", 3);
            f->setParameter("insertionLossDb", 1.5);
            c.connect(comb->id(), 0, f->id(), 0);
            last = f;
        }
        c.connect(last->id(), 0, mix->id(), 0);
        c.connect(mix->id(), 0, iff->id(), 0);
        const Connection* w = c.connect(iff->id(), 0, scope->id(), 0);
        return runSimulation(c, true).connectionSignals.at(w->id).averagePowerDbm();
    };
    const double without = ifPower(false), with = ifPower(true);
    std::printf("     (IF power without image filter %.1f dBm, with %.1f dBm)\n", without, with);
    CHECK_NEAR(without - with > 19.0 && without - with < 24.0 ? 1 : 0, 1, 0,
               "Without an image filter the interferer dominates the IF; the filter removes it (about 21.5 dB less power)");
}

int main() {
    testAbsoluteChannelPosition();
    testMixerImage();
    testFilterFamilies();
    testCombinerOfDifferentSources();
    testResampler();
    testWiringBothWays();
    testExamples();
    testTouchstone();
    testNoise();
    testAntennaNoise();
    testSplitCombine();
    testMixer();
    testQuadratureMixer();
    testPropagation();
    testAdc();
    testAdcSampling();
    testCombinerNoise();
    testEvm();
    testPhaseNoise();
    testSweep();
    testSimulatedBandwidth();
    testCascade();
    testCascadeThroughMultiports();
    testNoiseFigureAnalyzer();
    testInterceptMeter();
    testNetworkWithSplitterAndFile();
    testSheetAndProjectPorts();
    testChannelPowerAndAclr();
    testNetworkAnalysis();
    testProject();
    testMultitone();
    testMarkerHelpers();
    testScopePassThrough();
    testCircuit();
    testFft();
    testOfdmPowerAndSpectrum();
    testP1dB();
    testIp3();
    std::printf(failures ? "%d test(s) FAILED\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
