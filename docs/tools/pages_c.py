import json, os
from lib import *

# What each architecture of examples/index.json teaches.
ABOUT = {
 'Superheterodyne receivers': 'Filters are easier to make at a low, fixed frequency, and the gain is shared between two frequencies, which helps stability. The price is the <b>image frequency</b>: the mixer also converts the signal on the other side of the LO, so a filter must remove it <i>before</i> the mixer. Start with 09, which isolates that problem; 02 is a complete receiver whose ADC samples the IF; in 06 the converter sits at the dish (an LNB), so that the cable to the house carries the low IF instead of 11.7 GHz.',
 'Double-conversion transmitters and receivers': 'One intermediate frequency cannot do both jobs: a high one puts the image far away but makes a narrow filter difficult, a low one does the opposite. So the receiver uses both. At HF the first IF is <b>above</b> the whole 1.8&ndash;30 MHz band (up-conversion), and one fixed low-pass filter removes the image for every channel. The same oscillators and filters serve the transmitter in the opposite direction, which is why HF radios are transceivers.',
 'Heterodyne transmitters': 'The mixer produces the sum and the difference of the two frequencies, and the RF filter must keep only one. The last amplifier sets the output power and most of the distortion.',
 'RF amplifier chains (no mixer)': 'There is no image and there are no mixer products, so what remains is gain, noise and <b>distortion</b>. Example 01 is the output stage of a transmitter with one narrow signal: third-order products next to the channel matter. Example 07 is a cable network that carries many octaves: second-order products fall inside the band as well.',
 'Radio links, end to end': 'The question is whether enough signal arrives: transmitted power, antenna gains, path loss and receiver noise. The frequency conversion inside both radios is left out. Example 06 is also a complete link, but it is listed with the receivers because of its LNB.',
 'Building blocks and circuits': 'Example 08 tries splitters, couplers, a mixer and a diplexer one at a time; example 10 goes one level down and builds a filter and an LNA from components.',
}

def examples():
    lead = 'Eleven ready-made projects, each a small lesson, grouped by RF architecture. Open them from <b>File &#9656; Open example</b>, press F5 (or F6 for S-parameters), and follow the experiments.'
    ex = [
     ('01', 'LTE transmitter linearity (ACLR)', 'ui_transmitter_aclr.png', 'Chapters 4, 5',
      'A 20 MHz LTE signal at &minus;10 dBm goes through a PA driven into compression, a band-pass filter and a pad. Cell 2 sweeps the S-parameters of the same chain.',
      ['The source scope shows ACLR 41.6 dB; at the PA output it falls to about 40.5 dB and the output channel power is +9.9 dBm (a 20 dB gain would give +10).',
       'Set OIP3 to 25 dBm: ACLR 37.2 dB. Set it to 41 dBm: 41.3 dB: you cannot be cleaner than the input.',
       'The band-pass filter removes the far-out skirt but not the shoulder inside its passband. Widen its bandwidth to 80 MHz and compare.',
       'Cell 2: use the Smith chart, then change the cable delay from 4 ns to 40 ns and watch the S11 ripple become faster.'],
      'Why does ACLR at the PA output not simply equal the PA\'s IM3? (Because the wanted signal also loses gain to compression and the input already has leakage.)'),
     ('02', '5G NR n78 receiver front-end', 'ui_5g_receiver_cascade.png', 'Chapters 6, 8, 10',
      'A &minus;70 dBm NR 100 MHz signal with thermal noise passes the n78 band filter and LNA (both from Touchstone files), an image filter, a mixer (LO 3 GHz), the 500 MHz IF filter and amplifier, and a 12-bit ADC.',
      ['Cascade tab: total noise figure about 3 dB; the first filter\'s 1.2 dB and the LNA decide it.',
       'Scope: antenna reads &minus;70 dBm; its &laquo;ACLR&raquo; of 24 dB is the SNR against the &minus;94 dBm noise floor. After the LNA the channel power is &minus;53.2 dBm.',
       'Set the ADC to 8 bit: the quantization floor now exceeds the thermal noise.',
       'Cell 2 (F6): S21 of the whole chain versus RF frequency; the mixer shifts the analysis to the IF filter.'],
      'Where would you add gain to protect the ADC from clipping, and what does it do to the mixer\'s linearity (look at the cumulative OIP3)?'),
     ('03', '5G NR downlink link budget', 'ui_propagation_models.png', 'Chapter 9',
      'Base station (PA, filter, 17 dBi array), 3GPP UMa NLOS channel at 300 m, handset antenna with body loss, LNA. Cell 2 compares six propagation models at 200 m.',
      ['Transmitted channel power +28.9 dBm; received &minus;78.2 dBm; noise floor &minus;94.0 dBm; SNR 15.8 dB at the antenna and 13.9 dB after the LNA.',
       'Switch to LOS: received power &minus;50.5 dBm (SNR 40 dB). The NLOS penalty is 28 dB.',
       'Cell 2: free space is the optimistic bound; change all distances to 1000 m and see how the models diverge.'],
      'The PA delivers +29 dBm. How many dB of extra loss (e.g. a wall) can the link tolerate before SNR falls below 10 dB?'),
     ('04', '5G NR n78 transmitter (up-conversion and PA ACLR)', 'ui_5g_sparams.png', 'Chapters 5, 8',
      'A 500 MHz IF signal is up-converted with a 3 GHz LO (sum), filtered, amplified by a driver and a PA that is driven into compression, and filtered again.',
      ['ACLR at the PA output about 35.6 dB; the output filter improves the far-out skirt.',
       'Driver gain 20 &rarr; 14 dB: ACLR 42 dB, channel power drops from +16.1 to +10.4 dBm (6 dB back-off costs 5.7 dB of power).',
       'Gain 10 dB: ACLR hardly improves, limited by the source\'s own 41&ndash;42 dB.'],
      'Digital pre-distortion tries to keep ACLR while reducing back-off. What would you expect it to do to the efficiency?'),
     ('05', 'Wi-Fi 6 (802.11ax, 80 MHz) indoor link', 'ui_satellite.png', 'Chapters 4, 9',
      'An 80 MHz 802.11ax signal, PA, 3 dBi antennas, the 3GPP InH office channel at 15 m (NLOS) and an LNA.',
      ['PA output +12.9 dBm with ACLR 38.7 dB; received &minus;63.1 dBm; SNR 31 dB at the antenna, 28.6 dB after the LNA.',
       'Increase the distance until the SNR drops to 15 dB: roughly what distance do you reach? (The InH NLOS exponent is 3.83: 10 dB costs a factor 1.8 in distance.)'],
      'Wi-Fi 6 80 MHz needs about 30 dB SNR for 1024-QAM. At what distance is that no longer available?'),
     ('06', 'Satellite Ku-band downlink with LNB', 'ui_satellite.png', 'Chapters 6, 8, 9',
      'A GEO satellite (44 dBm, 38 dBi) 35 786 km away, a 1.2 m dish (41 dBi, 100 K), and an LNB: LNA, image filter, 10.75 GHz mixer, IF amplifier.',
      ['FSPL 204.9 dB (plus 2 dB rain margin); carrier &minus;83.9 dBm at the dish; noise &minus;106.0 dBm; SNR 22 dB at the dish and 20.4 dB at the IF output.',
       'Heavy rain: set the extra loss to 12 dB: SNR 10.7 dB.',
       'Set the dish temperature to 290 K: the noise floor rises by 4.6 dB.'],
      'A bigger dish (3 m, +8 dB) costs more. What other change buys the same 8 dB of SNR?'),
     ('07', 'CATV wideband downstream (real passband)', 'ui_catv.png', 'Chapters 5, 7',
      '159 carriers (54&ndash;1002 MHz, 6 MHz grid) with the 528 MHz channel left empty, 20 dB (at 1 GHz) of coax, equalizer, line amplifier and a 2-way splitter. Cell 2 compares the coax model with a Touchstone file.',
      ['Composite beat in the empty channel: &minus;47 dBc. OIP2 60&rarr;90 dBm: &minus;58 dBc. OIP3 41&rarr;51 dBm alone: &minus;49 dBc. Both: &minus;71 dBc. Second-order distortion dominates.',
       'The equalizer cancels the coax tilt: compare the scopes before the cable and after the amplifier.',
       'Home 1 and home 2 each lose 3.3 dB at the splitter.'],
      'A push-pull amplifier cancels even-order products. Which parameter of this example would it improve?'),
     ('08', 'RF building blocks lab', 'ui_mixer_products.png', 'Chapters 7, 8',
      'Three cells: (1) coupler, splitter, combiner; (2) a real-passband mixer with sum and difference products and an IF filter; (3) a diplexer splitting 40 carriers into two bands.',
      ['Cell 1: the coupled port is 20 dB down; each splitter output &minus;3.31 dB; leg B 6 dB weaker (&minus;19.6 dBm); the combined output is &minus;13.3 dBm.',
       'Cell 2: products at 90/110 MHz and 1890/1910 MHz; the IF filter keeps 90/110.',
       'Cell 3: 450 MHz crossover; carriers near it appear 3 dB down on both outputs.'],
      'In cell 1 make leg B equal to leg A (0 dB pad). The combiner output rises by how many dB? Why is it not 3 dB?'),
     ('09', 'Image frequency and image rejection', 'ui_image_no_filter.png', 'Chapter 8',
      'A wanted LTE 5 MHz signal at 3500 MHz (&minus;70 dBm) and an interferer 20 dB stronger at the image frequency 2500 MHz (&minus;50 dBm) enter a receiver with LO = 3000 MHz and IF = 500 MHz. Cell 1 has no image filter, cell 2 has a 300 MHz wide band-pass filter before the mixer, cell 3 sweeps the receiver response with the network analyzer.',
      ['Cell 1: the scope <i>before the LNA</i> (Spectrum 1) shows both signals, 1 GHz apart with the LO exactly between them; the scopes <i>wanted alone</i> and <i>interferer alone</i> (Spectrum 3) show &minus;70.1 and &minus;50.0 dBm. At the IF output (Spectrum 2, absolute channel position 500 MHz) there is a single signal of &minus;19.0 dBm: it is the interferer, amplified by the same gain as the wanted signal would have been (&minus;50 &minus; 3 + 18 &minus; 7 &minus; 2 + 25). The wanted signal, 20 dB weaker, is buried underneath.',
       'Cell 2: the image filter attenuates 2500 MHz by 50 dB (and the wanted signal by its 1.5 dB insertion loss). The IF channel power falls to &minus;40.6 dBm: this is the wanted signal alone (&minus;70 &minus; 3 + 18 &minus; 1.5 &minus; 7 &minus; 2 + 25 = &minus;40.5 dBm). The interferer is now about 30 dB <i>below</i> it. The scope <i>after the image filter</i> (Spectrum 1) shows the image already gone before the mixer.',
       'Cell 3 (F6): without the filter the receiver has two equally sensitive passbands, S21 = +9.4 dB at 3500 MHz and at 2500 MHz, mirror images around the LO. With the filter the image passband is at &minus;42.3 dB while the wanted one is at +7.8 dB: 50 dB of image rejection.'],
      'Move the LO to 4000 MHz (high-side injection). Where is the image now, and does the filter in front of the mixer still protect the receiver? (The image is at 4500 MHz; the filter at 3500 MHz still removes it.) What happens to the spectrum of the wanted signal at the IF? (It is mirrored.)'),
     ('10', 'Circuit-level cells: LC filter and LNA', 'ui_circuit_cell.png', 'Chapters 1, 5, 7, 10',
      'A receiver front-end whose band filter and LNA are circuits of components. The project tree shows two system-level cells (the front-end and its S-parameter bench) and two circuit-level ones.',
      ['Open <i>LC band-pass</i> and press F6: at 2140 MHz the insertion loss is 1.8 dB and S11 is &minus;26 dB; at 1800 MHz the loss is 24 dB. Set the Q of the inductors to 0 (lossless) and see how much of the insertion loss they cause.',
       'Open <i>Feedback LNA</i> and press F6: the gain is 15.6 dB with S11 near &minus;26 dB, both set by the feedback resistor. Its OIP3, OIP2, OP1dB and noise figure are in the Nonlinear Parameters block.',
       'Open <i>Front-end</i> and press F5: the filter attenuates the interferer at 1800 MHz, and the Cascade tab uses the noise figure and the intercept point of the LNA cell.',
       'Change <code>gm</code> in the LNA circuit and return to <i>Front-end</i>: it is simulated again with the new gain.'],
      'The LNA is matched when R<sub>f</sub> = g<sub>m</sub> Z<sub>0</sub>&sup2;. Halve both g<sub>m</sub> and R<sub>f</sub>: what gain do you expect, and does the match survive? (S21 = 1 &minus; R<sub>f</sub>/Z<sub>0</sub> = &minus;2.5, 8 dB; it does.)'),
     ('11', 'HF SSB transmitter and receiver (double conversion)', '', 'Chapters 5, 6, 8, 9',
      'A 14.2 MHz single-sideband (SSB) voice link of 1000 km. Transmitter: 455 kHz &rarr; 45 MHz &rarr; 14.2 MHz, PA of 100 W peak envelope power (PEP), harmonic filter. Receiver: preselector, RF amplifier, 45 MHz first IF with a 15 kHz roofing filter, 455 kHz second IF with the SSB filter, 16-bit ADC. Both use the same oscillators, 59.2 and 45.455 MHz. Each oscillator is above the signal, so each mixer mirrors the spectrum and the two inversions cancel.',
      ['<i>Transmitter</i> (F5): the two test tones carry +46.8 dBm on average, about 50 dBm PEP. Each third-order product is +12.3 dBm, 31 dB below one tone. Lower the exciter by 3 dB: the output falls by 2.7 dB and the products by 7.3 dB.',
       '<i>PA harmonics</i> (F5): at the PA the second harmonic (28.4 MHz) is 31 dB below the carrier and the third (42.6 MHz) 33 dB. After the harmonic filter they are 57 and 79 dB below; the United States rule for amateur transmitters asks for 43 dB (FCC 97.307).',
       '<i>Receiver</i> (F5): the wanted channel has &minus;81.9 dBm at the antenna scope and the external noise &minus;104.8 dBm: SNR 23 dB, and still 23 dB at the ADC.',
       'Raise the interferers from &minus;27 to &minus;17 dBm and switch the wanted signal off (&minus;150 dBm): at the ADC the channel holds &minus;37.8 dBm instead of the &minus;46.6 dBm of noise. This is 2 &times; 14.22 &minus; 14.24 = 14.20 MHz, the third-order product of two stations that are far outside the channel. No filter after the first mixer can remove it.',
       '<i>Receiver noise budget</i> (F5): the receiver alone has a noise figure of about 9 dB. The external noise, 35 dB, is what limits the SNR.',
       '<i>Receiver selectivity</i> (F6): the filters before the first mixer attenuate the image at 104.2 MHz by 175 dB and a signal at 45 MHz by 96 dB (ideal filters; leakage around a real one stops near 100 dB). The complete receiver is 80 dB down 3 kHz from the channel centre.'],
      'Tune the receiver to 7.1 MHz: which oscillator changes and to what frequency, and where is the image? (Only the first, to 52.1 MHz; the image moves to 97.1 MHz and the same low-pass filter removes it.) The model has no oscillator phase noise, fading or automatic gain control. Which of them would let a strong neighbour disturb the wanted channel even with perfect linearity? (Phase noise: reciprocal mixing.)')]
    by_number = {e[0]: e for e in ex}
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'examples', 'index.json'), encoding='utf-8') as f:
        groups = json.load(f)['architectures']  # the same file makes the File > Open example menu
    chain = lambda g: esc(g['chain']).replace('&gt;', '&rarr;')
    numbers = lambda g: [name.split('_')[0] for name in g['examples']]
    assert sorted(n for g in groups for n in numbers(g)) == sorted(by_number), 'examples/index.json and this page list different examples'
    body = '<h2>The examples by architecture</h2><p>The <b>architecture</b> of a radio is the order of its blocks and the frequencies at which it filters, amplifies and digitizes. The menu has one submenu for each group of this table; the numbers are the same in the menu and in this manual.</p>'
    body += table(['Architecture', 'Signal path', 'Examples'],
                  [['<b>%s</b>' % esc(g['name']), chain(g) or '&ndash;', '<br>'.join('%s %s' % (n, by_number[n][1]) for n in numbers(g))] for g in groups]
                  + [['<b>On-frequency repeaters</b>', 'Donor antenna &rarr; one filter and amplifier chain per band &rarr; combiner &rarr; PA &rarr; service antenna', 'Multiband LTE repeater (a file, not in the menu)']])
    body += """<h2>Architectures without an example</h2>
<p>No example covers these common architectures yet. The last column says whether the present blocks are enough to draw one.</p>""" + table(['Architecture', 'Idea', 'With the present blocks'], [
     ['Direct RF sampling receiver', 'Filter, LNA and an ADC at RF; the conversion is digital', 'Partly: the ADC accepts an RF signal, but its sampling rate and aliasing are not modelled'],
     ['Direct conversion (zero-IF) receiver', 'The LO is at the carrier; I and Q mixers give baseband directly. No image filter, but DC offset and I/Q imbalance', 'No: needs a quadrature (I/Q) mixer'],
     ['Low-IF and image-reject receivers (Hartley, Weaver)', 'I and Q paths cancel the image instead of a filter', 'No: needs a quadrature mixer and a phase shifter'],
     ['Direct conversion (I/Q) transmitter', 'I and Q modulate the carrier directly; LO leakage and I/Q imbalance limit it', 'No: needs a quadrature modulator'],
     ['High-efficiency transmitters (Doherty, envelope tracking, outphasing, polar)', 'Keep the PA efficient at back-off', 'No: the amplifier has no efficiency or supply model'],
     ['Phased arrays and beamforming', 'Many antennas with controlled phases', 'No: needs a phase shifter and an array; the Antenna block has only a total gain'],
    ])
    for g in groups:
        body += '<h2>%s</h2><p>%s %s</p>' % (esc(g['name']), esc(g['summary']), ABOUT[g['name']])
        if g['chain']: body += '<p><b>Signal path:</b> %s</p>' % chain(g)
        for num, title, shot, chapters, desc, obs, question in (by_number[n] for n in numbers(g)):
            body += '<h3>%s &mdash; %s</h3><p><i>Chapters: %s.</i> %s</p>' % (num, title, chapters, desc)
            body += '<p><b>What to look at</b></p><ul>' + ''.join('<li>%s</li>' % o for o in obs) + '</ul>'
            body += callout('try', 'Question', question)
    body += '<h2>Pictures</h2>'
    body += figure(img('ui_image_no_filter.png', 'Image frequency'), 'Example 09, cell 1: without an image filter the interferer at 2500 MHz appears at the 500 MHz IF.') + figure(img('ui_image_with_filter.png', 'Image rejection'), 'Example 09, cell 2: with the image filter the IF contains only the wanted signal.') + figure(img('ui_image_sparams.png', 'Image response'), 'Example 09, cell 3: the receiver listens at 3500 MHz and at the image 2500 MHz.')
    body += figure(img('ui_mixer_products.png', 'Mixer products'), 'Example 08, cell 2: the real-passband mixer creates sum and difference products.')
    body += figure(img('ui_circuit_cell.png', 'Circuit-level cell'), 'Example 10: the circuit of the LNA with its S-parameters.')
    body += '''<h2>On-frequency repeaters</h2>
<p>A repeater receives, amplifies and transmits again at the same frequency. Its gain is limited by the isolation between its two antennas, which this example does not model.</p>
<h3>Extra: multiband LTE repeater (not in the menu)</h3>
<p>The file <code>examples/extra/multiband_lte_repeater.rfproj</code> is not listed under <i>Open example</i>: open it with <b>File &#9656; Open project</b>. It models the downlink path of a <b>two-band repeater</b> with <b>five sources</b>: three LTE 10 MHz carriers of band 20 (796, 806, 816 MHz) and two of band 8 (930, 945 MHz), each &minus;60 dBm at the donor antenna, with thermal noise.</p>
<ul>
<li>Each band has its own chain: a combiner that merges the carriers (they come from different sources with different centre frequencies; the combiner resamples them onto a common window), a band filter (Chebyshev I for band 20, elliptic for band 8), an LNA, a gain-control pad and an amplifier. A band combiner, the output PA and an output filter lead to the service antenna.</li>
<li>Three displays: <b>Spectrum 1</b> shows the PA output and the service antenna with custom channel/ACLR measurements on both band blocks (out-of-block emission); <b>Spectrum 2</b> the donor inputs; <b>Spectrum 3</b> the branch outputs. Cell 2 sweeps the S-parameters of both branches in <b>Network 1</b> and <b>Network 2</b>.</li>
<li>Typical results: about +25.6 dBm (band 20 block) and +27.6 dBm (band 8 block) at the PA output, with the carriers 7 dB below the PA compression point; the emission between the bands is about 34&ndash;37 dB below the carriers. Increase the gain of the band amplifiers (or the output PA gain) and watch the intermodulation grow, then bring it back with the gain-control pad.</li>
</ul>
<div class="callout try"><span class="t">Question</span>Change the B20 filter from Chebyshev I to Butterworth (Properties &#9656; Approximation) and run again: with auto re-run on, the displays update by themselves. How does the out-of-block emission next to the band change, and what do you see in the Network 1 display?</div>'''
    return lead, body

NOTES = {
 'Source': 'Generates the stimulus. <b>OFDM</b> presets reproduce LTE, 5G NR and Wi-Fi occupancy, spacing, QAM and cyclic prefix; <b>Two-tone</b> is the classic IP3 test; <b>Multitone</b> builds carrier combs (CATV) with optional notched carrier and, in <i>Real passband</i> mode, a real RF waveform for wideband work; <b>IQ file</b> replays a capture (interleaved float32 I/Q), rescaled to the chosen power. <i>Thermal noise</i> adds kT<sub>0</sub> over the window and switches on the noise of all following blocks.',
 'Amplifier': 'Memoryless polynomial with gain, <b>OP1dB, OIP3, OIP2</b> (all output referred) and a <b>noise figure</b>. Complex baseband: odd-order products plus the DC part of IM2; real passband: full polynomial. The return-loss and isolation parameters only affect the network analyzer. A Touchstone file sets gain and flatness.',
 'Tilt': 'Gain at a start and a stop frequency, interpolated linearly in f or following &radic;f (cable-like), flat outside. Use it as an equalizer or to model amplifier gain slope. Passive when the gain is negative (NF = loss).',
 'ADC': 'N-bit mid-rise quantizer on I and Q (or on the real waveform) with clipping at full scale; adds white quantization noise. The Log reports the ideal SQNR and any clipping.',
 'Attenuator': 'Flat loss; NF = loss. S-parameters: matched pad with a return-loss parameter (capped for passivity).',
 'Line': 'Delay plus loss; loss flat or following the coax law (&radic;f with a dielectric share). Matched. The delay matters only to the network analyzer (phase and ripple).',
 'Isolator': 'Forward insertion loss and reverse isolation (S12); in the time domain a plain loss.',
 'Filter': 'Butterworth low-pass, high-pass, band-pass, band-stop with order, bandwidth, insertion loss and passband return loss. Zero phase in the time domain; reflective S-parameter model. A Touchstone file gives the real response including phase.',
 'Diplexer': 'One input, two outputs (low and high band) with complementary Butterworth responses crossing at &minus;3 dB; insertion loss and return loss.',
 'Splitter': 'N-way power splitter: 10 log N dB plus excess loss per output; ports appear and disappear with the <i>ways</i> parameter.',
 'Combiner': 'N-way combiner adding its inputs, each attenuated by 10 log N dB plus excess loss. All connected inputs must have the same sample rate, centre frequency, length and representation.',
 'Coupler': 'Through and coupled outputs; coupling in dB, excess loss, return loss.',
 'Mixer': 'LO frequency, difference (down) or sum (up) conversion, conversion gain, noise figure, input P1dB and IIP3. Complex baseband: ideal single-sideband translation (spectrum mirrored when LO &gt; RF); real passband: multiplication by 2cos(2&pi;f<sub>LO</sub>t) giving all products. The network analyzer follows the frequency through the mixer.',
 'Antenna': 'Gain in dBi minus pointing/polarization loss, return loss and an antenna noise temperature: with noise on, the block adds k&middot;T<sub>ant</sub>&middot;B at its terminals regardless of its gain.',
 'Path Loss': 'Radio channel: free space, two-ray, log-distance, Okumura-Hata, COST 231-Hata, 3GPP TR 38.901 UMa/UMi/InH. Evaluated per frequency bin; an extra loss parameter covers rain, foliage and margins. The Log warns outside a model\'s validity range.',
 'Scope': 'A transparent spectrum probe connected to any output. <i>Channel / ACLR</i> integrates the wanted channel and 1&ndash;3 adjacent channels per side from presets or custom bandwidths. For real signals the offset is an absolute frequency.',
 'Network Analyzer': 'Output = port 1, input = port 2; wire the device between them. Sweeps S-parameters of the path using each block\'s model or Touchstone file, tracking frequency through mixers.',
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
    body = '<p>All system-level blocks that have an input (except the network analyzer and the circuit cell) also have the <b>S-parameters</b> option (built-in model or Touchstone file); it is listed once here to keep the tables short.</p>'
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
        dict(x=20, y=30, w=210, h=190, text='GUI (Qt Widgets)\n\nMainWindow, Ribbon,\nSchematicScene / BlockItem,\nInstrumentDisplay (plots,\nmarkers, Smith chart),\nReportExporter', fill='#d6eaf8'),
        dict(x=275, y=30, w=210, h=190, text='Core (no GUI)\n\nProject > Cell > Circuit > Block\nBlockFactory (catalog)\nSimulator, NetworkAnalysis,\nCascadeAnalysis', fill='#fcf3cf'),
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
 ['<code>src/gui</code>', 'Main window, ribbon, schematic scene and items (sheet, grid, title block), plots, panels, report exporter'],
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
 ['Mixer', 'Difference mode: if the simulated window contains the LO, components on both sides fold onto |f - LO| (image included); otherwise single-sideband translation. No LO phase noise, leakage or spurs beyond the real passband products', 'Reciprocal mixing and LO feedthrough are not modelled; an image outside the window does not exist. Put the interferer in the window with a combiner'],
 ['Noise', 'White, Gaussian, added per block (Friis model)', 'No 1/f noise, no phase noise'],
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
<p>The property editor, the project file, the S-parameter file option, the PDF report and the simulator pick up the block automatically.</p>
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
 ('dBc, dBi, dBm', 'dB relative to the carrier, to an isotropic antenna, to 1 mW.'),
 ('EIRP', 'Equivalent isotropically radiated power: transmit power plus antenna gain.'),
 ('EVM', 'Error vector magnitude: distance of received constellation points from their ideal positions.'),
 ('FFT', 'Fast Fourier transform: computes the spectrum of sampled data.'),
 ('Free-space path loss', '20 log(4&pi;df/c): the loss between two isotropic antennas in vacuum.'),
 ('Friis formula', 'Noise figure of a cascade; also the free-space received-power equation.'),
 ('I/Q', 'In-phase and quadrature components: the real and imaginary parts of the complex envelope.'),
 ('IF', 'Intermediate frequency of a superheterodyne radio.'),
 ('Image frequency', 'The frequency mirrored around the LO that converts to the same IF as the wanted signal.'),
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
