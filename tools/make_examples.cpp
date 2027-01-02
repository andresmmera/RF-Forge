// Generates the example projects shipped in examples/ (and embedded in the program).
//
// Usage: make_examples <examples-dir>
//
// Each project is built with the same C++ API the GUI uses, then every cell is
// simulated once as a sanity check; the program fails if a block reports an error.
// Re-run it after changing block parameters or adding blocks.

#include <cstdio>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>

#include "core/NetworkAnalysis.h"
#include "core/InterceptAnalysis.h"
#include "core/NoiseAnalysis.h"
#include "core/Project.h"
#include "core/Simulator.h"

using namespace rf;
using Params = std::vector<std::pair<QString, QVariant>>;

namespace {

const char* const kLte = "LTE 20 MHz";
const char* const kNr100 = "NR 100 MHz (30 kHz SCS)";
const char* const kTouchstoneDir = ":/examples/touchstone/";

/// Adds a block with parameters at (x, y) on the sheet (multiples of the 20 px grid).
Block* add(Project::Cell& cell, const QString& type, double x, double y, const QString& name, const Params& params = {}) {
    Block* b = cell.circuit.addBlock(type, QPointF(x, y));
    if (!b) throw std::runtime_error("unknown block type " + type.toStdString());
    b->setName(name);
    if (type == "Source") b->setParameter("thermalNoise", "Off");  // the examples ask for noise where they need it
    for (const auto& [key, value] : params) {
        if (!b->setParameter(key, value)) throw std::runtime_error("unknown parameter " + key.toStdString() + " on " + type.toStdString());
    }
    return b;
}

void wire(Project::Cell& cell, Block* from, int fromPort, Block* to, int toPort) {
    if (!cell.circuit.connect(from->id(), fromPort, to->id(), toPort)) {
        throw std::runtime_error("cannot connect " + from->name().toStdString() + " -> " + to->name().toStdString());
    }
}
void wire(Project::Cell& cell, Block* from, Block* to) { wire(cell, from, 0, to, 0); }

/// A scope tapping an output, optionally with a channel-power / ACLR preset.
Block* scope(Project::Cell& cell, Block* from, int fromPort, double x, double y, const QString& name,
             const QString& preset = "Off", const Params& extra = {}) {
    Params p = {{"channelPreset", preset}};
    p.insert(p.end(), extra.begin(), extra.end());
    Block* s = add(cell, "Scope", x, y, name, p);
    wire(cell, from, fromPort, s, 0);
    return s;
}

void describe(Project::Cell& cell, const QString& title, const QString& comment, const QString& size) {
    cell.sheet.size = size;
    cell.sheet.title = title;
    cell.sheet.company = "RF-Forge - examples";
    cell.sheet.author = "RF-Forge";
    cell.sheet.revision = "1.0";
    cell.sheet.comment = comment;
}

Project::Cell& newCell(Project& project, const QString& name, const QString& title, const QString& comment, const QString& size = "A3") {
    Project::Cell& cell = project.addCell(name);
    describe(cell, title, comment, size);
    return cell;
}

/// A circuit-level cell; its ports P1 and P2 are moved to the given places.
Project::Cell& newCircuit(Project& project, const QString& name, const QString& title, const QString& comment, QPointF p1, QPointF p2) {
    Project::Cell& cell = project.addCircuitCell(name);
    describe(cell, title, comment, "A4");
    for (const auto& b : cell.circuit.blocks()) {
        if (b->kind() == Block::Kind::Port) b->setPosition(b->number("port") == 1 ? p1 : p2);
    }
    return cell;
}

/// The block with this name.
Block* named(Project::Cell& cell, const QString& name) {
    for (const auto& b : cell.circuit.blocks()) if (b->name() == name) return b.get();
    throw std::runtime_error("no block " + name.toStdString());
}

/// Joins two pins of circuit-level elements (numbered from 1).
void join(Project::Cell& cell, Block* a, int pinA, Block* b, int pinB) {
    auto pin = [](Block* e, int n) { return n <= e->inputCount() ? Pin{e->id(), false, n - 1} : Pin{e->id(), true, n - 1 - e->inputCount()}; };
    if (!cell.circuit.join(pin(a, pinA), pin(b, pinB))) throw std::runtime_error("cannot join " + a->name().toStdString() + " and " + b->name().toStdString());
}

/// A component drawn vertically at (x, y): pin 1 on top, joined to `node`; pin 2 to ground.
Block* shunt(Project::Cell& cell, const QString& type, double x, double y, const QString& name, const Params& params, Block* node, int nodePin) {
    Block* e = add(cell, type, x, y, name, params);
    e->setRotation(90);
    join(cell, node, nodePin, e, 1);
    join(cell, e, 2, add(cell, "Ground", x, y + 60, "Ground"), 1);
    return e;
}

Params lteSource(double centerMHz, double powerDbm, bool noise = false) {
    return {{"mode", "LTE/NR-like OFDM"}, {"preset", kLte}, {"centerMHz", centerMHz}, {"powerDbm", powerDbm},
            {"thermalNoise", noise ? "On" : "Off"}};
}
Params bandpass(double centerMHz, double bandwidthMHz, int order, double ilDb) {
    return {{"response", "Band-pass"}, {"centerMHz", centerMHz}, {"bandwidthMHz", bandwidthMHz}, {"order", order}, {"insertionLossDb", ilDb}};
}
Params amp(double gain, double nf, double op1db, double oip3) {
    return {{"gainDb", gain}, {"noiseFigureDb", nf}, {"op1dBDbm", op1db}, {"oip3Dbm", oip3}};
}

// ---------------------------------------------------------------------------------------------------

Project lteTransmitter() {
    Project p;
    p.setName("LTE transmitter linearity (ACLR)");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 100}};

    auto& tx = newCell(p, "Transmitter", "LTE 20 MHz transmitter chain",
        "Press F5. An LTE 20 MHz signal (-10 dBm) is amplified by 20 dB into compression. Compare the three scopes: the "
        "Channel / ACLR tab shows how the amplifier degrades ACLR, and the band-pass filter removes the far-out regrowth. "
        "Try: lower the source power by 6 dB and watch ACLR improve; raise OIP3 and watch the intermodulation shrink.");
    Block* src = add(tx, "Source", 60, 200, "LTE source", lteSource(2140, -10));
    Block* pa = add(tx, "Amplifier", 260, 200, "Power amplifier", amp(20, 5, 20, 31));
    Block* bpf = add(tx, "Filter", 460, 200, "Band-pass filter", bandpass(2140, 40, 4, 1));
    Block* att = add(tx, "Attenuator", 660, 200, "Pad", {{"lossDb", 10}});
    wire(tx, src, pa); wire(tx, pa, bpf); wire(tx, bpf, att);
    scope(tx, src, 0, 230, 400, "Scope: source out", kLte, {{"evm", "On"}});
    scope(tx, pa, 0, 430, 400, "Scope: PA out", kLte, {{"evm", "On"}});
    scope(tx, bpf, 0, 630, 400, "Scope: filter out", kLte, {{"evm", "On"}});
    tx.sweep = QJsonObject{{"block", src->id()}, {"parameter", "powerDbm"}, {"from", -30}, {"to", 0}, {"points", 16}, {"show", "evm"}};

    auto& vna = newCell(p, "S-parameters", "Network analyzer bench of the transmit chain",
        "Press F6. The network analyzer sweeps the same chain: amplifier, cable (delay gives S11 ripple), filter and pad. "
        "Use the Smith chart display and the markers on S21 to read the passband gain and the 3 dB bandwidth.");
    Block* v = add(vna, "Network Analyzer", 60, 520, "VNA", {{"startMHz", 2000}, {"stopMHz", 2300}, {"points", 401}});
    Block* a = add(vna, "Amplifier", 260, 200, "Power amplifier", amp(20, 5, 20, 31));
    Block* l = add(vna, "Line", 460, 200, "Cable", {{"delayNs", 4}, {"lossDb", 0.3}});
    Block* f = add(vna, "Filter", 660, 200, "Band-pass filter", bandpass(2140, 40, 4, 1));
    Block* t = add(vna, "Attenuator", 860, 200, "Pad", {{"lossDb", 10}});
    wire(vna, v, a); wire(vna, a, l); wire(vna, l, f); wire(vna, f, t); wire(vna, t, v);

    auto& ip = newCell(p, "Intercept points", "Two-tone test: OIP2, OIP3, OIP5",
        "Press F6. Each meter sends two tones into its device and shows the output intercept points OIP2, OIP3, OIP5 and OIP7; "
        "the graphs show them where the extrapolated lines cross, and the Log lists the input intercept points and the levels. Above, the amplifier alone gives its own OIP3 and OIP2. "
        "Below, the filter removes the second-order product and the pad lowers OIP3 by its loss. Try: raise the input power to -3 dBm "
        "and watch OIP3 change, because the amplifier is close to compression.");
    Block* m1 = add(ip, "Intercept Point Meter", 60, 260, "Meter: amplifier", {{"inputPowerDbm", -30}, {"centerMHz", 2140}, {"toneSpacingMHz", 1}});
    Block* a1 = add(ip, "Amplifier", 260, 120, "Power amplifier", amp(20, 5, 20, 31));
    wire(ip, m1, a1); wire(ip, a1, m1);
    Block* m2 = add(ip, "Intercept Point Meter", 60, 580, "Meter: chain", {{"display", "Intercept 2"}, {"inputPowerDbm", -30}, {"centerMHz", 2140}, {"toneSpacingMHz", 1}});
    Block* a2 = add(ip, "Amplifier", 260, 440, "Power amplifier", amp(20, 5, 20, 31));
    Block* f2 = add(ip, "Filter", 460, 440, "Band-pass filter", bandpass(2140, 40, 4, 1));
    Block* t2 = add(ip, "Attenuator", 660, 440, "Pad", {{"lossDb", 10}});
    wire(ip, m2, a2); wire(ip, a2, f2); wire(ip, f2, t2); wire(ip, t2, m2);
    ip.addGraph({"Intercept 1", {880, 60, 720, 420}, "Amplifier"});
    ip.addGraph({"Intercept 2", {880, 520, 720, 420}, "Chain"});
    return p;
}

Project nrReceiver() {
    Project p;
    p.setName("5G NR n78 receiver front-end");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 120}};

    auto& rx = newCell(p, "Receiver", "5G NR n78 receiver: RF front-end, down-conversion and ADC",
        "Press F5. A -70 dBm NR 100 MHz signal with thermal noise passes the n78 band filter and the LNA (both from Touchstone "
        "files), an image-reject filter, a mixer (LO 3.0 GHz, IF 500 MHz), an IF filter, an IF amplifier and a 12-bit ADC. "
        "The Cascade tab shows the Friis noise figure and the intercept points; the Channel / ACLR tab shows the signal "
        "power, and compare the noise floor at each scope. Try: change the ADC resolution or its full scale.");
    Block* src = add(rx, "Source", 60, 200, "Antenna signal",
                     {{"mode", "LTE/NR-like OFDM"}, {"preset", kNr100}, {"centerMHz", 3500}, {"powerDbm", -70}, {"thermalNoise", "On"},
                      {"symbols", 30}});
    Block* bpf = add(rx, "Filter", 260, 200, "n78 band filter",
                     {{"insertionLossDb", 1.2}, {"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "n78_bandpass_filter.s2p"}});
    Block* lna = add(rx, "Amplifier", 460, 200, "LNA",
                     {{"gainDb", 18}, {"noiseFigureDb", 1.4}, {"op1dBDbm", 12}, {"oip3Dbm", 24},
                      {"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "lna_3p5ghz.s2p"}});
    Block* img = add(rx, "Filter", 660, 200, "Image reject filter", bandpass(3500, 200, 4, 1.5));
    Block* mix = add(rx, "Mixer", 860, 200, "Mixer (LO 3 GHz)",
                     {{"loMHz", 3000}, {"conversionGainDb", -7}, {"noiseFigureDb", 8}, {"ip1dBDbm", 0}, {"iip3Dbm", 10}});
    Block* iff = add(rx, "Filter", 1060, 200, "IF filter", bandpass(500, 120, 5, 2));
    Block* ifa = add(rx, "Amplifier", 1260, 200, "IF amplifier", amp(25, 4, 15, 28));
    Block* adc = add(rx, "ADC", 1460, 200, "ADC", {{"bits", 12}, {"fullScaleDbm", -5}});
    wire(rx, src, bpf); wire(rx, bpf, lna); wire(rx, lna, img); wire(rx, img, mix); wire(rx, mix, iff); wire(rx, iff, ifa); wire(rx, ifa, adc);
    scope(rx, src, 0, 230, 420, "Scope: antenna", kNr100);
    scope(rx, lna, 0, 630, 420, "Scope: LNA out", kNr100);
    scope(rx, iff, 0, 1230, 420, "Scope: IF filter out", kNr100, {{"display", "Spectrum 2"}});
    scope(rx, adc, 0, 1430, 600, "Scope: ADC out", kNr100, {{"display", "Spectrum 2"}});

    auto& sp = newCell(p, "Front-end S-parameters", "Receiver front-end: S-parameters from Touchstone files",
        "Press F6. The filter and the LNA use measured-style Touchstone files; the mixer shifts the frequency axis so the IF "
        "filter at 500 MHz is evaluated at the right frequency for every RF sweep point (the x axis is the RF frequency). "
        "Compare S21 with the n78 band 3300 - 3800 MHz.");
    Block* v = add(sp, "Network Analyzer", 60, 520, "VNA", {{"startMHz", 3000}, {"stopMHz", 4000}, {"points", 401}});
    Block* f1 = add(sp, "Filter", 260, 200, "n78 band filter",
                    {{"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "n78_bandpass_filter.s2p"}});
    Block* l1 = add(sp, "Amplifier", 460, 200, "LNA",
                    {{"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "lna_3p5ghz.s2p"}});
    Block* f2 = add(sp, "Filter", 660, 200, "Image reject filter", bandpass(3500, 200, 4, 1.5));
    Block* m = add(sp, "Mixer", 860, 200, "Mixer (LO 3 GHz)", {{"loMHz", 3000}});
    Block* f3 = add(sp, "Filter", 1060, 200, "IF filter", bandpass(500, 120, 5, 2));
    wire(sp, v, f1); wire(sp, f1, l1); wire(sp, l1, f2); wire(sp, f2, m); wire(sp, m, f3); wire(sp, f3, v);

    auto& nf = newCell(p, "Noise figure", "Receiver front-end: noise figure versus frequency",
        "Press F6. The noise figure analyzer measures the receiver from the antenna to the IF amplifier: noise figure and gain "
        "versus the RF frequency. Both get worse towards the edges of the channel, where the filters lose more. "
        "Try: move the LNA in front of the band filter, or show the noise temperature.");
    Block* a = add(nf, "Noise Figure Analyzer", 60, 460, "NF analyzer", {{"startMHz", 3420}, {"stopMHz", 3580}, {"points", 321}});
    Block* n1 = add(nf, "Filter", 260, 200, "n78 band filter",
                    {{"insertionLossDb", 1.2}, {"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "n78_bandpass_filter.s2p"}});
    Block* n2 = add(nf, "Amplifier", 460, 200, "LNA",
                    {{"gainDb", 18}, {"noiseFigureDb", 1.4}, {"op1dBDbm", 12}, {"oip3Dbm", 24},
                     {"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "lna_3p5ghz.s2p"}});
    Block* n3 = add(nf, "Filter", 660, 200, "Image reject filter", bandpass(3500, 200, 4, 1.5));
    Block* n4 = add(nf, "Mixer", 860, 200, "Mixer (LO 3 GHz)",
                    {{"loMHz", 3000}, {"conversionGainDb", -7}, {"noiseFigureDb", 8}, {"ip1dBDbm", 0}, {"iip3Dbm", 10}});
    Block* n5 = add(nf, "Filter", 1060, 200, "IF filter", bandpass(500, 120, 5, 2));
    Block* n6 = add(nf, "Amplifier", 1260, 200, "IF amplifier", amp(25, 4, 15, 28));
    wire(nf, a, n1); wire(nf, n1, n2); wire(nf, n2, n3); wire(nf, n3, n4); wire(nf, n4, n5); wire(nf, n5, n6); wire(nf, n6, a);

    auto& al = newCell(p, "ADC aliasing", "IF sampling: why an ADC needs a filter",
        "Press F5. The ADC takes 400 million samples per second, so its output goes from 0 to 200 MHz and the 500 MHz IF appears at "
        "100 MHz. The blocker at 700 MHz appears at 100 MHz too, in the middle of the channel. No digital filter can remove it "
        "there; the IF filter in front of the ADC does. Try: move the blocker to 640 MHz, or change the sampling rate.");
    al.circuit.setSimulatedBandwidthHz(1000e6);
    Block* want = add(al, "Source", 60, 160, "Wanted IF signal",
                      {{"mode", "LTE/NR-like OFDM"}, {"preset", kNr100}, {"centerMHz", 500}, {"powerDbm", -20}, {"thermalNoise", "On"}, {"symbols", 20}});
    Params blocker = lteSource(700, -18, true);
    blocker.push_back({"symbols", 10});
    Block* block = add(al, "Source", 60, 280, "Blocker 700 MHz", blocker);
    Block* both = add(al, "Combiner", 260, 220, "IF signal + blocker");
    Block* aaf = add(al, "Filter", 500, 320, "Anti-aliasing filter", bandpass(500, 120, 5, 2));
    const Params converter = {{"bits", 12}, {"fullScaleDbm", -5}, {"samplingRateMHz", 400}};
    Block* bare = add(al, "ADC", 700, 120, "ADC without filter", converter);
    Block* good = add(al, "ADC", 700, 320, "ADC with filter", converter);
    wire(al, want, 0, both, 0); wire(al, block, 0, both, 1);
    wire(al, both, bare); wire(al, both, aaf); wire(al, aaf, good);
    scope(al, both, 0, 260, 360, "Scope: before the ADC");
    const Params digital = {{"display", "Spectrum 2"}, {"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 100}};
    scope(al, bare, 0, 920, 120, "Scope: no filter", kNr100, digital);
    scope(al, good, 0, 920, 320, "Scope: with filter", kNr100, digital);
    al.addGraph({"Spectrum 1", {60, 460, 740, 420}, "Before the ADC"});
    al.addGraph({"Spectrum 2", {860, 460, 740, 420}, "After the ADC"});
    return p;
}

Project nrLink() {
    Project p;
    p.setName("5G NR downlink link budget");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 160}};

    auto& link = newCell(p, "Downlink", "5G NR n78 downlink: base station to handset",
        "Press F5. Transmitter (PA, filter, 17 dBi array), 3GPP UMa NLOS channel at 300 m, handset antenna (3 dB body loss) and LNA. "
        "Read the received power and noise floor in the scopes and the Cascade tab. Try: change the distance, switch the "
        "channel to LOS, or change the propagation model; compare the received channel power in the Channel / ACLR tab.");
    Block* src = add(link, "Source", 60, 200, "gNB signal",
                     {{"mode", "LTE/NR-like OFDM"}, {"preset", kNr100}, {"centerMHz", 3500}, {"powerDbm", -10}, {"thermalNoise", "On"}, {"symbols", 30}});
    Block* pa = add(link, "Amplifier", 260, 200, "PA", amp(40, 5, 43, 55));
    Block* bpf = add(link, "Filter", 460, 200, "n78 filter", bandpass(3550, 500, 5, 1));
    Block* ant1 = add(link, "Antenna", 660, 200, "gNB array", {{"gainDbi", 17}});
    Block* ch = add(link, "Path Loss", 860, 200, "Radio channel (UMa NLOS)",
                    {{"model", "3GPP 38.901 UMa"}, {"los", "NLOS"}, {"distanceM", 300}, {"txHeightM", 25}, {"rxHeightM", 1.5}});
    Block* ant2 = add(link, "Antenna", 1060, 200, "Handset", {{"gainDbi", 0}, {"lossDb", 3}});
    Block* lna = add(link, "Amplifier", 1260, 200, "Handset LNA", amp(18, 2, 5, 15));
    wire(link, src, pa); wire(link, pa, bpf); wire(link, bpf, ant1); wire(link, ant1, ch); wire(link, ch, ant2); wire(link, ant2, lna);
    scope(link, bpf, 0, 630, 420, "Scope: transmitted", kNr100);
    scope(link, ant2, 0, 1030, 420, "Scope: received", kNr100);
    scope(link, lna, 0, 1230, 600, "Scope: LNA out", kNr100);

    auto& models = newCell(p, "Propagation models", "Path-loss models compared at 200 m, 3.5 GHz",
        "Press F5 and read the received channel power of each scope (Channel / ACLR tab): free space is the optimistic bound, "
        "two-ray and log-distance add ground and clutter effects, and the 3GPP 38.901 models give the LOS / NLOS urban "
        "numbers used in 5G planning. Change the distance or the heights of any block.");
    Block* s2 = add(models, "Source", 60, 540, "TX signal",
                    {{"mode", "LTE/NR-like OFDM"}, {"preset", kNr100}, {"centerMHz", 3500}, {"powerDbm", 0}, {"symbols", 20}});
    struct M { const char* name; Params params; };
    const std::vector<M> list = {
        {"Free space", {{"model", "Free space (Friis)"}}},
        {"Two-ray ground", {{"model", "Two-ray ground"}, {"txHeightM", 25}, {"rxHeightM", 1.5}}},
        {"Log-distance n=3.2", {{"model", "Log-distance"}, {"exponent", 3.2}}},
        {"3GPP UMa LOS", {{"model", "3GPP 38.901 UMa"}, {"los", "LOS"}, {"txHeightM", 25}, {"rxHeightM", 1.5}}},
        {"3GPP UMa NLOS", {{"model", "3GPP 38.901 UMa"}, {"los", "NLOS"}, {"txHeightM", 25}, {"rxHeightM", 1.5}}},
        {"3GPP UMi NLOS", {{"model", "3GPP 38.901 UMi street canyon"}, {"los", "NLOS"}, {"txHeightM", 10}, {"rxHeightM", 1.5}}},
    };
    for (std::size_t i = 0; i < list.size(); ++i) {
        const double y = 120 + 150.0 * i;
        Params params = list[i].params;
        params.push_back({"distanceM", 200});
        Block* pl = add(models, "Path Loss", 360, y, list[i].name, params);
        wire(models, s2, pl);
        scope(models, pl, 0, 600, y, QString("Scope: ") + list[i].name, kNr100);
    }
    return p;
}

Project nrTransmitter() {
    Project p;
    p.setName("5G NR n78 transmitter (up-conversion and PA ACLR)");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 100}};
    auto& tx = newCell(p, "Transmitter", "5G NR n78 transmitter: IF to RF with a compressed PA",
        "Press F5. A 500 MHz IF signal is up-converted with a 3.0 GHz LO (sum), filtered, amplified by a driver and a PA that "
        "is driven into compression. The Channel / ACLR tab shows the ACLR at the PA output, and the antenna scope shows the "
        "effect of the output filter. Try: reduce the driver gain by 6 dB (back-off) and compare ACLR; the regulation "
        "limit for 5G NR base stations is about 45 dB.");
    Block* src = add(tx, "Source", 60, 200, "IF signal",
                     {{"mode", "LTE/NR-like OFDM"}, {"preset", kNr100}, {"centerMHz", 500}, {"powerDbm", -20}, {"symbols", 30}});
    Block* mix = add(tx, "Mixer", 260, 200, "Up-converter",
                     {{"loMHz", 3000}, {"mode", "Sum (up: RF + LO)"}, {"conversionGainDb", -7}, {"noiseFigureDb", 8}});
    Block* bpf = add(tx, "Filter", 460, 200, "RF band filter", bandpass(3550, 500, 4, 1.5));
    Block* drv = add(tx, "Amplifier", 660, 200, "Driver", amp(20, 4, 15, 27));
    Block* pa = add(tx, "Amplifier", 860, 200, "Power amplifier", amp(25, 6, 22, 33));
    Block* out = add(tx, "Filter", 1060, 200, "Output filter", bandpass(3550, 500, 5, 1));
    wire(tx, src, mix); wire(tx, mix, bpf); wire(tx, bpf, drv); wire(tx, drv, pa); wire(tx, pa, out);
    scope(tx, src, 0, 230, 400, "Scope: IF", kNr100);
    scope(tx, pa, 0, 1030, 400, "Scope: PA out", kNr100, {{"adjCount", 2}});
    scope(tx, out, 0, 1230, 560, "Scope: antenna", kNr100, {{"adjCount", 2}});
    return p;
}

Project wifiLink() {
    Project p;
    p.setName("Wi-Fi 6 (802.11ax, 80 MHz) indoor link");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 120}};
    auto& c = newCell(p, "Indoor link", "Wi-Fi 6 access point to laptop at 5.5 GHz",
        "Press F5. An 80 MHz 802.11ax signal (78.125 kHz subcarriers) is amplified by a PA, filtered, radiated (3 dBi), "
        "attenuated by the 3GPP InH office channel at 15 m (NLOS) and received. Check the ACLR at the PA output against the "
        "Wi-Fi spectral mask needs, and the received signal versus the noise floor. Try: increase the distance until the "
        "received signal approaches the noise floor.");
    Block* src = add(c, "Source", 60, 200, "AP signal",
                     {{"mode", "LTE/NR-like OFDM"}, {"preset", "Wi-Fi 6 80 MHz (802.11ax)"}, {"centerMHz", 5530}, {"powerDbm", -15},
                      {"thermalNoise", "On"}, {"symbols", 30}});
    Block* pa = add(c, "Amplifier", 260, 200, "PA", amp(28, 5, 24, 36));
    Block* bpf = add(c, "Filter", 460, 200, "5 GHz band filter", bandpass(5500, 700, 4, 1));
    Block* a1 = add(c, "Antenna", 660, 200, "AP antenna", {{"gainDbi", 3}});
    Block* ch = add(c, "Path Loss", 860, 200, "Indoor channel (InH NLOS)",
                    {{"model", "3GPP 38.901 InH office"}, {"los", "NLOS"}, {"distanceM", 15}, {"txHeightM", 3}, {"rxHeightM", 1}});
    Block* a2 = add(c, "Antenna", 1060, 200, "Laptop antenna", {{"gainDbi", 3}});
    Block* lna = add(c, "Amplifier", 1260, 200, "LNA", amp(15, 3, 5, 15));
    wire(c, src, pa); wire(c, pa, bpf); wire(c, bpf, a1); wire(c, a1, ch); wire(c, ch, a2); wire(c, a2, lna);
    scope(c, pa, 0, 430, 400, "Scope: PA out", "Wi-Fi 6 80 MHz (802.11ax)");
    scope(c, a2, 0, 1030, 400, "Scope: received", "Wi-Fi 6 80 MHz (802.11ax)");
    scope(c, lna, 0, 1230, 560, "Scope: LNA out", "Wi-Fi 6 80 MHz (802.11ax)");
    return p;
}

Project satellite() {
    Project p;
    p.setName("Satellite Ku-band downlink with LNB");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 140}};
    auto& c = newCell(p, "Downlink", "Geostationary satellite downlink at 11.7 GHz",
        "Press F5. A 44 dBm carrier and a 38 dBi satellite antenna give 52 dBW EIRP; the free-space path of 35 786 km costs "
        "205 dB (plus 2 dB rain margin). The 1.2 m dish (41 dBi) feeds the LNB: a low-noise amplifier, an image filter and a "
        "mixer with a 10.75 GHz LO that brings the signal to the 950 MHz IF. A 20 MHz wide OFDM carrier stands in for the "
        "transponder signal. Read the carrier-to-noise ratio from the scopes and the Cascade tab. The dish noise temperature is set to 100 K (cold sky plus spillover).");
    Block* src = add(c, "Source", 60, 200, "Satellite carrier", {{"preset", kLte}, {"centerMHz", 11700}, {"powerDbm", 44}, {"thermalNoise", "On"}});
    Block* a1 = add(c, "Antenna", 260, 200, "Satellite antenna", {{"gainDbi", 38}});
    Block* ch = add(c, "Path Loss", 460, 200, "Free space (GEO)", {{"model", "Free space (Friis)"}, {"distanceM", 35786000}, {"extraLossDb", 2}});
    Block* a2 = add(c, "Antenna", 660, 200, "Dish 1.2 m", {{"gainDbi", 41}, {"antennaTemperatureK", 100}});
    Block* lna = add(c, "Amplifier", 860, 200, "LNB amplifier", amp(50, 0.7, 10, 20));
    Block* img = add(c, "Filter", 1060, 200, "Image filter", bandpass(11700, 500, 4, 1.5));
    Block* mix = add(c, "Mixer", 1260, 200, "LNB mixer (LO 10.75 GHz)", {{"loMHz", 10750}, {"conversionGainDb", -8}, {"noiseFigureDb", 9}});
    Block* ifa = add(c, "Amplifier", 1460, 200, "IF amplifier", amp(30, 3, 15, 28));
    wire(c, src, a1); wire(c, a1, ch); wire(c, ch, a2); wire(c, a2, lna); wire(c, lna, img); wire(c, img, mix); wire(c, mix, ifa);
    scope(c, a2, 0, 830, 420, "Scope: dish output", kLte);
    scope(c, ifa, 0, 1430, 420, "Scope: IF output", kLte, {{"display", "Spectrum 2"}});
    return p;
}

Project catv() {
    Project p;
    p.setName("CATV wideband downstream (real passband)");
    p.settings = QJsonObject{{"fftSize", 16384}, {"rangeDb", 120}};
    auto& c = newCell(p, "Downstream", "CATV: 159 carriers, cable, equalizer, line amplifier and splitter",
        "Press F5. 159 carriers (54 - 1002 MHz, 6 MHz grid) with the channel at 528 MHz left empty travel through 20 dB (at 1 GHz) of "
        "coax, an equalizer, a line amplifier and a 2-way splitter. The simulation uses the real passband representation, so "
        "second-order (CSO) and third-order (CTB) products are exact. Look at the power in the empty channel (Channel / ACLR "
        "tab: its power relative to the neighbouring carriers is the beat level). Try: change the amplifier OIP2 / OIP3.");
    Block* src = add(c, "Source", 60, 200, "Headend carriers",
                     {{"mode", "Multitone"}, {"representation", "Real passband (wideband)"}, {"centerMHz", 528}, {"sampleRateMHz", 2100},
                      {"toneCount", 159}, {"toneSpacingMHz", 6}, {"tonePowerDbm", -10}, {"notchTone", 80}});
    Block* cable = add(c, "Line", 260, 200, "Coax", {{"lossLaw", "Coax (sqrt f)"}, {"lossDb", 20}, {"refFreqMHz", 1000}, {"delayNs", 100}});
    Block* eq = add(c, "Tilt", 460, 200, "Equalizer", {{"startMHz", 54}, {"gainStartDb", -15}, {"stopMHz", 1002}, {"gainStopDb", 0}});
    Block* lla = add(c, "Amplifier", 660, 200, "Line amplifier", {{"gainDb", 20}, {"noiseFigureDb", 8}, {"op1dBDbm", 30}, {"oip3Dbm", 41}, {"oip2Dbm", 60}});
    Block* spl = add(c, "Splitter", 860, 200, "2-way splitter", {{"ways", 2}});
    wire(c, src, cable); wire(c, cable, eq); wire(c, eq, lla); wire(c, lla, spl);
    scope(c, src, 0, 230, 420, "Scope: headend");
    scope(c, lla, 0, 630, 420, "Scope: amplifier out", "Custom",
          {{"channelOffsetMHz", 528}, {"channelBwMHz", 4.5}, {"adjSpacingMHz", 6}, {"adjBwMHz", 4.5}, {"adjCount", 1}});
    scope(c, spl, 0, 1080, 140, "Scope: home 1", "Off", {{"display", "Spectrum 2"}});
    scope(c, spl, 1, 1080, 300, "Scope: home 2", "Off", {{"display", "Spectrum 2"}});

    auto& sp = newCell(p, "Cable S-parameters", "Coax: model versus Touchstone file",
        "Press F6. Two analyzers measure a cable: VNA 1 uses the built-in coax model, VNA 2 uses the file coax_25m.s2p. "
        "Any block can take a Touchstone file instead of its model (Properties: S-parameters).");
    Block* v1 = add(sp, "Network Analyzer", 60, 520, "VNA 1 (model)", {{"startMHz", 5}, {"stopMHz", 1002}, {"points", 401}});
    Block* l1 = add(sp, "Line", 360, 520, "Coax model", {{"lossLaw", "Coax (sqrt f)"}, {"lossDb", 6.7}, {"refFreqMHz", 1000}, {"delayNs", 125}});
    wire(sp, v1, l1); wire(sp, l1, v1);
    Block* v2 = add(sp, "Network Analyzer", 60, 760, "VNA 2 (file)", {{"startMHz", 5}, {"stopMHz", 1002}, {"points", 401}});
    Block* l2 = add(sp, "Line", 360, 760, "Coax file",
                    {{"sparamSource", "Touchstone file"}, {"sparamFile", QString(kTouchstoneDir) + "coax_25m.s2p"}});
    wire(sp, v2, l2); wire(sp, l2, v2);
    return p;
}

Project buildingBlocks() {
    Project p;
    p.setName("RF building blocks lab");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 120}};

    auto& sc = newCell(p, "Splitter, combiner, coupler", "Splitting and combining signals",
        "Press F5. A 20 dB coupler samples the signal for a monitor scope. A 2-way splitter divides it; one leg is 6 dB weaker; "
        "the combiner adds them again (coherently: amplitudes add, 1/sqrt(2) each). Compare the power at each scope: "
        "splitting costs 3 dB per output, and combining equal signals does not recover it for uncorrelated signals.");
    Block* src = add(sc, "Source", 60, 200, "Source", lteSource(2140, -10));
    Block* cpl = add(sc, "Coupler", 260, 200, "20 dB coupler", {{"couplingDb", 20}});
    Block* spl = add(sc, "Splitter", 460, 200, "Splitter", {{"ways", 2}});
    Block* att = add(sc, "Attenuator", 660, 380, "Leg B: 6 dB", {{"lossDb", 6}});
    Block* com = add(sc, "Combiner", 860, 200, "Combiner", {{"ways", 2}});
    wire(sc, src, cpl); wire(sc, cpl, 0, spl, 0); wire(sc, spl, 0, com, 0); wire(sc, spl, 1, att, 0); wire(sc, att, 0, com, 1);
    scope(sc, cpl, 1, 440, 440, "Scope: coupled monitor");
    scope(sc, att, 0, 850, 420, "Scope: leg B");
    scope(sc, com, 0, 1060, 200, "Scope: combined");

    auto& mx = newCell(p, "Mixer products (real passband)", "A mixer creates sum and difference products",
        "Press F5. Two tones at 990 and 1010 MHz are mixed with a 900 MHz LO. In the real-passband representation the mixer is an "
        "ideal multiplier: the scope after the mixer shows the difference products (90 and 110 MHz) and the sum products "
        "(1890 and 1910 MHz) with the same level. The IF filter keeps the wanted one. Try: change the LO frequency.");
    Block* ms = add(mx, "Source", 60, 200, "Two tones",
                    {{"mode", "Multitone"}, {"representation", "Real passband (wideband)"}, {"centerMHz", 1000}, {"sampleRateMHz", 4000},
                     {"toneCount", 2}, {"toneSpacingMHz", 20}, {"tonePowerDbm", -30}});
    Block* mm = add(mx, "Mixer", 260, 200, "Mixer", {{"loMHz", 900}, {"conversionGainDb", -7}});
    Block* mf = add(mx, "Filter", 460, 200, "IF filter", bandpass(100, 60, 4, 1));
    wire(mx, ms, mm); wire(mx, mm, mf);
    scope(mx, ms, 0, 230, 400, "Scope: RF");
    scope(mx, mm, 0, 430, 400, "Scope: mixer out");
    scope(mx, mf, 0, 630, 400, "Scope: IF filter out");

    auto& dp = newCell(p, "Diplexer and isolator", "Splitting a wideband signal into two bands",
        "Press F5. 40 carriers from 25 to 1000 MHz go through an isolator and a diplexer with a 450 MHz crossover. The low "
        "output carries the carriers below the crossover, the high output those above; around 450 MHz both are 3 dB down.");
    Block* ds = add(dp, "Source", 60, 200, "40 carriers",
                    {{"mode", "Multitone"}, {"representation", "Real passband (wideband)"}, {"centerMHz", 512.5}, {"sampleRateMHz", 2400},
                     {"toneCount", 40}, {"toneSpacingMHz", 25}, {"tonePowerDbm", -20}});
    Block* iso = add(dp, "Isolator", 260, 200, "Isolator", {});
    Block* dip = add(dp, "Diplexer", 460, 200, "Diplexer", {{"crossoverMHz", 450}});
    wire(dp, ds, iso); wire(dp, iso, dip);
    scope(dp, ds, 0, 230, 400, "Scope: input");
    scope(dp, dip, 0, 700, 140, "Scope: low band");
    scope(dp, dip, 1, 700, 300, "Scope: high band");
    return p;
}


Project circuitCells() {
    Project p;
    p.setName("Circuit-level cells: LC filter and LNA");
    p.settings = QJsonObject{{"fftSize", 8192}, {"rangeDb", 120}};

    auto& rx = newCell(p, "Front-end", "Receiver front-end made of two circuit-level cells",
        "Press F5: the graph shows the result. The LC filter and the LNA are Circuit Cell blocks: double-click one to open its circuit. The filter rejects "
        "the interferer at 1800 MHz. The LNA takes its gain from the circuit and its OIP3, OIP2, OP1dB and noise figure from the "
        "Nonlinear Parameters block of its cell. Try: change a capacitor of the filter and come back to this cell.");
    Block* wanted = add(rx, "Source", 60, 200, "Wanted signal", {{"mode", "LTE/NR-like OFDM"}, {"preset", kLte}, {"centerMHz", 2140}, {"powerDbm", -45},
                                                               {"thermalNoise", "On"}, {"oversampling", "8"}});
    Block* blocker = add(rx, "Source", 60, 340, "Interferer", {{"mode", "LTE/NR-like OFDM"}, {"preset", kLte}, {"centerMHz", 1800}, {"powerDbm", -30},
                                                              {"oversampling", "8"}});
    Block* sum = add(rx, "Combiner", 260, 260, "Antenna");
    Block* filter = add(rx, "Circuit Cell", 460, 260, "Band filter");
    Block* lna = add(rx, "Circuit Cell", 660, 260, "LNA");
    wire(rx, wanted, 0, sum, 0); wire(rx, blocker, 0, sum, 1);
    wire(rx, sum, filter); wire(rx, filter, lna);
    const Params at2140 = {{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 2140}};
    scope(rx, sum, 0, 420, 460, "Scope: antenna", kLte, at2140);
    scope(rx, lna, 0, 820, 460, "Scope: LNA out", kLte, at2140);

    auto& bench = newCell(p, "Front-end S-parameters", "Network analyzer bench of the front-end",
        "Press F6. The analyzer sweeps both circuits in cascade, including the reflections between them.");
    Block* vna = add(bench, "Network Analyzer", 60, 440, "VNA", {{"startMHz", 1500}, {"stopMHz", 2800}, {"points", 651}});
    Block* f2 = add(bench, "Circuit Cell", 260, 200, "Band filter");
    Block* a2 = add(bench, "Circuit Cell", 460, 200, "LNA");
    wire(bench, vna, f2); wire(bench, f2, a2); wire(bench, a2, vna);

    // Third-order Chebyshev band-pass filter, 0.1 dB ripple, 2140 MHz, 250 MHz wide.
    auto& lc = newCircuit(p, "LC band-pass", "Third-order LC band-pass filter, 2140 MHz",
        "Press F6. Chebyshev prototype, 0.1 dB ripple, 250 MHz wide. The inductors have Q = 80, which sets the insertion loss.", {140, 380}, {980, 380});
    const double pi = 3.14159265358979, w0 = 2 * pi * 2140e6, fbw = 250.0 / 2140.0, z0 = 50.0, g1 = 1.0316, g2 = 1.1474;
    const auto round3 = [](double v) { return QString::number(v, 'g', 4).toDouble(); };
    const Params shuntL = {{"nH", round3(fbw * z0 / (w0 * g1) * 1e9)}, {"q", 80}}, shuntC = {{"pF", round3(g1 / (fbw * w0 * z0) * 1e12)}, {"q", 400}};
    Block *in = named(lc, "P1"), *out = named(lc, "P2");
    Block* ls = add(lc, "Inductor", 480, 380, "L2", {{"nH", round3(g2 * z0 / (fbw * w0) * 1e9)}, {"q", 80}});
    Block* cs = add(lc, "Capacitor", 640, 380, "C2", {{"pF", round3(fbw / (w0 * z0 * g2) * 1e12)}, {"q", 400}});
    join(lc, in, 1, ls, 1); join(lc, ls, 2, cs, 1); join(lc, cs, 2, out, 1);
    shunt(lc, "Inductor", 220, 460, "L1", shuntL, in, 1);
    shunt(lc, "Capacitor", 340, 460, "C1", shuntC, in, 1);
    shunt(lc, "Inductor", 760, 460, "L3", shuntL, out, 1);
    shunt(lc, "Capacitor", 880, 460, "C3", shuntC, out, 1);
    named(lc, "Sweep")->setParameter("startMHz", 1500);
    named(lc, "Sweep")->setParameter("stopMHz", 2800);

    // Shunt-feedback amplifier: matched to 50 ohm when Rf = gm Z0^2, then S21 = 1 - Rf / Z0.
    auto& amp = newCircuit(p, "Feedback LNA", "Shunt-feedback LNA, small-signal equivalent circuit",
        "Press F6. Transistor model (Cgs, gm, Cds) with resistive feedback, matched when Rf = gm x 50 x 50. S-parameters are linear: "
        "the OIP3, OIP2, OP1dB and noise figure of the cell are in the Nonlinear Parameters block.", {140, 400}, {980, 400});
    in = named(amp, "P1"); out = named(amp, "P2");
    Block* cin = add(amp, "Capacitor", 260, 400, "Cin", {{"pF", 22}});
    Block* line = add(amp, "Transmission Line", 400, 400, "Input line", {{"z0", 50}, {"degrees", 20}, {"refMHz", 2140}});
    Block* gm = add(amp, "VCCS", 640, 420, "gm", {{"gmMs", 140}, {"delayPs", 2}});
    Block* rf = add(amp, "Resistor", 640, 300, "Rf", {{"ohms", 350}});
    Block* cout = add(amp, "Capacitor", 860, 400, "Cout", {{"pF", 22}});
    join(amp, in, 1, cin, 1); join(amp, cin, 2, line, 1); join(amp, line, 2, gm, 1);
    join(amp, rf, 1, gm, 1); join(amp, rf, 2, gm, 3); join(amp, gm, 3, cout, 1); join(amp, cout, 2, out, 1);
    join(amp, gm, 2, add(amp, "Ground", 600, 480, "Ground"), 1);
    join(amp, gm, 4, add(amp, "Ground", 680, 480, "Ground"), 1);
    shunt(amp, "Capacitor", 520, 480, "Cgs", {{"pF", 0.25}}, line, 2);
    shunt(amp, "Capacitor", 760, 480, "Cds", {{"pF", 0.12}}, cout, 1);
    named(amp, "Sweep")->setParameter("startMHz", 500);
    named(amp, "Sweep")->setParameter("stopMHz", 4000);
    for (const auto& [key, value] : Params{{"model", "Nonlinear"}, {"oip3Dbm", 28}, {"oip2Dbm", 42}, {"op1dBDbm", 17}, {"noise", "Given"}, {"noiseFigureDb", 1.8}}) {
        named(amp, "Nonlinear")->setParameter(key, value);
    }

    rx.addGraph({"Spectrum 1", {60, 620, 760, 420}});
    bench.addGraph({"Network 1", {680, 140, 620, 380}});
    lc.addGraph({"Network 1", {560, 60, 560, 280}});
    amp.addGraph({"Network 1", {620, 60, 500, 200}});

    for (Block* b : {filter, f2}) b->setParameter("cell", "LC band-pass");
    for (Block* b : {lna, a2}) b->setParameter("cell", "Feedback LNA");
    return p;
}

/// Multiband LTE repeater (downlink): five carriers in two bands, per-band filter and amplifier chains,
/// a band combiner, the output PA and filter. Shipped as a file only (examples/extra), not in the Examples window.
Project lteRepeater() {
    Project p;
    p.setName("Multiband LTE repeater (B20 + B8 downlink)");
    p.settings = QJsonObject{{"fftSize", 16384}, {"rangeDb", 120}};

    auto& c = newCell(p, "Downlink repeater", "Multiband LTE repeater, downlink path (band 20 + band 8)",
        "Press F5. Three LTE 10 MHz carriers of band 20 (796, 806, 816 MHz) and two of band 8 (930, 945 MHz) arrive from the donor "
        "antenna at -60 dBm each. Every band has its own filter (Chebyshev I for B20, elliptic for B8), low-noise amplifier, gain "
        "control pad and amplifier; the bands are combined, amplified by the output PA (about 7 dB below compression) and filtered "
        "towards the service antenna. Spectrum 1: PA output and service antenna with the out-of-block emission measurements; "
        "Spectrum 2: the donor inputs; Spectrum 3: the branch outputs. Try: raise the PA drive (the gain of the band amplifiers) and watch the "
        "intermodulation between the carriers and the bands.", "A2");
    auto carrier = [&](double x, double y, const QString& name, double mhz) {
        return add(c, "Source", x, y, name, {{"mode", "LTE/NR-like OFDM"}, {"preset", "LTE 10 MHz"}, {"centerMHz", mhz}, {"powerDbm", -60},
                                              {"thermalNoise", "On"}, {"symbols", 20}});
    };
    // Band 20 branch
    Block* s1 = carrier(60, 120, "B20 carrier 796 MHz", 796);
    Block* s2 = carrier(60, 240, "B20 carrier 806 MHz", 806);
    Block* s3 = carrier(60, 360, "B20 carrier 816 MHz", 816);
    Block* c20 = add(c, "Combiner", 260, 240, "B20 donor signals", {{"ways", 3}, {"excessLossDb", 0}});
    Block* f20 = add(c, "Filter", 460, 260, "B20 filter (Chebyshev I)",
                     {{"approximation", "Chebyshev I"}, {"centerMHz", 806}, {"bandwidthMHz", 40}, {"order", 5}, {"rippleDb", 0.3}, {"insertionLossDb", 1.5}});
    Block* l20 = add(c, "Amplifier", 660, 260, "B20 LNA", amp(36, 2.5, 15, 28));
    Block* a20 = add(c, "Attenuator", 860, 260, "B20 gain control", {{"lossDb", 6}});
    Block* p20 = add(c, "Amplifier", 1060, 260, "B20 amplifier", amp(36, 4, 22, 35));
    wire(c, s1, 0, c20, 0); wire(c, s2, 0, c20, 1); wire(c, s3, 0, c20, 2);
    wire(c, c20, f20); wire(c, f20, l20); wire(c, l20, a20); wire(c, a20, p20);
    // Band 8 branch
    Block* s4 = carrier(60, 560, "B8 carrier 930 MHz", 930);
    Block* s5 = carrier(60, 680, "B8 carrier 945 MHz", 945);
    Block* c8 = add(c, "Combiner", 260, 620, "B8 donor signals", {{"ways", 2}, {"excessLossDb", 0}});
    Block* f8 = add(c, "Filter", 460, 640, "B8 filter (elliptic)",
                    {{"approximation", "Elliptic"}, {"centerMHz", 942.5}, {"bandwidthMHz", 40}, {"order", 5}, {"rippleDb", 0.3}, {"stopbandDb", 50}, {"insertionLossDb", 1.5}});
    Block* l8 = add(c, "Amplifier", 660, 640, "B8 LNA", amp(36, 2.5, 15, 28));
    Block* a8 = add(c, "Attenuator", 860, 640, "B8 gain control", {{"lossDb", 4}});
    Block* p8 = add(c, "Amplifier", 1060, 640, "B8 amplifier", amp(36, 4, 22, 35));
    wire(c, s4, 0, c8, 0); wire(c, s5, 0, c8, 1);
    wire(c, c8, f8); wire(c, f8, l8); wire(c, l8, a8); wire(c, a8, p8);
    // Output stage
    Block* cout = add(c, "Combiner", 1260, 330, "Band combiner", {{"ways", 2}, {"excessLossDb", 0.5}});
    Block* pa = add(c, "Amplifier", 1460, 330, "Output PA", amp(25, 6, 37, 50));
    Block* of = add(c, "Filter", 1660, 330, "Output filter", bandpass(875, 230, 4, 1));
    Block* ant = add(c, "Antenna", 1860, 330, "Service antenna", {{"gainDbi", 8}});
    wire(c, p20, 0, cout, 0); wire(c, p8, 0, cout, 1);
    wire(c, cout, pa); wire(c, pa, of); wire(c, of, ant);
    // Instruments: three displays.
    scope(c, ant, 0, 2060, 330, "Scope: service antenna", "Off", {{"display", "Spectrum 1"}});
    const Params b20block = {{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 806.0}, {"channelBwMHz", 30}, {"adjSpacingMHz", 30}, {"adjBwMHz", 30}, {"adjCount", 1}, {"display", "Spectrum 1"}};
    const Params b8block = {{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 937.5}, {"channelBwMHz", 30}, {"adjSpacingMHz", 30}, {"adjBwMHz", 30}, {"adjCount", 1}, {"display", "Spectrum 1"}};
    scope(c, pa, 0, 1640, 470, "Scope: PA out, B20 block", "Custom", b20block);
    scope(c, pa, 0, 1640, 600, "Scope: PA out, B8 block", "Custom", b8block);
    scope(c, c20, 0, 430, 440, "Scope: donor B20", "Off", {{"display", "Spectrum 2"}});
    scope(c, c8, 0, 430, 800, "Scope: donor B8", "Off", {{"display", "Spectrum 2"}});
    scope(c, p20, 0, 1030, 440, "Scope: B20 branch out", "Off", {{"display", "Spectrum 3"}});
    scope(c, p8, 0, 1030, 820, "Scope: B8 branch out", "Off", {{"display", "Spectrum 3"}});

    auto& sp = newCell(p, "Branch S-parameters", "Band filters, LNAs and amplifiers: S-parameters of the two branches",
        "Press F6. Network 1 shows the band-20 branch (Chebyshev I filter), Network 2 the band-8 branch (elliptic filter); each analyzer "
        "selects its own display. Compare the filter skirts: the elliptic filter has the steeper transition and ripple in the stopband.", "A3");
    auto branch = [&](const QString& tag, double lo, double hi, const QString& display, const Params& filt, double attDb, double y0) {
        Block* v = add(sp, "Network Analyzer", 60, y0 + 200, "VNA " + tag, {{"startMHz", lo}, {"stopMHz", hi}, {"points", 601}, {"display", display}});
        Block* f = add(sp, "Filter", 260, y0, tag + " filter", filt);
        Block* l = add(sp, "Amplifier", 460, y0, tag + " LNA", amp(36, 2.5, 15, 28));
        Block* a = add(sp, "Attenuator", 660, y0, tag + " gain control", {{"lossDb", attDb}});
        Block* t = add(sp, "Amplifier", 860, y0, tag + " amplifier", amp(36, 4, 22, 35));
        wire(sp, v, f); wire(sp, f, l); wire(sp, l, a); wire(sp, a, t); wire(sp, t, v);
    };
    branch("B20", 700, 1000, "Network 1",
           {{"approximation", "Chebyshev I"}, {"centerMHz", 806}, {"bandwidthMHz", 40}, {"order", 5}, {"rippleDb", 0.3}, {"insertionLossDb", 1.5}}, 6, 160);
    branch("B8", 700, 1000, "Network 2",
           {{"approximation", "Elliptic"}, {"centerMHz", 942.5}, {"bandwidthMHz", 40}, {"order", 5}, {"rippleDb", 0.3}, {"stopbandDb", 50}, {"insertionLossDb", 1.5}}, 4, 560);
    return p;
}


/// Image frequency: a wanted signal at 3500 MHz and a 20 dB stronger interferer at the image frequency
/// (2500 MHz) share one window; the mixer (LO 3000 MHz) folds both onto the 500 MHz IF.
Project imageFrequency() {
    Project p;
    p.setName("Image frequency and image rejection");
    p.settings = QJsonObject{{"fftSize", 16384}, {"rangeDb", 120}};
    const char* const kLte5 = "LTE 5 MHz";

    auto receiver = [&](Project::Cell& c, bool withImageFilter) {
        Block* wanted = add(c, "Source", 60, 140, "Wanted signal 3500 MHz",
                            {{"preset", kLte5}, {"centerMHz", 3500}, {"powerDbm", -70}, {"thermalNoise", "On"}, {"symbols", 12}});
        Block* image = add(c, "Source", 60, 300, "Interferer at the image 2500 MHz",
                           {{"preset", kLte5}, {"centerMHz", 2500}, {"powerDbm", -50}, {"symbols", 12}});
        Block* both = add(c, "Combiner", 260, 220, "Antenna: both signals", {{"ways", 2}, {"excessLossDb", 0}});
        Block* lna = add(c, "Amplifier", 460, 240, "LNA", amp(18, 2, 10, 22));
        wire(c, wanted, 0, both, 0);
        wire(c, image, 0, both, 1);
        wire(c, both, lna);
        Block* last = lna;
        double x = 660;
        Block* imgFilter = nullptr;
        if (withImageFilter) {
            imgFilter = add(c, "Filter", x, 240, "Image reject filter", bandpass(3500, 300, 3, 1.5));
            wire(c, last, imgFilter);
            last = imgFilter;
            x += 200;
        }
        Block* mix = add(c, "Mixer", x, 240, "Mixer (LO 3000 MHz)", {{"loMHz", 3000}, {"conversionGainDb", -7}, {"noiseFigureDb", 8}});
        Block* iff = add(c, "Filter", x + 200, 240, "IF filter 500 MHz", bandpass(500, 20, 5, 2));
        Block* ifa = add(c, "Amplifier", x + 400, 240, "IF amplifier", amp(25, 4, 15, 28));
        wire(c, last, mix); wire(c, mix, iff); wire(c, iff, ifa);
        scope(c, wanted, 0, 230, 80, "Scope: wanted alone", kLte5, {{"display", "Spectrum 3"}});
        scope(c, image, 0, 230, 440, "Scope: interferer alone", kLte5, {{"display", "Spectrum 3"}});
        scope(c, both, 0, 430, 440, "Scope: before the LNA", "Off", {{"display", "Spectrum 1"}});
        if (imgFilter) scope(c, imgFilter, 0, 630, 440, "Scope: after the image filter", "Off", {{"display", "Spectrum 1"}});
        scope(c, ifa, 0, x + 370, 440, "Scope: IF output", kLte5,
              {{"display", "Spectrum 2"}, {"channelReference", "Absolute frequency"}, {"channelOffsetMHz", 500.0}});
    };

    auto& a = newCell(p, "No image filter", "Receiver without image rejection",
        "Press F5. The wanted LTE signal (-70 dBm at 3500 MHz) and an interferer 20 dB stronger at the image frequency 2500 MHz "
        "(LO 3000 MHz - IF 500 MHz) enter the receiver together. The mixer converts |f - LO|: both land on the 500 MHz IF. "
        "Spectrum 2 (IF output) shows one signal, and its power is that of the interferer; the wanted signal is buried 20 dB below. "
        "Spectrum 1 shows the two inputs; Spectrum 3 each source alone. Nothing after the mixer can tell them apart.");
    receiver(a, false);

    auto& b = newCell(p, "With image filter", "Receiver with an image-reject filter before the mixer",
        "Press F5. A 300 MHz wide band-pass filter at 3500 MHz (3rd order, 1.5 dB loss) sits in front of the mixer: it passes the wanted "
        "signal and attenuates the image at 2500 MHz by about 50 dB. The IF output now carries the wanted signal, with the interferer "
        "about 30 dB below it. Compare the IF channel power with the previous cell. Try: change the filter order to 2 or 5, the bandwidth "
        "to 600 MHz, or move the LO above the RF (LO 4000 MHz: the image becomes 4500 MHz).");
    receiver(b, true);

    auto& c = newCell(p, "Image response (S-parameters)", "Where does a receiver listen? The two responses of a mixer",
        "Press F6. The analyzer sweeps the input (RF) frequency from 2000 to 4000 MHz through the LNA, the mixer and the 500 MHz IF filter. "
        "Without an image filter (Network 1) the receiver has TWO passbands: the wanted one at 3500 MHz and the image at 2500 MHz, "
        "symmetric around the LO at 3000 MHz. With the image filter (Network 2) the image response is suppressed by the filter attenuation. "
        "Use the markers on S21 to read the difference in dB.");
    auto bench = [&](const QString& tag, const QString& display, bool withFilter, double y) {
        Block* v = add(c, "Network Analyzer", 60, y + 200, "VNA " + tag, {{"startMHz", 2000}, {"stopMHz", 4000}, {"points", 801}, {"display", display}});
        Block* lna = add(c, "Amplifier", 260, y, tag + " LNA", amp(18, 2, 10, 22));
        wire(c, v, lna);
        Block* last = lna;
        double x = 460;
        if (withFilter) {
            Block* f = add(c, "Filter", x, y, "Image reject filter", bandpass(3500, 300, 3, 1.5));
            wire(c, last, f);
            last = f;
            x += 200;
        }
        Block* mix = add(c, "Mixer", x, y, "Mixer (LO 3000 MHz)", {{"loMHz", 3000}});
        Block* iff = add(c, "Filter", x + 200, y, "IF filter 500 MHz", bandpass(500, 20, 5, 2));
        wire(c, last, mix); wire(c, mix, iff); wire(c, iff, v);
    };
    bench("no image filter", "Network 1", false, 160);
    bench("with image filter", "Network 2", true, 560);
    return p;
}

/// HF SSB transmitter and receiver at 14.2 MHz. Both use the same frequency plan: 455 kHz <-> 45 MHz (LO 45.455 MHz)
/// <-> 14.2 MHz (LO 59.2 MHz). Each mixer has its LO above the signal, so the two spectral inversions cancel.
Project hfTransceiver() {
    Project p;
    p.setName("HF SSB transmitter and receiver (double conversion)");
    p.settings = QJsonObject{{"fftSize", 16384}, {"rangeDb", 120}};
    const double kRf = 14.2, kIf1 = 45, kIf2 = 0.455, kLo1 = 59.2, kLo2 = 45.455;
    // Channel power in the 2.4 kHz of an SSB voice channel at `mhz`.
    auto voice = [](double mhz, const QString& display) {
        return Params{{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", mhz}, {"channelBwMHz", 0.0024},
                      {"adjSpacingMHz", 0.004}, {"adjBwMHz", 0.0024}, {"adjCount", 1}, {"display", display}};
    };
    auto mixer = [](double lo, double iip3, double ip1db) {
        return Params{{"loMHz", lo}, {"conversionGainDb", -6.5}, {"noiseFigureDb", 7}, {"iip3Dbm", iip3}, {"ip1dBDbm", ip1db}};
    };
    const Params ssbFilter = {{"approximation", "Chebyshev I"}, {"rippleDb", 0.5}, {"centerMHz", kIf2}, {"bandwidthMHz", 0.0028}, {"order", 8}, {"insertionLossDb", 4}};
    const Params lowPass30 = {{"response", "Low-pass"}, {"centerMHz", 30}, {"order", 7}, {"insertionLossDb", 0.5}};
    const Params harmonicFilter = {{"response", "Low-pass"}, {"approximation", "Chebyshev I"}, {"rippleDb", 0.1}, {"centerMHz", 17}, {"order", 5}, {"insertionLossDb", 0.4}};
    const Params pa = {{"gainDb", 23}, {"noiseFigureDb", 8}, {"op1dBDbm", 51}, {"oip3Dbm", 60}, {"oip2Dbm", 75}};

    auto& tx = newCell(p, "Transmitter", "HF SSB transmitter, 14.2 MHz, 100 W PEP",
        "Press F5. Two audio tones 1.2 kHz apart, the usual test of an SSB transmitter, leave the exciter at 455 kHz and go up to 45 MHz "
        "and then down to 14.2 MHz. The PA gives 100 W peak envelope power (47 dBm average for two tones). The graph shows the "
        "intermodulation at the PA: adjacent channel = third-order products. Try: lower both tones by 3 dB and compare.", "A2");
    Block* ex = add(tx, "Source", 60, 200, "SSB exciter (two tones)",
                    {{"mode", "Two-tone"}, {"centerMHz", kIf2}, {"tonePowerDbm", -20}, {"toneSpacingMHz", 0.0012}, {"sampleRateMHz", 0.02}});
    Block* t1 = add(tx, "Filter", 240, 200, "SSB filter 455 kHz", ssbFilter);
    Block* t2 = add(tx, "Mixer", 420, 200, "Mixer 1 (LO 45.455 MHz)", mixer(kLo2, 15, 2));
    Block* t3 = add(tx, "Filter", 600, 200, "First IF filter 45 MHz", bandpass(kIf1, 0.015, 4, 3));
    Block* t4 = add(tx, "Amplifier", 780, 200, "IF amplifier", amp(20, 4, 17, 30));
    Block* t5 = add(tx, "Mixer", 960, 200, "Mixer 2 (LO 59.2 MHz)", mixer(kLo1, 27, 14));
    Block* t6 = add(tx, "Filter", 1140, 200, "Low-pass 30 MHz", lowPass30);
    Block* t7 = add(tx, "Amplifier", 1320, 200, "Pre-driver", amp(21, 5, 20, 32));
    Block* t8 = add(tx, "Amplifier", 1500, 200, "Driver", amp(22, 6, 37, 48));
    Block* t9 = add(tx, "Amplifier", 1680, 200, "Power amplifier 100 W", pa);
    Block* t10 = add(tx, "Filter", 1860, 200, "Harmonic filter 17 MHz", harmonicFilter);
    const std::vector<Block*> chain = {ex, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10};
    for (std::size_t i = 1; i < chain.size(); ++i) wire(tx, chain[i - 1], chain[i]);
    const auto imd = [&](double mhz, const QString& display) {
        return Params{{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", mhz}, {"channelBwMHz", 0.0016},
                      {"adjSpacingMHz", 0.0018}, {"adjBwMHz", 0.0004}, {"adjCount", 1}, {"display", display}};
    };
    scope(tx, ex, 0, 230, 400, "Scope: exciter 455 kHz", "Custom", imd(kIf2, "Spectrum 2"));
    scope(tx, t4, 0, 950, 400, "Scope: first IF 45 MHz", "Custom", imd(kIf1, "Spectrum 3"));
    scope(tx, t8, 0, 1670, 400, "Scope: driver out", "Custom", imd(kRf, "Spectrum 1"));
    scope(tx, t10, 0, 2040, 400, "Scope: antenna socket", "Custom", imd(kRf, "Spectrum 1"));

    auto& hm = newCell(p, "PA harmonics", "Harmonics of the power amplifier (real passband)",
        "Press F5. The same PA and output, simulated from 0 to 100 MHz with the real waveform, so that its harmonics appear at 28.4, "
        "42.6 ... MHz. The harmonic filter must bring them at least 43 dB below the carrier (FCC 97.307, below 30 MHz). "
        "Try: move the cutoff of the filter to 30 MHz: the second harmonic goes through.");
    Block* hs = add(hm, "Source", 60, 200, "Driver output",
                    {{"mode", "Multitone"}, {"representation", "Real passband (wideband)"}, {"centerMHz", kRf}, {"sampleRateMHz", 200},
                     {"toneCount", 2}, {"toneSpacingMHz", 0.05}, {"tonePowerDbm", 21.4}, {"phases", "Aligned"}});
    Block* hp = add(hm, "Amplifier", 300, 200, "Power amplifier 100 W", pa);
    Block* hf = add(hm, "Filter", 540, 200, "Harmonic filter 17 MHz", harmonicFilter);
    wire(hm, hs, hp); wire(hm, hp, hf);
    const Params harmonics = {{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", kRf}, {"channelBwMHz", 1},
                              {"adjSpacingMHz", kRf}, {"adjBwMHz", 1}, {"adjCount", 2}};
    scope(hm, hp, 0, 510, 400, "Scope: PA out", "Custom", harmonics);
    scope(hm, hf, 0, 750, 400, "Scope: antenna socket", "Custom", harmonics);

    auto& rx = newCell(p, "Receiver", "HF SSB receiver with a skywave link",
        "Press F5. The transmitter arrives by one ionospheric hop (1000 km). Two strong stations 20 and 40 kHz higher produce a "
        "third-order product exactly on the wanted channel. External noise at HF is far above the thermal noise, so the "
        "receiver needs linearity and not a low noise figure. Spectrum 1: antenna; Spectrum 2: first IF; Spectrum 3: ADC. "
        "Try: raise the interferers by 10 dB, and switch the wanted signal off (-150 dBm).", "A2");
    Block* ws = add(rx, "Source", 60, 200, "Transmitter: SSB voice, 20 W average",
                    {{"mode", "Multitone"}, {"centerMHz", kRf}, {"sampleRateMHz", 0.1}, {"toneCount", 24}, {"toneSpacingMHz", 0.0001},
                     {"tonePowerDbm", 29.2}, {"thermalNoise", "On"}});
    Block* a1 = add(rx, "Antenna", 240, 200, "Transmit dipole", {{"gainDbi", 2}});
    Block* sky = add(rx, "Path Loss", 420, 200, "Skywave, one hop (1170 km path)",
                     {{"model", "Free space (Friis)"}, {"distanceM", 1170000}, {"extraLossDb", 9}});
    Block* a2 = add(rx, "Antenna", 600, 200, "Receive dipole", {{"gainDbi", 2}});
    Block* qrm = add(rx, "Source", 600, 360, "Interferers 14.22 and 14.24 MHz",
                     {{"mode", "Two-tone"}, {"centerMHz", 14.23}, {"tonePowerDbm", -27}, {"toneSpacingMHz", 0.02}, {"sampleRateMHz", 0.1}});
    Block* sum = add(rx, "Combiner", 780, 240, "Antenna: all signals", {{"ways", 2}, {"excessLossDb", 0}});
    Block* ext = add(rx, "Amplifier", 960, 260, "External noise (rural, Fa 35 dB)", {{"gainDb", 0}, {"noiseFigureDb", 35.3}, {"op1dBDbm", 80}, {"oip3Dbm", 90}, {"oip2Dbm", 150}});
    Block* pre = add(rx, "Filter", 1140, 260, "Preselector", bandpass(kRf, 5, 3, 1));
    Block* lpf = add(rx, "Filter", 1320, 260, "Low-pass 30 MHz", lowPass30);
    Block* rfa = add(rx, "Amplifier", 1500, 260, "RF amplifier", amp(10, 5, 26, 40));
    Block* m1 = add(rx, "Mixer", 1680, 260, "Mixer 1 (LO 59.2 MHz)", mixer(kLo1, 27, 14));
    Block* roof = add(rx, "Filter", 1860, 260, "Roofing filter 45 MHz", bandpass(kIf1, 0.015, 4, 3));
    Block* i1 = add(rx, "Amplifier", 60, 640, "First IF amplifier", amp(20, 4, 17, 30));
    Block* m2 = add(rx, "Mixer", 240, 640, "Mixer 2 (LO 45.455 MHz)", mixer(kLo2, 15, 2));
    Block* ssb = add(rx, "Filter", 420, 640, "SSB filter 455 kHz", ssbFilter);
    Block* i2 = add(rx, "Amplifier", 600, 640, "Second IF amplifier (AGC)", amp(50, 6, 15, 27));
    Block* adc = add(rx, "ADC", 780, 640, "ADC", {{"bits", 16}, {"fullScaleDbm", 5}});
    wire(rx, ws, a1); wire(rx, a1, sky); wire(rx, sky, a2); wire(rx, a2, 0, sum, 0); wire(rx, qrm, 0, sum, 1);
    const std::vector<Block*> path = {sum, ext, pre, lpf, rfa, m1, roof, i1, m2, ssb, i2, adc};
    for (std::size_t i = 1; i < path.size(); ++i) wire(rx, path[i - 1], path[i]);
    scope(rx, ext, 0, 1110, 440, "Scope: antenna", "Custom", voice(kRf, "Spectrum 1"));
    scope(rx, m1, 0, 1830, 440, "Scope: mixer 1 out", "Custom", voice(kIf1, "Spectrum 2"));
    scope(rx, i1, 0, 240, 820, "Scope: roofing filter and IF amplifier", "Custom", voice(kIf1, "Spectrum 2"));
    scope(rx, adc, 0, 960, 640, "Scope: ADC out", "Custom", voice(kIf2, "Spectrum 3"));

    auto& nb = newCell(p, "Receiver noise budget", "The receiver alone: gain, noise figure and intercept point",
        "Press F5 and open the Cascade tab. The same receiver without external noise or interferers: the table shows its own gain, noise "
        "figure and OIP3 after each stage. Compare its noise figure (about 9 dB) with the external noise of the Receiver cell (35 dB): a "
        "better noise figure would not be heard. Try: set the gain of the RF amplifier to 0 dB.", "A2");
    const std::vector<Block*> budget = {
        add(nb, "Source", 60, 200, "SSB voice at the receiver input", {{"mode", "Multitone"}, {"centerMHz", kRf}, {"sampleRateMHz", 0.02}, {"toneCount", 24},
                                                 {"toneSpacingMHz", 0.0001}, {"tonePowerDbm", -95.7}, {"thermalNoise", "On"}}),
        add(nb, "Filter", 240, 200, "Preselector", bandpass(kRf, 5, 3, 1)), add(nb, "Filter", 420, 200, "Low-pass 30 MHz", lowPass30),
        add(nb, "Amplifier", 600, 200, "RF amplifier", amp(10, 5, 26, 40)), add(nb, "Mixer", 780, 200, "Mixer 1 (LO 59.2 MHz)", mixer(kLo1, 27, 14)),
        add(nb, "Filter", 960, 200, "Roofing filter 45 MHz", bandpass(kIf1, 0.015, 4, 3)), add(nb, "Amplifier", 1140, 200, "First IF amplifier", amp(20, 4, 17, 30)),
        add(nb, "Mixer", 1320, 200, "Mixer 2 (LO 45.455 MHz)", mixer(kLo2, 15, 2)), add(nb, "Filter", 1500, 200, "SSB filter 455 kHz", ssbFilter),
        add(nb, "Amplifier", 1680, 200, "Second IF amplifier (AGC)", amp(50, 6, 15, 27))};
    for (std::size_t i = 1; i < budget.size(); ++i) wire(nb, budget[i - 1], budget[i]);
    scope(nb, budget.front(), 0, 230, 400, "Scope: receiver input", "Custom", voice(kRf, "Spectrum 1"));
    scope(nb, budget[6], 0, 1310, 400, "Scope: first IF", "Custom", voice(kIf1, "Spectrum 2"));
    scope(nb, budget.back(), 0, 1860, 400, "Scope: second IF", "Custom", voice(kIf2, "Spectrum 3"));

    auto& sp = newCell(p, "Receiver selectivity", "Receiver rejection and selectivity",
        "Press F6. Network 1: the filters before the first mixer. Read S21 at 104.2 MHz (the image, LO 59.2 + IF 45) and at 45 MHz (a "
        "signal at the first IF). Network 2: the whole receiver, 20 kHz to each side of 14.2 MHz: the roofing filter "
        "and the SSB filter set the selectivity.");
    Block* v1 = add(sp, "Network Analyzer", 60, 360, "VNA front-end", {{"startMHz", 1}, {"stopMHz", 121}, {"points", 1201}, {"display", "Network 1"}});
    Block* f1 = add(sp, "Filter", 260, 160, "Preselector", bandpass(kRf, 5, 3, 1));
    Block* f2 = add(sp, "Filter", 460, 160, "Low-pass 30 MHz", lowPass30);
    wire(sp, v1, f1); wire(sp, f1, f2); wire(sp, f2, v1);
    Block* v2 = add(sp, "Network Analyzer", 60, 760, "VNA receiver", {{"startMHz", 14.18}, {"stopMHz", 14.22}, {"points", 801}, {"display", "Network 2"}});
    const std::vector<Block*> dut = {v2,
        add(sp, "Filter", 260, 560, "Preselector", bandpass(kRf, 5, 3, 1)), add(sp, "Amplifier", 460, 560, "RF amplifier", amp(10, 5, 26, 40)),
        add(sp, "Mixer", 660, 560, "Mixer 1 (LO 59.2 MHz)", mixer(kLo1, 27, 14)), add(sp, "Filter", 860, 560, "Roofing filter 45 MHz", bandpass(kIf1, 0.015, 4, 3)),
        add(sp, "Amplifier", 1060, 560, "First IF amplifier", amp(20, 4, 17, 30)), add(sp, "Mixer", 1260, 560, "Mixer 2 (LO 45.455 MHz)", mixer(kLo2, 15, 2)),
        add(sp, "Filter", 1460, 560, "SSB filter 455 kHz", ssbFilter)};
    for (std::size_t i = 1; i < dut.size(); ++i) wire(sp, dut[i - 1], dut[i]);
    wire(sp, dut.back(), v2);

    tx.addGraph({"Spectrum 1", {60, 600, 900, 460}});
    hm.addGraph({"Spectrum 1", {60, 560, 900, 420}});
    rx.addGraph({"Spectrum 1", {1140, 600, 840, 420}});
    return p;
}

/// Zero-IF (direct conversion) receiver at 2140 MHz: the LO is at the carrier, I and Q go through equal baseband
/// chains, and the digital part puts them together again.
Project zeroIfReceiver() {
    Project p;
    p.setName("Zero-IF receiver (direct conversion)");
    p.settings = QJsonObject{{"fftSize", 16384}, {"rangeDb", 120}};
    const char* const kLte5 = "LTE 5 MHz";
    const double kLo = 2140;

    const Params mixer = {{"loMHz", kLo}, {"conversionGainDb", 5}, {"noiseFigureDb", 12}, {"ip1dBDbm", 5}, {"iip3Dbm", 16}, {"iip2Dbm", 60},
                          {"gainImbalanceDb", 0.5}, {"phaseImbalanceDeg", 3}, {"loLeakageDbm", -65}};
    auto lowPass = [](double cutoffMHz) {
        return Params{{"response", "Low-pass"}, {"approximation", "Chebyshev I"}, {"rippleDb", 0.5}, {"centerMHz", cutoffMHz}, {"order", 5}, {"insertionLossDb", 1}};
    };
    auto at = [](double mhz, const QString& display) {
        return Params{{"channelReference", "Absolute frequency"}, {"channelOffsetMHz", mhz}, {"display", display}};
    };
    // Both sources have noise: each loses 3 dB in the combiner, and together they give the noise of one antenna.
    auto carrier = [&](Project::Cell& c, double y, const QString& name, double mhz, double dbmAtAntenna) {
        return add(c, "Source", 60, y, name, {{"preset", kLte5}, {"centerMHz", mhz}, {"powerDbm", dbmAtAntenna + 3}, {"thermalNoise", "On"}, {"symbols", 40}});
    };
    struct Receiver { Block *antenna, *mixer, *i, *out; };
    auto receiver = [&](Project::Cell& c, Block* first, Block* second, double cutoffMHz, double basebandGain) {
        Block* antenna = add(c, "Combiner", 260, 200, "Antenna: both signals", {{"ways", 2}, {"excessLossDb", 0}});
        wire(c, first, 0, antenna, 0); wire(c, second, 0, antenna, 1);
        Block* band = add(c, "Filter", 460, 200, "Band filter", bandpass(kLo, 60, 3, 1.5));
        Block* lna = add(c, "Amplifier", 660, 200, "LNA", amp(18, 1.5, 5, 17));
        Block* mix = add(c, "Quadrature Mixer", 860, 200, "I/Q mixer (LO 2140 MHz)", mixer);
        Block* join = add(c, "I/Q Combiner", 1660, 200, "Digital: I + jQ", {{"removeDc", "On"}});
        wire(c, antenna, band); wire(c, band, lna); wire(c, lna, mix);
        Block* filterI = nullptr;
        for (int port = 0; port < 2; ++port) {
            const QString path = port == 0 ? "I " : "Q ";
            const double y = port == 0 ? 120 : 300;
            Block* f = add(c, "Filter", 1060, y, path + "channel filter", lowPass(cutoffMHz));
            Block* a = add(c, "Amplifier", 1260, y, path + "baseband amplifier",
                           {{"gainDb", basebandGain}, {"noiseFigureDb", 15}, {"op1dBDbm", 15}, {"oip3Dbm", 27}, {"oip2Dbm", 60}});
            Block* d = add(c, "ADC", 1460, y, path + "ADC", {{"bits", 12}, {"fullScaleDbm", 10}});
            wire(c, mix, port, f, 0); wire(c, f, a); wire(c, a, d); wire(c, d, 0, join, port);
            if (port == 0) filterI = f;
        }
        return Receiver{antenna, mix, filterI, join};
    };

    auto& rx = newCell(p, "Receiver", "Zero-IF receiver: 2140 MHz to baseband in one step",
        "Press F5. An LTE 5 MHz channel (-85 dBm) and a neighbour 10 MHz higher and 25 dB stronger. The LO is at the centre of the wanted "
        "channel, so there is no image filter and no IF: two low-pass filters select the channel. Spectrum 1: antenna; "
        "Spectrum 2: I before and after its filter (a real signal, 0 Hz on the left); Spectrum 3: I + jQ. Try: move the LO to 2150 MHz.", "A2");
    const Receiver r = receiver(rx, carrier(rx, 120, "Wanted channel 2140 MHz", kLo, -85), carrier(rx, 300, "Neighbour 2150 MHz", 2150, -60), 2.5, 45);
    scope(rx, r.antenna, 0, 430, 460, "Scope: antenna", kLte5, at(kLo, "Spectrum 1"));
    scope(rx, r.mixer, 0, 1060, 460, "Scope: I at the mixer", "Off", {{"display", "Spectrum 2"}});
    scope(rx, r.i, 0, 1260, 460, "Scope: I after the filter", "Off", {{"display", "Spectrum 2"}});
    scope(rx, r.out, 0, 1860, 200, "Scope: I + jQ", kLte5, at(0, "Spectrum 3"))->setParameter("evm", "On");

    auto& im = newCell(p, "I-Q imbalance", "Two carriers around the LO: the image of the strong one falls on the weak one",
        "Press F5. One zero-IF receiver takes two carriers, 5 MHz below and above its LO, as in a base station. The strong one (2145 MHz, "
        "-55 dBm) has its image at 2135 MHz, where the weak one (-85 dBm) is. With 0.5 dB and 3 degrees of imbalance the image is "
        "28 dB down, and still stronger than the weak carrier. Try: set both imbalances of the I/Q mixer to 0.", "A2");
    const Receiver b = receiver(im, carrier(im, 120, "Weak carrier 2135 MHz", 2135, -85), carrier(im, 300, "Strong carrier 2145 MHz", 2145, -55), 8, 25);
    scope(im, b.antenna, 0, 430, 460, "Scope: antenna", kLte5, at(2135, "Spectrum 1"));
    scope(im, b.out, 0, 1860, 120, "Scope: weak carrier", kLte5, at(-5, "Spectrum 3"));
    scope(im, b.out, 0, 1860, 300, "Scope: strong carrier", kLte5, at(5, "Spectrum 3"));

    auto& dc = newCell(p, "DC offset and IP2", "What falls on 0 Hz: LO leakage and second-order distortion",
        "Press F5. The wanted channel (-85 dBm) with two strong tones 15 and 16 MHz above it. The mixer turns their difference, 1 MHz, into a "
        "line inside the channel, and its own LO leakage into a DC offset. No analog filter after "
        "the mixer can remove them. Try: set Remove the DC offset to Off; lower the input IP2 of the mixer to 40 dBm.", "A2");
    Block* blocker = add(dc, "Source", 60, 300, "Two tones 2155 and 2156 MHz", {{"mode", "Two-tone"}, {"centerMHz", 2155.5}, {"tonePowerDbm", -22},
                                                                       {"toneSpacingMHz", 1}, {"thermalNoise", "On"}});
    const Receiver d = receiver(dc, carrier(dc, 120, "Wanted channel 2140 MHz", kLo, -85), blocker, 2.5, 25);
    scope(dc, d.antenna, 0, 430, 460, "Scope: antenna", kLte5, at(kLo, "Spectrum 1"));
    scope(dc, d.mixer, 0, 1060, 460, "Scope: I at the mixer", "Off", {{"display", "Spectrum 2"}});
    scope(dc, d.out, 0, 1860, 200, "Scope: I + jQ", kLte5, at(0, "Spectrum 3"));

    auto& sp = newCell(p, "Receiver selectivity", "One passband, centred on the LO",
        "Press F6. The analyzer sweeps the RF frequency through the band filter, the LNA, the I/Q mixer and the low-pass filter of the I path. The low-pass "
        "filter becomes a band-pass filter around the LO. Compare with example 09, cell 3, where the superheterodyne receiver has two "
        "passbands. Try: change the LO frequency: the passband follows it.");
    const std::vector<Block*> loop = {
        add(sp, "Network Analyzer", 60, 440, "VNA", {{"startMHz", 2120}, {"stopMHz", 2160}, {"points", 801}}),
        add(sp, "Filter", 260, 200, "Band filter", bandpass(kLo, 60, 3, 1.5)), add(sp, "Amplifier", 460, 200, "LNA", amp(18, 1.5, 5, 17)),
        add(sp, "Quadrature Mixer", 660, 200, "I/Q mixer (LO 2140 MHz)", mixer), add(sp, "Filter", 860, 200, "I channel filter", lowPass(2.5))};
    for (std::size_t i = 1; i < loop.size(); ++i) wire(sp, loop[i - 1], loop[i]);
    wire(sp, loop.back(), loop.front());

    auto& pn = newCell(p, "LO phase noise", "LO phase noise: same spectrum, worse EVM",
        "Press F5. Two I/Q mixers receive the same LTE channel. The LO of the lower one has a phase noise of -95 dBc/Hz at 1 MHz and a loop "
        "bandwidth of 100 kHz. The spectra are almost the same, but the points of the constellation spread, and the "
        "EVM measures it. Try: a phase noise of -105 dBc/Hz, or 64-QAM in the source.");
    Block* ps = add(pn, "Source", 60, 220, "LTE 5 MHz, 16-QAM", {{"preset", kLte5}, {"centerMHz", kLo}, {"powerDbm", -50}, {"qam", "16"}, {"thermalNoise", "On"}, {"symbols", 60}});
    Block* split = add(pn, "Splitter", 260, 220, "Splitter");
    wire(pn, ps, split);
    for (int i = 0; i < 2; ++i) {
        const double y = i == 0 ? 120 : 320;
        const QString which = i == 0 ? "clean LO" : "noisy LO";
        Block* mix = add(pn, "Quadrature Mixer", 480, y, "Mixer, " + which, {{"loMHz", kLo}, {"gainImbalanceDb", 0}, {"phaseImbalanceDeg", 0}, {"loLeakageDbm", -120},
                                                              {"phaseNoiseDbcHz", i == 0 ? -200 : -95}, {"loopBandwidthKHz", 100}});
        Block* join = add(pn, "I/Q Combiner", 700, y, "I + jQ, " + which);
        wire(pn, split, i, mix, 0); wire(pn, mix, 0, join, 0); wire(pn, mix, 1, join, 1);
        Block* s = scope(pn, join, 0, 920, y, "Scope: " + which, kLte5, at(0, "Spectrum 2"));
        s->setParameter("evm", "On");
        QJsonObject ticks = pn.displays["Spectrum 1"].toObject()["traces"].toObject();
        ticks[QString::number(s->id())] = true;
        pn.displays["Spectrum 1"] = QJsonObject{{"traces", ticks}};
    }
    pn.displays["Spectrum 2"] = QJsonObject{{"mode", 1}};
    pn.addGraph({"Spectrum 1", {60, 520, 720, 440}});
    pn.addGraph({"Spectrum 2", {820, 520, 440, 440}, "Constellation"});

    rx.addGraph({"Spectrum 1", {60, 620, 820, 420}});
    rx.addGraph({"Spectrum 3", {940, 620, 820, 420}});
    im.addGraph({"Spectrum 1", {60, 620, 820, 420}});
    im.addGraph({"Spectrum 3", {940, 620, 820, 420}});
    dc.addGraph({"Spectrum 1", {60, 620, 820, 420}});
    dc.addGraph({"Spectrum 3", {940, 620, 820, 420}});
    return p;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: make_examples <examples-dir>\n");
        return 2;
    }
    const QString dir = argv[1];
    QDir().mkpath(dir);

    const std::vector<std::pair<QString, Project>> examples = [] {
        std::vector<std::pair<QString, Project>> v;
        v.emplace_back("01_lte_transmitter_linearity", lteTransmitter());
        v.emplace_back("02_5g_nr_n78_receiver_frontend", nrReceiver());
        v.emplace_back("03_5g_nr_downlink_link_budget", nrLink());
        v.emplace_back("04_5g_nr_n78_transmitter_aclr", nrTransmitter());
        v.emplace_back("05_wifi6_80mhz_indoor_link", wifiLink());
        v.emplace_back("06_satellite_ku_downlink_lnb", satellite());
        v.emplace_back("07_catv_wideband_downstream", catv());
        v.emplace_back("08_rf_building_blocks_lab", buildingBlocks());
        v.emplace_back("09_image_frequency_and_rejection", imageFrequency());
        v.emplace_back("10_circuit_level_cells", circuitCells());
        v.emplace_back("11_hf_ssb_transmitter_receiver", hfTransceiver());
        v.emplace_back("12_zero_if_receiver", zeroIfReceiver());
        return v;
    }();

    // Files that ship with the project but are not embedded in the program (not in the Examples window).
    std::vector<std::pair<QString, Project>> extras;
    extras.emplace_back("extra/multiband_lte_repeater", lteRepeater());
    QDir().mkpath(dir + "/extra");

    int errors = 0;
    auto writeAndCheck = [&](const QString& name, const Project& project) -> bool {
        const QByteArray json = QJsonDocument(project.toJson()).toJson();
        QFile out(dir + "/" + name + ".rfproj");
        if (!out.open(QIODevice::WriteOnly)) { std::fprintf(stderr, "cannot write %s\n", qPrintable(out.fileName())); return false; }
        out.write(json);
        out.close();

        // Validate: reload with resource paths pointing at the real folder, then simulate every cell.
        QByteArray resolved = json;
        resolved.replace(":/examples", dir.toUtf8());
        Project check;
        QString error;
        if (!check.fromJson(QJsonDocument::fromJson(resolved).object(), &error)) { std::fprintf(stderr, "%s: reload failed: %s\n", qPrintable(name), qPrintable(error)); return false; }
        for (int i = 0; i < check.cellCount(); ++i) {
            const SimulationResult sim = runSimulation(check.cell(i).circuit);
            const NetworkAnalysisResult net = runNetworkAnalysis(check.cell(i).circuit);
            const NoiseAnalysisResult noise = runNoiseAnalysis(check.cell(i).circuit);
            const InterceptAnalysisResult intercepts = runInterceptAnalysis(check.cell(i).circuit);
            for (const QString& line : sim.log + net.log + noise.log + intercepts.log) {
                if (line.contains("ERROR")) { std::fprintf(stderr, "%s / %s: %s\n", qPrintable(name), qPrintable(check.cell(i).name), qPrintable(line)); ++errors; }
            }
        }
        std::printf("wrote %s (%d cells)\n", qPrintable(out.fileName()), project.cellCount());
        return true;
    };
    for (const auto& [name, project] : examples) {
        if (!writeAndCheck(name, project)) return 1;
    }
    for (const auto& [name, project] : extras) {
        if (!writeAndCheck(name, project)) return 1;
    }
    return errors ? 1 : 0;
}
