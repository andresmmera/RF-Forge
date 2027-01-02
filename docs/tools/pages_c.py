import json, os
import examples as shipped
from lib import *

def examples():
    lead = 'Twelve ready-made projects, each a small lesson, grouped by RF architecture. Click <b>Examples</b> on the toolbar to read about them inside the program and to open them, press F5 (or F6 for S-parameters), and follow the experiments.'
    groups = shipped.groups()
    body = '<h2>The examples by architecture</h2><p>The <b>architecture</b> of a radio is the order of its blocks and the frequencies at which it filters, amplifies and digitizes. The <b>Examples</b> window (<kbd>Ctrl</kbd>+<kbd>E</kbd>) shows the same groups and numbers as this page, with a picture of every schematic.</p>'
    body += table(['Architecture', 'Signal path', 'Examples'],
                  [['<b>%s</b>' % esc(g['name']), g['chain'] or '&ndash;', '<br>'.join('%s %s' % (e['num'], e['title']) for e in g['examples'])] for g in groups]
                  + [['<b>On-frequency repeaters</b>', 'Donor antenna &rarr; one filter and amplifier chain per band &rarr; combiner &rarr; PA &rarr; service antenna', 'Multiband LTE repeater (a file, not in the Examples window)']])
    body += """<h2>Architectures without an example</h2>
<p>No example covers these common architectures yet. The last column says whether the present blocks are enough to draw one.</p>""" + table(['Architecture', 'Idea', 'With the present blocks'], [
     ['Direct RF sampling receiver', 'Filter, LNA and an ADC at RF; the conversion is digital', 'Yes: give the ADC a sampling rate, and add the interferers that alias; clock jitter is not modelled'],
     ['Low-IF and image-reject receivers (Hartley, Weaver)', 'I and Q paths cancel the image instead of a filter', 'Partly: with the LO beside the channel, the Quadrature Mixer and the I/Q Combiner separate the channel from its image (see the question of example 12). The analog versions need a phase shifter'],
     ['Direct conversion (I/Q) transmitter', 'I and Q modulate the carrier directly; LO leakage and I/Q imbalance limit it', 'No: the Quadrature Mixer only converts down; needs a quadrature modulator'],
     ['High-efficiency transmitters (Doherty, envelope tracking, outphasing, polar)', 'Keep the PA efficient at back-off', 'No: the amplifier has no efficiency or supply model'],
     ['Phased arrays and beamforming', 'Many antennas with controlled phases', 'No: needs a phase shifter and an array; the Antenna block has only a total gain'],
    ])
    for g in groups:
        body += '<h2>%s</h2><p>%s %s</p>' % (esc(g['name']), esc(g['summary']), g['about'])
        if g['chain']: body += '<p><b>Signal path:</b> %s</p>' % g['chain']
        for e in g['examples']:
            chapters = ('Chapters' if len(e['chapters']) > 1 else 'Chapter') + ' ' + ', '.join(map(str, e['chapters']))
            body += '<h3>%s &mdash; %s</h3><p><i>%s.</i> %s</p>%s' % (e['num'], e['title'], chapters, e['text'], e['how'])
            body += '<p><b>What to look at</b></p><ul>' + ''.join('<li>%s</li>' % o for o in e['look']) + '</ul>'
            body += callout('try', 'Question', e['question'])
    body += '<h2>Pictures</h2>'
    body += figure(img('ui_image_no_filter.png', 'Image frequency'), 'Example 09, cell 1: without an image filter the interferer at 2500 MHz appears at the 500 MHz IF.') + figure(img('ui_image_with_filter.png', 'Image rejection'), 'Example 09, cell 2: with the image filter the IF contains only the wanted signal.') + figure(img('ui_image_sparams.png', 'Image response'), 'Example 09, cell 3: the receiver listens at 3500 MHz and at the image 2500 MHz.')
    body += figure(img('ui_mixer_products.png', 'Mixer products'), 'Example 08, cell 2: the real-passband mixer creates sum and difference products.')
    body += figure(img('ui_circuit_cell.png', 'Circuit-level cell'), 'Example 10: the circuit of the LNA with its S-parameters.')
    body += '''<h2>On-frequency repeaters</h2>
<p>A repeater receives, amplifies and transmits again at the same frequency. Its gain is limited by the isolation between its two antennas, which this example does not model.</p>
<h3>Extra: multiband LTE repeater (not in the Examples window)</h3>
<p>The file <code>examples/extra/multiband_lte_repeater.rfproj</code> is not listed in the Examples window: open it with <b>File &#9656; Open project</b>. It models the downlink path of a <b>two-band repeater</b> with <b>five sources</b>: three LTE 10 MHz carriers of band 20 (796, 806, 816 MHz) and two of band 8 (930, 945 MHz), each &minus;60 dBm at the donor antenna, with thermal noise.</p>
<ul>
<li>Each band has its own chain: a combiner that merges the carriers (they come from different sources with different centre frequencies; the combiner resamples them onto a common window), a band filter (Chebyshev I for band 20, elliptic for band 8), an LNA, a gain-control pad and an amplifier. A band combiner, the output PA and an output filter lead to the service antenna.</li>
<li>Three displays: <b>Spectrum 1</b> shows the PA output and the service antenna with custom channel/ACLR measurements on both band blocks (out-of-block emission); <b>Spectrum 2</b> the donor inputs; <b>Spectrum 3</b> the branch outputs. Cell 2 sweeps the S-parameters of both branches in <b>Network 1</b> and <b>Network 2</b>.</li>
<li>Typical results: about +25.6 dBm (band 20 block) and +27.6 dBm (band 8 block) at the PA output, with the carriers 7 dB below the PA compression point; the emission between the bands is about 34&ndash;37 dB below the carriers. Increase the gain of the band amplifiers (or the output PA gain) and watch the intermodulation grow, then bring it back with the gain-control pad. The Cascade tab gives a noise figure of 8.9 dB for the band 20 branch and 7.0 dB for band 8; 4.8 and 3.0 dB of them are the losses of the combiners that merge the carriers.</li>
</ul>
<div class="callout try"><span class="t">Question</span>Change the B20 filter from Chebyshev I to Butterworth (Properties &#9656; Approximation) and run again: with auto re-run on, the displays update by themselves. How does the out-of-block emission next to the band change, and what do you see in the Network 1 display?</div>'''
    return lead, body

NOTES = {
 'Source': 'Generates the stimulus. <b>OFDM</b> presets reproduce LTE, 5G NR and Wi-Fi occupancy, spacing, QAM and cyclic prefix; <b>Two-tone</b> is the classic IP3 test; <b>Multitone</b> builds carrier combs (CATV) with optional notched carrier and, in <i>Real passband</i> mode, a real RF waveform for wideband work; <b>IQ file</b> replays a capture (interleaved float32 I/Q), rescaled to the chosen power. <i>Thermal noise</i> adds kT<sub>0</sub> over the window and switches on the noise of all following blocks.',
 'Amplifier': 'Memoryless polynomial with gain, <b>OP1dB, OIP3, OIP2</b> (all output referred) and a <b>noise figure</b>. Complex baseband: odd-order products plus the DC part of IM2; real passband: full polynomial. The return-loss and isolation parameters only affect the network analyzer. A Touchstone file sets gain and flatness.',
 'Tilt': 'Gain at a start and a stop frequency, interpolated linearly in f or following &radic;f (cable-like), flat outside. Use it as an equalizer or to model amplifier gain slope. Passive when the gain is negative (NF = loss).',
 'ADC': 'N-bit mid-rise quantizer on I and Q (or on the real waveform) with clipping at full scale; adds white quantization noise. With a <b>sampling rate</b> it samples the RF or IF waveform at that rate: the output goes from 0 to half the rate and the rest folds back (aliasing); the ADC then also has a noise figure. The Log reports the ideal SQNR and any clipping.',
 'Attenuator': 'Flat loss; NF = loss. S-parameters: matched pad with a return-loss parameter (capped for passivity).',
 'Line': 'Delay plus loss; loss flat or following the coax law (&radic;f with a dielectric share). Matched. The delay matters only to the network analyzer (phase and ripple).',
 'Isolator': 'Forward insertion loss and reverse isolation (S12); in the time domain a plain loss.',
 'Filter': 'Butterworth low-pass, high-pass, band-pass, band-stop with order, bandwidth, insertion loss and passband return loss. Zero phase in the time domain; reflective S-parameter model. A Touchstone file gives the real response including phase.',
 'Diplexer': 'One input, two outputs (low and high band) with complementary Butterworth responses crossing at &minus;3 dB; insertion loss and return loss.',
 'Splitter': 'N-way power splitter: 10 log N dB plus excess loss per output; ports appear and disappear with the <i>ways</i> parameter.',
 'Combiner': 'N-way combiner adding its inputs, each attenuated by 10 log N dB plus excess loss. Inputs with different centre frequencies or sample rates are brought to a common window. If an input carries thermal noise, the output has the noise of a passive part at 290 K, also between the carriers.',
 'Coupler': 'Through and coupled outputs; coupling in dB, excess loss, return loss.',
 'Mixer': 'LO frequency, difference (down) or sum (up) conversion, conversion gain, noise figure, input P1dB and IIP3. Complex baseband: ideal single-sideband translation (spectrum mirrored when LO &gt; RF); real passband: multiplication by 2cos(2&pi;f<sub>LO</sub>t) giving all products. <b>LO phase noise</b> is set by its level at 1 MHz offset and the loop bandwidth. The network and noise figure analyzers follow the frequency through the mixer.',
 'Quadrature Mixer': 'Two mixers with one LO, 90&deg; apart: the down-converter of a zero-IF receiver. The outputs I and Q are real signals and always go together. The conversion gain is from the RF input to each output; the noise figure is the double-sideband one. <b>Gain and phase imbalance</b> set the image rejection (the Log shows it), <b>LO leakage</b> gives the DC offset, and the <b>input IP2</b> the second-order products that fall on the baseband. <b>LO phase noise</b> is set by its level at 1 MHz offset and the loop bandwidth. The channel filter is a low-pass Filter block in each path.',
 'I/Q Combiner': 'Reads two real signals as one complex signal, (I + jQ)/&radic;2, as the digital part of a receiver does. Positive frequencies are above the LO, negative ones below. The scale keeps the power of one path. It can subtract the DC offset. Both inputs must be connected and have equal sample rates.',
 'Antenna': 'Gain in dBi minus pointing/polarization loss, return loss and an antenna noise temperature: with noise on, the block adds k&middot;T<sub>ant</sub>&middot;B at its terminals regardless of its gain.',
 'Path Loss': 'Radio channel: free space, two-ray, log-distance, Okumura-Hata, COST 231-Hata, 3GPP TR 38.901 UMa/UMi/InH. Evaluated per frequency bin; an extra loss parameter covers rain, foliage and margins. The Log warns outside a model\'s validity range.',
 'Scope': 'A transparent spectrum probe connected to any output. <i>Channel / ACLR</i> integrates the wanted channel and 1&ndash;3 adjacent channels per side from presets or custom bandwidths. With the waveform of an OFDM source it can also measure the <b>EVM</b> and show the constellation. For real signals the offset is an absolute frequency.',
 'Network Analyzer': 'Two ports, 1 (right) and 2 (left); wire the device between them, in either direction. Sweeps S-parameters of the path using each block\'s model or Touchstone file, tracking frequency through mixers.',
 'Noise Figure Analyzer': 'Two ports, 1 (right) and 2 (left); wire the device between them, in either direction. Shows noise figure, gain and noise temperature versus frequency. See <a href="06-noise.html">Noise and sensitivity</a>.',
 'Intercept Point Meter': 'Two ports, 1 (right) and 2 (left); wire the device between them, in either direction. Sends two tones of the given power and shows OIP2, OIP3, OIP5 and OIP7 on the block after <kbd>F6</kbd>, and the output against the input power in an <i>Intercept</i> display. See <a href="05-amplifiers-nonlinearity.html">Amplifiers and nonlinearity</a>.',
 'Circuit Cell': 'Uses a circuit-level cell of the same project, chosen by name. Port 1 of the circuit is the input, ports 2, 3 &hellip; are the outputs. The time-domain run filters the signal with the circuit\'s complex transmission and then applies the cell\'s OIP3, OIP2 and OP1dB; the network analyzer uses the full S-parameters. Double-click the block to open the circuit.',
 'Coupled Lines': 'Two coupled lines given by their even- and odd-mode impedances and a common length. Line A joins pins 1 and 3, line B pins 2 and 4.',
 'Transformer': 'Ideal transformer: primary between pins 1 and 2, secondary between pins 3 and 4.',
 'VCCS': 'Current source controlled by the voltage between pins 1 and 2. The current g<sub>m</sub>V flows from pin 3 to pin 4 inside the source. The core of a transistor\'s small-signal model.',
 'S-Parameter File': 'A component measured or simulated elsewhere. The extension of the file (.s1p, .s2p, .s3p &hellip;) sets the number of pins.',
 'Port': 'A terminal of the circuit. Ports are numbered 1, 2, 3 &hellip; without gaps (nine at most), each with its reference impedance.',
 'S-Parameter Sweep': 'Frequency range, number of points and network display of the results of a circuit-level cell. Several sweeps can be in one cell.',
 'Nonlinear Parameters': 'Output-referred OIP3, OIP2 and OP1dB of a circuit-level cell, and its noise figure. They have no effect on the S-parameters: they are used by the Circuit Cell block. With <i>Linear</i> the cell has no distortion; <i>From the losses</i> computes the noise figure of a passive circuit.',
}

def blockref():
    lead = 'Every block, its ports and parameters. This page is generated from the program\'s own block catalog, so it always matches the code.'
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'blocks.json')
    blocks = json.load(open(path))
    body = '<p>All system-level blocks that have an input (except the network and noise figure analyzers, the intercept point meter, the circuit cell and the I/Q combiner) also have the <b>S-parameters</b> option (built-in model or Touchstone file); it is listed once here to keep the tables short.</p>'
    for b in blocks:
        ports = '%d input%s, %d output%s' % (b['inputs'], '' if b['inputs'] == 1 else 's', b['outputs'], '' if b['outputs'] == 1 else 's')
        body += '<h2 id="%s">%s</h2><p><i>%s &#9656; %s &middot; %s</i></p><p>%s</p>' % (b['type'].replace(' ', '-'), b['type'], b['tab'], b['group'], ports, NOTES.get(b['type'], b['tooltip']))
        rows = []
        for p in b['parameters']:
            if p['key'] in ('sparamSource', 'sparamFile'): continue
            if p['type'] == 'number':
                rng = '%g &hellip; %g' % (p['min'], p['max']); dflt = '%g' % p['default']
            elif p['type'] == 'choice':
                rng = ' / '.join(esc(c) for c in p['choices']); dflt = esc(p['default'])
            else:
                rng = 'file'; dflt = ''
            rows.append(['%s' % esc(p['label']), '<code>%s</code>' % p['key'], esc(p['unit']), dflt, rng])
        body += table(['Parameter', 'Key', 'Unit', 'Default', 'Range / choices'], rows)
    return lead, body

def internals():
    lead = 'How the simulator is built, what it assumes, where it stops being valid, and how to add your own block.'
    arch = svg_boxes(760, 250, [
        dict(x=20, y=30, w=210, h=190, text='GUI (Qt Widgets)\n\nMainWindow, Ribbon,\nSchematicScene / BlockItem,\nInstrumentDisplay (plots,\nmarkers, Smith chart)', fill='#d6eaf8'),
        dict(x=275, y=30, w=210, h=190, text='Core (no GUI)\n\nProject > Cell > Circuit > Block\nBlockFactory (catalog)\nSimulator, NetworkAnalysis,\nNoiseAnalysis, InterceptAnalysis,\nCascadeAnalysis', fill='#fcf3cf'),
        dict(x=530, y=30, w=210, h=190, text='DSP\n\nFft, Spectrum (Welch)\nAmplifierModel, Noise\nOfdmGenerator, Touchstone\nFrequencyResponse, TwoPort,\nChannelMeasurement', fill='#d5f5e3')],
        arrows=[(230, 125, 275, 125, 'uses'), (485, 125, 530, 125, 'uses')])
    skeleton = '''#include "core/Block.h"

class GainBlock : public rf::Block {
public:
    static inline const QString kTypeName = QStringLiteral("Gain");
    explicit GainBlock(int id) : Block(id) {
        addParameter(rf::Parameter::number("gainDb", "Gain", "dB", 6.0, -60.0, 60.0));
    }
    Kind kind() const override { return Kind::Amplifier; }          // symbol in schematic and ribbon
    QString typeName() const override { return kTypeName; }
    QString summary() const override { return QString("%1 dB").arg(number("gainDb")); }

    rf::Signal process(const rf::Signal* input, QStringList&) const override {
        rf::Signal out = *input;                                       // keep rate, centre, flags
        const double a = rf::dbToAmplitudeRatio(number("gainDb"));
        for (rf::Sample& x : out.samples) x *= a;
        return out;
    }
    double noiseFigureDb(double) const override { return 0.0; }       // optional: noise
protected:
    rf::TwoPort modelTwoPort(double) const override {                  // optional: S-parameters
        rf::TwoPort t; t.s21 = rf::dbToAmplitudeRatio(number("gainDb")); return t;
    }
};'''
    json_ex = '''{ "version": 2, "name": "My project",
  "settings": { "fftSize": 8192, "rangeDb": 100 },
  "cells": [ {
      "name": "Cell 1",
      "sheet": { "size": "A3", "title": "...", "author": "...", "date": "2026-11-29", "revision": "1.0", "comment": "" },
      "circuit": {
        "blocks": [ { "id": 1, "type": "Source", "name": "LTE source", "x": 60, "y": 200,
                      "parameters": { "preset": "LTE 20 MHz", "powerDbm": -10 } }, ... ],
        "connections": [ { "from": 1, "fromPort": 0, "to": 2, "toPort": 0 } ] } } ] }'''
    body = '''
<h2>Architecture</h2>
''' + figure(arch, 'Three layers. The core and DSP libraries depend only on QtCore, so the engine can be tested and run without a GUI (the unit tests and the example generator do exactly that).') + table(['Folder', 'Content'], [
 ['<code>src/dsp</code>', 'FFT, Welch spectrum, amplifier model, noise, OFDM generator, Touchstone reader, frequency-response helper, two-port cascade, channel measurement'],
 ['<code>src/core</code>', 'Block base class, Circuit (blocks + wires with ports), Project (cells + title blocks), Simulator, NetworkAnalysis, CircuitSolver (circuit-level cells), CascadeAnalysis, BlockFactory (catalog)'],
 ['<code>src/blocks</code>', 'One class per block type'],
 ['<code>src/gui</code>', 'Main window, ribbon, schematic scene and items (sheet, grid, title block), plots, panels'],
 ['<code>tests</code>', 'Unit tests of the engine, including every shipped example'],
 ['<code>tools</code>', '<code>make_examples</code> (builds the examples), <code>dump_blocks</code> (feeds the block reference)'],
 ['<code>docs</code>', 'This HTML documentation (<code>docs/tools/build_docs.py</code> regenerates it) and the Doxygen configuration']])
    body += '''
<h2>What happens when you press F5</h2>
<ol>
<li>The <b>Simulator</b> repeatedly looks for a block whose connected inputs all have signals (sources first) and calls <code>Block::run()</code>.</li>
<li><code>run()</code> (1) adds the block's own thermal noise if the signal is noisy, (2) replaces the block by its Touchstone S21 if a file is selected (linear blocks), (3) calls <code>process()</code> / <code>processPorts()</code>, the block's behaviour, and (4) propagates the noise flag.</li>
<li>The signal on every wire is stored; each <b>Scope</b> looks at the wire entering it.</li>
<li>The GUI computes a Welch spectrum per scope (cached), the channel measurements, and redraws.</li>
</ol>
<h2>Modelling assumptions</h2>
''' + table(['Topic', 'Assumption', 'Consequence'], [
 ['Impedance', 'Everything at 50 &Omega;; powers only', 'No mismatch effects in the time domain; reflections only in the S-parameter view'],
 ['Nonlinearity', 'Memoryless polynomial; no AM/PM, no memory effects', 'No dependence on signal bandwidth or history; real PAs with memory show asymmetric ACLR'],
 ['Filters', 'Butterworth magnitude, zero phase', 'No group delay or in-band phase distortion; real filters add both'],
 ['Complex baseband', 'One centre frequency, one window', 'Image band, harmonics and sum products are not shown (use real passband)'],
 ['Mixer', 'Difference mode: if the simulated window contains the LO, components on both sides fold onto |f - LO| (image included); otherwise single-sideband translation. LO phase noise of a simple PLL; no LO leakage and no spurs beyond the real passband products', 'LO feedthrough is not modelled; an image outside the window does not exist. Put the interferer in the window with a combiner'],
 ['Quadrature mixer', 'Memoryless RF port, then an ideal I/Q conversion with constant gain and phase errors; LO leakage as a constant; second-order products reach I and Q equally', 'Image rejection does not depend on the frequency; no 1/f noise, no slow change of the DC offset'],
 ['ADC', 'Ideal sampling instants and a uniform quantizer; only what is inside the simulated window folds', 'No clock jitter, no nonlinearity (INL/DNL); for a real converter enter its effective number of bits'],
 ['Noise', 'White, Gaussian, added per block (Friis model)', 'No 1/f noise; phase noise only in the mixers'],
 ['EVM', 'Data-aided OFDM receiver: one gain per subcarrier and one phase per symbol are corrected', 'No synchronization errors, no channel that changes with time; only for the OFDM sources of the program'],
 ['Parameter sweep', 'One complete simulation per point', 'Slow with long signals: use fewer OFDM symbols or points'],
 ['S-parameters', 'Small signal, linear, 50 &Omega;, zero delay except the Line and Path Loss blocks', 'Amplifier S21 is the small-signal gain (no compression)'],
 ['Circuit cell in a system', 'Linear response of the circuit followed by one memoryless nonlinearity; 50 &Omega; on both sides', 'Distortion is not filtered by the output network of the circuit; mismatch between blocks appears only in the network analyzer'],
 ['Splitter / combiner', 'Ideal power division; outputs independent. Combiner inputs with different windows are resampled onto their union (Kaiser-windowed sinc, 32 taps)', 'Port isolation exists only in the S-parameter model; the combined window is limited to 16 M samples'],
 ['Filters', 'Butterworth, Chebyshev I/II and elliptic magnitude masks, zero phase', 'No group delay; band-stop masks use the lowpass-to-bandstop mapping'],
 ['Displays and re-run', 'Each scope / analyzer selects a default display window, and each display can add any other trace of the cell; the last analysis is repeated 0.3 s after a change', 'Heavy simulations may feel slow with auto re-run on: switch it off in the Simulation menu'],
 ['OFDM source', 'Correct occupancy, spacing, QAM, CP; no reference signals or windowing', 'Intrinsic ACLR about 41 dB'],
 ['Propagation', 'Large-scale path loss only', 'No fading, Doppler, delay spread, MIMO'],
 ['Spectrum', 'Hann-windowed Welch estimate', 'Dynamic range limited by leakage and FFT size'],
]) + '''
<h2>Adding a new block</h2>
<ol><li>Create the class (skeleton below) in <code>src/blocks</code>.</li>
<li>Register it in <code>core/BlockFactory.cpp</code> with its ribbon tab, group and tooltip; add its <code>.cpp</code> to <code>CMakeLists.txt</code>.</li>
<li>If it needs a new symbol, add a <code>Kind</code> in <code>Block.h</code> and draw it in <code>gui/BlockSymbols.cpp</code>.</li>
<li>Run <code>dump_blocks &gt; docs/blocks.json</code> and <code>python3 docs/tools/build_docs.py</code> to refresh this reference.</li></ol>
<p>The property editor, the project file, the S-parameter file option and the simulator pick up the block automatically.</p>
<pre>''' + esc(skeleton) + '''</pre>
<p>Multi-port blocks override <code>inputCount()</code> / <code>outputCount()</code> and <code>processPorts()</code> (see the splitter and combiner).</p>
<h2>The project file</h2>
<pre>''' + esc(json_ex) + '''</pre>
<p>Parameters are stored by key, unknown keys are ignored when loading, and missing keys keep their defaults, so project files survive program updates. Older single-schematic <code>.rfsim</code> files (version 1) open as a one-cell project.</p>
<h2>Build, test, document</h2>
<pre>cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure      # engine tests (110+ checks, all examples)
./build/make_examples examples                   # rebuild the examples
./build/dump_blocks &gt; docs/blocks.json && python3 docs/tools/build_docs.py   # this documentation
cmake --build build --target doc                 # Doxygen API documentation (docs/api/html)</pre>
'''
    return lead, body

GLOSSARY = [
 ('ACLR', 'Adjacent channel leakage ratio: wanted channel power divided by the power leaking into the next channel, in dB.'),
 ('ADC', 'Analog-to-digital converter; adds quantization noise and clips at full scale.'),
 ('AM/AM, AM/PM', 'Output amplitude (phase) of an amplifier versus input amplitude. The program models AM/AM only.'),
 ('Back-off', 'Distance between the average output power and the compression point.'),
 ('Baseband', 'A signal described around 0 Hz; for RF signals, the complex envelope.'),
 ('CATV', 'Cable television: many carriers from 54 to 1000+ MHz on coaxial cable.'),
 ('CNR / SNR', 'Carrier-to-noise / signal-to-noise ratio.'),
 ('Compression point (P1dB)', 'Output (input) power where the gain has dropped by 1 dB.'),
 ('CP (cyclic prefix)', 'Guard interval of an OFDM symbol, a copy of its end; absorbs multipath.'),
 ('CSO / CTB', 'Composite second order / composite triple beat: distortion products of many carriers.'),
 ('DC offset', 'Constant voltage at the output of a zero-IF mixer, mostly from LO leakage mixed with itself.'),
 ('dBc, dBi, dBm', 'dB relative to the carrier, to an isotropic antenna, to 1 mW.'),
 ('EIRP', 'Equivalent isotropically radiated power: transmit power plus antenna gain.'),
 ('EVM', 'Error vector magnitude: distance of received constellation points from their ideal positions.'),
 ('FFT', 'Fast Fourier transform: computes the spectrum of sampled data.'),
 ('Free-space path loss', '20 log(4&pi;df/c): the loss between two isotropic antennas in vacuum.'),
 ('Friis formula', 'Noise figure of a cascade; also the free-space received-power equation.'),
 ('I/Q', 'In-phase and quadrature components: the real and imaginary parts of the complex envelope.'),
 ('IF', 'Intermediate frequency of a superheterodyne radio.'),
 ('Image frequency', 'The frequency mirrored around the LO that converts to the same IF as the wanted signal.'),
 ('Image rejection', 'How much weaker the image is received than the wanted signal; set by a filter, or by the balance of I and Q.'),
 ('Insertion loss', 'Loss of a filter or passive device in its passband.'),
 ('Intermodulation (IM2, IM3)', 'New frequencies created by nonlinearity from two or more input signals.'),
 ('IP2, IP3 (IIP, OIP)', 'Second / third-order intercept point (input / output referred): where extrapolated product and fundamental lines cross.'),
 ('kT<sub>0</sub>', 'Thermal noise density at 290 K: &minus;174 dBm/Hz.'),
 ('LNA', 'Low-noise amplifier: first active stage of a receiver.'),
 ('LO', 'Local oscillator of a mixer.'),
 ('LOS / NLOS', 'Line of sight / non line of sight.'),
 ('Mixer', 'Nonlinear or switching device that multiplies RF and LO to translate frequency.'),
 ('Noise figure (NF)', 'Degradation of SNR through a device in dB; equals the loss for a passive element.'),
 ('OFDM', 'Orthogonal frequency division multiplexing: many narrow subcarriers generated with an IFFT.'),
 ('PAPR', 'Peak-to-average power ratio of a signal; 8&ndash;12 dB for OFDM.'),
 ('PA', 'Power amplifier.'),
 ('Path loss', 'Attenuation of a radio signal between antennas.'),
 ('QAM', 'Quadrature amplitude modulation: data on the amplitude and phase of a carrier.'),
 ('RBW', 'Resolution bandwidth of a spectrum analyzer: fs/N for an N-point FFT.'),
 ('Return loss', '&minus;20 log|S11|: how much weaker the reflected wave is than the incident one.'),
 ('S-parameters', 'Scattering parameters of a network in terms of incident and reflected waves.'),
 ('Sensitivity', 'Weakest signal a receiver can demodulate with the required SNR.'),
 ('SFDR', 'Spurious-free dynamic range.'),
 ('Smith chart', 'Disc representation of the reflection coefficient with impedance circles.'),
 ('Spectral inversion', 'Mirroring of a spectrum, as with a mixer whose LO is above the RF.'),
 ('Superheterodyne', 'Receiver architecture that converts the signal to a fixed IF.'),
 ('Touchstone file', 'Text file (.sNp) with tabulated S-parameters.'),
 ('VSWR', 'Voltage standing wave ratio: (1+|&Gamma;|)/(1&minus;|&Gamma;|).'),
 ('Window (Hann)', 'Taper applied to a block before the FFT to reduce leakage.'),
 ('Zero-IF', 'Receiver architecture with the LO at the carrier: the channel is converted directly to 0 Hz as I and Q. Also direct conversion.'),
]
REFS = [
 'D. M. Pozar, <i>Microwave Engineering</i>, Wiley: S-parameters, matching, filters, noise, nonlinearity.',
 'B. Razavi, <i>RF Microelectronics</i>, Prentice Hall: receiver architectures, noise, linearity, mixers.',
 'J. G. Proakis and M. Salehi, <i>Digital Communications</i>; B. Sklar, <i>Digital Communications</i>: modulation, SNR, link budgets.',
 'T. S. Rappaport, <i>Wireless Communications: Principles and Practice</i>: propagation and link budgets.',
 'H. T. Friis, &laquo;Noise figures of radio receivers&raquo;, Proc. IRE, 1944: the cascade noise formula.',
 'M. Hata, &laquo;Empirical formula for propagation loss in land mobile radio services&raquo;, IEEE Trans. Veh. Technol., 1980; COST 231 final report (1999).',
 '3GPP TR 38.901, <i>Study on channel model for frequencies from 0.5 to 100 GHz</i>: UMa, UMi, InH path-loss formulas.',
 '3GPP TS 38.104, <i>NR; Base Station radio transmission and reception</i>: ACLR requirements.',
 'ITU-R P.525, <i>Calculation of free-space attenuation</i>; ITU-R P.838, <i>Specific attenuation model for rain</i>.',
 '<i>Touchstone File Format Specification</i> (IBIS Open Forum).',
]

def glossary():
    lead = 'Short definitions of the terms used in these pages, and where to read more.'
    body = '<h2>Glossary</h2><table><tr><th>Term</th><th>Meaning</th></tr>' + ''.join('<tr><td><b>%s</b></td><td>%s</td></tr>' % g for g in GLOSSARY) + '</table>'
    body += '<h2>Further reading</h2><ul>' + ''.join('<li>%s</li>' % r for r in REFS) + '</ul>'
    return lead, body
