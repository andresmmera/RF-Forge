from lib import *
import math

def db10(x): return 10 * math.log10(x)

def friis_cum(stages):
    g = 1.0; f = 1.0; out = []
    for name, gain, nf in stages:
        f += (10 ** (nf / 10) - 1) / g
        g *= 10 ** (gain / 10)
        out.append((name, gain, nf, db10(g), db10(f)))
    return out

def noise():
    lead = 'Noise sets the weakest signal a system can handle; distortion sets the strongest. Between them lies the dynamic range.'
    rx = friis_cum([('n78 filter', -1.2, 1.2), ('LNA', 18, 1.4), ('Image filter', -1.5, 1.5), ('Mixer', -7, 8), ('IF filter', -2, 2), ('IF amp', 25, 4)])
    # bar chart of cumulative NF
    W, H = 680, 300; ml, mt, bw = 60, 30, 70
    bars = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" font-family="Helvetica,Arial,sans-serif" font-size="12"><rect width="%d" height="%d" fill="#fff"/>' % (W, H, W, W, H)]
    mx = 6.0
    for t in range(0, 7):
        y = mt + 200 - t / mx * 200
        bars.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#e1e6eb"/><text x="%d" y="%d" text-anchor="end">%d</text>' % (ml, y, W - 10, y, ml - 6, y + 4, t))
    for i, (n, g, nf, cg, cf) in enumerate(rx):
        x = ml + 12 + i * (bw + 15); h = cf / mx * 200
        bars.append('<rect x="%d" y="%.1f" width="%d" height="%.1f" fill="#1f77b4"/><text x="%d" y="%.1f" text-anchor="middle">%.2f</text><text x="%d" y="%d" text-anchor="middle">%s</text>'
                    % (x, mt + 200 - h, bw, h, x + bw / 2, mt + 194 - h, cf, x + bw / 2, mt + 218, n))
    bars.append('<text x="14" y="%d" transform="rotate(-90 14 %d)" text-anchor="middle">cumulative noise figure (dB)</text></svg>' % (mt + 100, mt + 100))
    body = '''
<h2>Thermal noise</h2>
<p>Any resistor at temperature <i>T</i> produces random voltage fluctuations from the thermal motion of its electrons. The available noise power in a bandwidth <i>B</i> is</p>
''' + eq('N = k &middot; T &middot; B') + '''
<p>with Boltzmann's constant <i>k</i> = 1.38&times;10<sup>&minus;23</sup> J/K. At the reference temperature T<sub>0</sub> = 290 K, <i>kT<sub>0</sub></i> = <b>&minus;174 dBm/Hz</b>. Noise power therefore grows with bandwidth, 10 dB for every factor ten:</p>
''' + table(['Bandwidth', 'kT<sub>0</sub>B (dBm)', 'Example'], [
 ['1 Hz', '&minus;174.0', ''], ['15 kHz', '&minus;132.2', 'one LTE subcarrier'], ['1 MHz', '&minus;114.0', ''], ['18 MHz', '&minus;101.4', 'LTE 20 MHz'],
 ['98.28 MHz', '&minus;94.1', '5G NR 100 MHz'], ['76.6 MHz', '&minus;95.2', 'Wi-Fi 6 80 MHz']], numeric=(1,)) + '''
<h2>Noise figure</h2>
<p>An amplifier adds its own noise. The <b>noise factor</b> <i>F</i> is how much worse the signal-to-noise ratio gets across the device (with the source at 290 K):</p>
''' + eq('F = SNR<sub>in</sub> / SNR<sub>out</sub>,   NF = 10 log<sub>10</sub> F') + '''
<p>An ideal device has NF = 0 dB. A <b>passive</b> element with loss <i>L</i> at 290 K has NF = L: a 3 dB pad degrades the SNR by 3 dB. This is why the first element of a receiver is so important: a lossy filter in front of the LNA adds its loss straight to the system noise figure.</p>
<h2>Friis: noise figure of a cascade</h2>
''' + eq('F<sub>total</sub> = F<sub>1</sub> + (F<sub>2</sub>&minus;1)/G<sub>1</sub> + (F<sub>3</sub>&minus;1)/(G<sub>1</sub>G<sub>2</sub>) + &hellip;   (linear ratios)') + '''
<p>The noise of each stage is divided by the gain in front of it, so later stages matter less. A good LNA early in the chain (high gain, low NF) hides the noise of everything behind it. The program computes this cascade in the <b>Cascade</b> tab for the path from each Source to each Scope. A passive block counts with a noise figure equal to its loss between the two ports that the signal uses: 3.3 dB for a two-way splitter or combiner, 20 dB for the coupled output of a 20 dB coupler.</p>
''' + figure(''.join(bars), 'Cumulative noise figure along the 5G receiver of example 02. The filter in front adds its 1.2 dB, the LNA brings the total to 2.6 dB, and the lossy mixer hardly matters because the LNA gain divides its noise.') + '''
<div class="calc" id="c6"><b>Cascade calculator</b> (edit gains and noise figures in dB)<table id="t6"><tr><th>Stage</th><th>Gain (dB)</th><th>NF (dB)</th><th>&Sigma; Gain</th><th>&Sigma; NF</th></tr></table></div>
<script>(function(){var st=[["Filter",-1.2,1.2],["LNA",18,1.4],["Mixer",-7,8],["IF amp",25,4]],t=document.getElementById('t6');
function calc(){var g=1,f=1;for(var i=0;i<st.length;i++){var gi=parseFloat(document.getElementById('g'+i).value),ni=parseFloat(document.getElementById('n'+i).value);
f+=(Math.pow(10,ni/10)-1)/g;g*=Math.pow(10,gi/10);document.getElementById('sg'+i).textContent=(10*Math.log10(g)).toFixed(2);document.getElementById('sn'+i).textContent=(10*Math.log10(f)).toFixed(2);}}
for(var i=0;i<st.length;i++){var r=t.insertRow();r.innerHTML='<td>'+st[i][0]+'</td><td><input id="g'+i+'" value="'+st[i][1]+'" oninput="window.c6()"></td><td><input id="n'+i+'" value="'+st[i][2]+'" oninput="window.c6()"></td><td id="sg'+i+'"></td><td id="sn'+i+'" class="out"></td>';}
window.c6=calc;calc();})();</script>
<h2>Sensitivity and SNR</h2>
<p>The weakest signal a receiver can use is set by the noise at its input and the SNR the demodulator needs:</p>
''' + eq('S<sub>min</sub> = &minus;174 + 10 log<sub>10</sub>(B) + NF + SNR<sub>required</sub>   [dBm]') + '''
<p>Example: 5G NR 100 MHz (B = 98.28 MHz), NF = 3.2 dB, SNR needed 10 dB: S<sub>min</sub> = &minus;174 + 79.9 + 3.2 + 10 = <b>&minus;80.9 dBm</b>.</p>
<h2>Dynamic range</h2>
<p>The <b>dynamic range</b> is the span from the noise floor up to the largest signal the receiver handles without too much distortion: P1dB, or the level where intermodulation reaches the noise floor. The <b>spurious-free dynamic range</b> for a cubic nonlinearity is</p>
''' + eq('SFDR = (2/3) &middot; (IIP3 &minus; (&minus;174 + NF + 10 log<sub>10</sub>B))   [dB]') + '''
<h2>Measuring the noise figure</h2>
<p>The <b>Noise Figure Analyzer</b> (ribbon page <i>Instruments</i>) measures the noise figure and the gain of a device versus frequency. A real instrument does it with the Y-factor method: a calibrated noise source at the input of the device is switched between two noise temperatures, and the ratio of the output powers gives both numbers. The program obtains the same result from the Friis formula at every frequency, for an instrument whose own receiver adds no noise.</p>
<ol><li>Place the analyzer and wire one of its purple ports to the input of the device and the other to its output, in either order. The noise source is always the port at the input.</li>
<li>Set the start and stop frequencies and press <kbd>F6</kbd>. The <i>Noise 1</i> window shows the <b>noise figure</b> and the <b>gain</b>, or the <b>noise temperature</b> at the input, T<sub>e</sub> = 290 K &middot; (F &minus; 1), with the same markers as the other displays. The Log lists the device and the values in the middle of the sweep.</li></ol>
<ul><li>The x axis is the frequency at the input of the device, and mixers translate it along the path. With a quadrature mixer the noise figure is the double-sideband one.</li>
<li>Outside the passband of a filter the noise figure rises as fast as the gain falls, because a passive block has a noise figure equal to its loss at each frequency. The other outputs of a splitter or coupler, and the other inputs of a combiner, end in matched loads at 290 K.</li>
<li>As in the Cascade table, the stages are matched and a mixer adds no noise from its image band. The <b>Cascade</b> table gives the same value at the centre frequency of the source.</li>
<li>The quantization noise of an ADC is included if the ADC has a sampling rate. The noise received by an antenna is not included. The Log says what is missing.</li></ul>
''' + figure(img('ui_noise_figure.png', 'Noise figure display'), 'Example 02, cell 3: noise figure and gain of the receiver versus the RF frequency.') + '''
<h2>Noise in the program</h2>
<ul>
<li><b>Source &#9656; Source thermal noise (290 K) = On</b> (the default) adds white Gaussian noise of <i>kT<sub>0</sub></i> over the whole simulated window to the source output and marks the signal as <i>noisy</i>.</li>
<li>A noisy signal makes every block add its own noise, <b>referred to its input</b>: density <i>kT<sub>0</sub>(F&minus;1)</i> before the block's gain and selectivity. The noise is therefore shaped by filters and amplified by gains exactly as in the Friis formula. Blocks with a noise-figure parameter (amplifier, mixer) use it; passive blocks (attenuator, filter, line, splitter, path loss, isolator, diplexer) use their loss.</li>
<li>A passive element at 290 K leaves an input noise floor of <i>kT<sub>0</sub></i> unchanged at its output (a pad lowers signal and noise equally but adds back the missing noise).</li>
<li>The <b>Antenna</b> block adds the noise its surroundings put at its terminals, <i>k&middot;T<sub>ant</sub>&middot;B</i>, with a noise temperature parameter (290 K by default; a dish looking at the cold sky may have 50&ndash;100 K). This noise does <i>not</i> scale with the antenna gain, which is exactly why a high-gain receive antenna improves the SNR: the signal grows by G<sub>r</sub>, the noise does not. The <b>Path Loss</b> block is a pure attenuator in the time domain (the receive antenna sets the floor), though in the Cascade table it counts as a lossy element with NF = loss.</li>
<li>With noise off, noise figures only appear in the <b>Cascade</b> table.</li>
<li>The <b>ADC</b> adds <i>quantization noise</i> regardless: &Delta;&sup2;/12 per real component, where &Delta; = 2V<sub>fs</sub>/2<sup>N</sup>. For a full-scale sine SQNR = 6.02 N + 1.76 dB (10 bit &asymp; 62 dB, 12 bit &asymp; 74 dB). A signal 20 dB below full scale loses 20 dB of SQNR, which is why receivers have automatic gain control. With a <i>sampling rate</i> f<sub>s</sub> this noise spreads over 0 &hellip; f<sub>s</sub>/2, and the ADC gets a noise figure in the Cascade table: 12 bit, &minus;5 dBm full scale and 400 MS/s give &minus;5 &minus; 74 &minus; 10 log<sub>10</sub>(200 &middot; 10<sup>6</sup>) = &minus;162 dBm/Hz, a noise figure of 12.2 dB.</li>
</ul>
''' + tryit('<b>Example 02, cell 3.</b> Press F6: the noise figure of the receiver is 3.85 dB in the middle of the channel and rises towards its edges, where the filters lose more and the later stages count more. <b>Example 02, cell 1.</b> Press F5 and open the <i>Cascade</i> tab (about 3 dB total NF up to the IF amplifier). Compare the noise floor at <i>Scope: antenna</i> (&minus;94 dBm per 98 MHz channel, the &minus;174 dBm/Hz thermal floor) with <i>Scope: LNA out</i>: the floor rises by the LNA gain plus its NF. Now set the <i>n78 band filter</i> insertion loss to 4 dB: the cumulative NF rises by about 2.8 dB. Set the <i>ADC</i> resolution to 8 bit: the quantization noise rises by 24 dB and becomes comparable to the thermal noise at <i>Scope: ADC out</i>: the ADC is now a limit of the receiver. Raise the IF amplifier gain by 10 dB to see the trade-off between noise and clipping.')
    return lead, body

def filters():
    def x_for_db(kind, target=-50.0):
        lo, hi = 1.0, 50.0
        for _ in range(60):
            mid = (lo + hi) / 2
            if filter_gain_db(kind, 5, mid) > target: lo = mid
            else: hi = mid
        return hi
    xs_axis = [i / 100 for i in range(0, 301)]
    families = (('butter', 'Butterworth', COLORS[0]), ('cheb1', 'Chebyshev I (0.5 dB ripple)', COLORS[1]),
                ('cheb2', 'Chebyshev II (50 dB)', COLORS[2]), ('elliptic', 'Elliptic (0.5 dB / 50 dB)', COLORS[3]))
    approx_fig = svg_plot([dict(x=xs_axis, y=[filter_gain_db(k, 5, v) for v in xs_axis], label=l, color=c) for k, l, c in families],
                          'normalised frequency x = f / edge', 'attenuation (dB)', xlim=(0, 3), ylim=(-80, 2))
    approx_html = ('<h3>Choosing the mask: Butterworth, Chebyshev, elliptic</h3>'
        '<p>For the same order, giving up flatness buys a steeper transition. All four families are low-pass prototypes that the block maps to the other responses (high-pass: f&#8320;/f; band-pass: |f&minus;f&#8320;|/(BW/2); band-stop: (BW/2)/|f&minus;f&#8320;|).</p>'
        + figure(approx_fig, 'Fifth-order low-pass masks. Frequency at which 50 dB of attenuation is reached: Butterworth x = %.2f, Chebyshev I x = %.2f, elliptic x = %.2f (Chebyshev II reaches it at x = 1 by definition). The price of the steeper skirt: ripple in the passband (Chebyshev I, elliptic) or in the stopband (Chebyshev II, elliptic).' % (x_for_db('butter'), x_for_db('cheb1'), x_for_db('elliptic')))
        + table(['Approximation', 'Passband', 'Stopband', 'What the edge means', 'Typical use'], [
            ['<b>Butterworth</b>', 'maximally flat', 'monotonic, slow roll-off', '&minus;3 dB frequency', 'amplitude flatness matters; simple filters'],
            ['<b>Chebyshev I</b>', 'equal ripple (Rp)', 'monotonic, steeper', 'end of the ripple band (attenuation = Rp)', 'band-select filters, duplexers'],
            ['<b>Chebyshev II</b>', 'maximally flat', 'equal ripple, at least As', 'start of the stopband (attenuation = As)', 'flat passband but guaranteed spur rejection'],
            ['<b>Elliptic</b> (Cauer)', 'equal ripple (Rp)', 'equal ripple, at least As', 'end of the ripple band; the stopband edge follows from the order, Rp and As', 'steepest transition for a given order: cavity and SAW/BAW-like masks']])
        + '<p>The parameters <i>Passband ripple</i> (Chebyshev I, elliptic) and <i>Stopband attenuation</i> (Chebyshev II, elliptic) appear only when they apply. The steeper the skirt, the worse the group delay near the band edge; the program does not model this (the response is zero-phase).</p>')
    lead = 'Filters select, splitters share, couplers sample, cables attenuate with a slope. All of them cost level and add noise.'
    x = [i / 50 for i in range(0, 201)]
    ser = []
    for n, c in ((1, COLORS[0]), (2, COLORS[1]), (4, COLORS[2]), (8, COLORS[3])):
        ser.append(dict(x=x, y=[-10 * math.log10(1 + (v ** (2 * n))) if v > 0 else 0 for v in x], label='order %d' % n, color=c))
    fig = svg_plot(ser, 'frequency / cutoff', 'attenuation (dB)', xlim=(0, 4), ylim=(-60, 2), hlines=[-3])
    body = '''
<h2>Filters</h2>
<p>A filter passes some frequencies and blocks others. The program models <b>low-pass, high-pass, band-pass and band-stop</b> filters. The shape of the response (the <i>mask</i>) is chosen with the <b>Approximation</b> parameter: <b>Butterworth</b>, <b>Chebyshev I</b>, <b>Chebyshev II</b> or <b>Elliptic</b>. The Butterworth response is the &laquo;maximally flat&raquo; one:</p>
''' + eq('|H(f)|&sup2; = 1 / (1 + (f/f<sub>c</sub>)<sup>2n</sup>)   (low-pass of order n)') + '''
<p>For a band-pass filter the frequency variable is replaced by |f&minus;f<sub>0</sub>| / (BW/2): the 3 dB bandwidth BW is centred on f<sub>0</sub>. The <b>order</b> <i>n</i> sets the steepness: far outside the passband the attenuation grows by 6<i>n</i> dB per octave (20<i>n</i> dB per decade).</p>
''' + figure(svg_plot(ser, 'frequency / cutoff', 'attenuation (dB)', xlim=(0, 4), ylim=(-60, 2), hlines=[-3]), 'Low-pass responses: higher order means a steeper skirt (&minus;3 dB at the cutoff for every order).') + '''
''' + approx_html + '''<ul>
<li><b>Insertion loss</b> (IL): loss in the passband. It adds directly to the noise figure and subtracts from the signal.</li>
<li><b>Band-stop</b> filters map the prototype to (BW/2)/|f&minus;f&#8320;|: the notch is as deep as the prototype's stopband and its edges follow the chosen mask.</li>
<li>Filters are applied in the frequency domain, at the <i>absolute RF frequency</i> of each bin, with <b>zero phase</b>: group delay and phase distortion of real filters are not modelled.</li>
<li>In the S-parameter model the filter is <b>reflective</b>: what is not transmitted is reflected (|S11|&sup2; = 1 &minus; |S21|&sup2;), with a passband return loss parameter. A Touchstone file replaces the model completely and may include phase.</li>
</ul>
<h3>What filters are for</h3>
<ul><li><b>Band selection</b> at the antenna (e.g. n78: 3300&ndash;3800 MHz) so out-of-band interferers do not overload the LNA.</li>
<li><b>Image rejection</b> before a mixer (chapter 8) and <b>channel selection</b> at the IF.</li>
<li><b>Harmonic and spur removal</b> after a PA, and cleaning the out-of-band skirts of a transmitter. In example 01 the band-pass filter removes the far-out spectral regrowth of the PA but not the shoulder inside its passband.</li></ul>
<h2>Splitters, combiners, couplers</h2>
''' + table(['Block', 'Behaviour', 'Typical numbers'], [
 ['<b>Splitter</b> 1:N', 'Each output gets 1/N of the power: 10 log N dB of splitting loss plus excess loss. Ideal outputs are independent copies in the time-domain run; the S-parameter model uses the path input&rarr;output with the other ports terminated.', '1:2 = 3.01 dB, 1:4 = 6.02 dB, 1:8 = 9.03 dB (+ 0.3&ndash;1 dB)'],
 ['<b>Combiner</b> N:1', 'Adds the inputs; each is attenuated by 10 log N dB plus excess loss. Equal <i>uncorrelated</i> signals combine to the power of one (the 3 dB loss of a two-way combiner); two <i>identical</i> signals add their amplitudes (+6 dB, minus the 3 dB of each leg).', 'The inputs may come from different sources: sample rates, centre frequencies and lengths are brought to a common window (see below). Real and complex signals cannot be mixed'],
 ['<b>Directional coupler</b>', 'A through output and a coupled output C dB below the input. The through path loses 1&minus;10<sup>&minus;C/10</sup> of the power (0.044 dB for 20 dB).', '6, 10, 20, 30 dB couplers; used for power monitoring and feedback loops'],
 ['<b>Diplexer</b>', 'Splits a band into a low and a high output with complementary Butterworth responses crossing at &minus;3 dB. Used to separate forward and return paths (CATV) or two bands.', 'Crossover frequency, order, insertion loss'],
 ['<b>Isolator</b>', 'Low forward loss, large reverse isolation (S12). Protects a PA from load mismatch. In the time domain only the forward loss matters.', '0.3&ndash;1 dB, 20&ndash;25 dB isolation']])
    body += '''
<h3>Combining sources at different frequencies</h3>
<p>Each source has its own window (sample rate and centre frequency). When a combiner receives signals that differ, it builds a window that covers all of them (from the lowest to the highest edge, centred in between), interpolates every input onto it with a Kaiser-windowed sinc (more than 70 dB image rejection) and shifts it so that every carrier keeps its absolute RF frequency. The output signal then has this wider window: three 10 MHz LTE carriers of band 20 at 796, 806 and 816 MHz, each simulated in a 61.44 MHz window, give one 81.4 MHz window centred on 806 MHz. Downstream blocks and scopes see all carriers together. Every source generates different random data, so the carriers are uncorrelated. If the combined window would be unreasonably large (carriers 1 GHz apart), the Log suggests separate cells or the real passband representation.</p>
<h2>Cables and equalizers</h2>
<p>Coaxial cable loss grows with frequency, mainly through the skin effect (&prop; &radic;f) plus dielectric loss (&prop; f):</p>
''' + eq('loss<sub>dB</sub>(f) = L<sub>ref</sub> &middot; [ (1&minus;d)&radic;(f/f<sub>ref</sub>) + d &middot; (f/f<sub>ref</sub>) ]') + '''
<p>The <b>Line</b> block implements this law (parameters: loss at a reference frequency, reference frequency, dielectric share <i>d</i>) and a delay, which makes reflections between mismatched blocks interfere in the S-parameter view. In a broadband system the result is a <b>tilt</b>: with 20 dB of loss at 1 GHz the cable loses only 4.3 dB at 54 MHz. A <b>Tilt</b> block (equalizer) with the opposite slope, specified by its gain at a start and at a stop frequency and a shape (linear or &radic;f), flattens the spectrum again. Because everything is applied per frequency bin, wideband signals see the tilt correctly.</p>
<h2>Passive blocks and noise</h2>
<p>Every lossy passive block has a noise figure equal to its loss, so with source noise on a pad leaves the noise floor at kT<sub>0</sub> and only reduces the signal: the SNR drops by the pad's loss. This is how the program makes a cable or filter in front of an LNA hurt the system noise figure.</p>
''' + tryit('<b>Example 07 (CATV).</b> Look at <i>Scope: headend</i> (flat carriers) and <i>Scope: amplifier out</i>: the coax slope and the equalizer compensate each other, so the amplifier sees nearly flat levels. In the Properties of the equalizer set <i>Gain at start</i> to &minus;5 dB and run again: the low channels now stand 10 dB higher than the high ones. <b>Example 08, cell 3.</b> Move the diplexer crossover to 300 MHz and watch which carriers move from one scope to the other; at the crossover both outputs are 3 dB down. <b>Example 08, cell 1.</b> Read the levels at the three scopes and check the 3.31 dB per splitter output (3.01 dB + 0.3 dB excess).')
    return lead, body

def conversion():
    lead = 'A mixer multiplies the signal by a local oscillator and moves it to another frequency. It is the heart of every radio, and the source of images and spurs.'
    sup = svg_boxes(760, 120, [
        dict(x=10, y=40, w=70, h=44, text='Antenna', fill='#d5f5e3'), dict(x=100, y=40, w=70, h=44, text='RF band\nfilter', fill='#d6eaf8'),
        dict(x=190, y=40, w=50, h=44, text='LNA', fill='#fcf3cf'), dict(x=260, y=40, w=70, h=44, text='Image\nfilter', fill='#d6eaf8'),
        dict(x=350, y=40, w=50, h=44, text='Mixer', fill='#fdebd0'), dict(x=420, y=40, w=70, h=44, text='IF\nfilter', fill='#d6eaf8'),
        dict(x=510, y=40, w=70, h=44, text='IF\namplifier', fill='#fcf3cf'), dict(x=600, y=40, w=60, h=44, text='ADC', fill='#f2f3f4'), dict(x=680, y=40, w=70, h=44, text='Digital\nbaseband', fill='#eef3f8'),
        dict(x=335, y=0, w=80, h=24, text='LO 3000 MHz', fill='#fff')],
        arrows=[(80, 62, 100, 62), (170, 62, 190, 62), (240, 62, 260, 62), (330, 62, 350, 62), (400, 62, 420, 62), (490, 62, 510, 62), (580, 62, 600, 62), (660, 62, 680, 62), (375, 24, 375, 40)])
    img_f = svg_boxes(700, 150, [
        dict(x=60, y=60, w=90, h=30, text='IF 500 MHz', fill='#fff'), dict(x=250, y=60, w=60, h=30, text='f_LO 3000', fill='#fff'), dict(x=380, y=60, w=70, h=30, text='RF 3500', fill='#d5f5e3'),
        dict(x=170, y=60, w=60, h=30, text='image 2500', fill='#fadbd8')],
        arrows=[(30, 120, 670, 120, 'frequency (MHz)'), (280, 90, 280, 120), (415, 90, 415, 120), (200, 90, 200, 120), (105, 90, 105, 120)])
    body = '''
<h2>What a mixer does</h2>
<p>Multiply two sinusoids and trigonometry gives sum and difference frequencies:</p>
''' + eq('cos(2&pi;f<sub>RF</sub>t) &middot; cos(2&pi;f<sub>LO</sub>t) = &frac12;cos(2&pi;(f<sub>RF</sub>&minus;f<sub>LO</sub>)t) + &frac12;cos(2&pi;(f<sub>RF</sub>+f<sub>LO</sub>)t)') + '''
<p>A <b>down-converter</b> keeps the difference (the <b>intermediate frequency</b>, IF = |f<sub>RF</sub> &minus; f<sub>LO</sub>|) so that filtering and amplification can happen at a convenient, lower frequency; an <b>up-converter</b> keeps the sum to reach the RF band. In the example receiver: 3500 MHz &minus; 3000 MHz = 500 MHz.</p>
<h2>The superheterodyne receiver</h2>
''' + figure(sup, 'The receiver of example 02.') + '''
<p>The RF band filter limits the band, the LNA sets the noise figure, the <b>image filter</b> removes the image (see below), the mixer converts to the IF where a sharp <b>IF filter</b> selects the channel, and an amplifier brings the level to the ADC.</p>
<h2>The image problem</h2>
<p>A mixer cannot tell a signal at f<sub>LO</sub> + IF from one at f<sub>LO</sub> &minus; IF: both land on the IF. With LO = 3000 MHz and IF = 500 MHz, the wanted signal at 3500 MHz and the <b>image</b> at 2500 MHz would overlap. Anything at the image frequency (noise too: it adds 3 dB to the noise figure) must be removed <i>before</i> the mixer. The farther the image is from the signal (the higher the IF), the easier the filtering; but the IF filter then has to be sharper for the same channel width: this is the central trade-off of the architecture.</p>
''' + figure(img_f, 'Frequency plan: image, LO, RF and IF. The image is mirrored around the LO.') + '''
<p><b>See it in the program.</b> Example 09 sends a wanted signal at 3500 MHz and a 20 dB stronger interferer at the image frequency 2500 MHz into the same receiver (LO 3000 MHz, IF 500 MHz). Without an image filter the IF contains only the interferer's power; with a 3rd-order, 300 MHz wide band-pass filter in front of the mixer the image is 50 dB lower and the wanted signal is recovered. The network analyzer shows the same story as a response: a mixer-based receiver has <i>two</i> passbands, symmetric around the LO.</p>
<h2>The zero-IF receiver and the quadrature mixer</h2>
<p>Put the LO in the centre of the channel and the IF becomes 0 Hz. The image is then the channel itself, mirrored: its upper and lower halves fall on top of each other. A <b>quadrature mixer</b> avoids the loss. It is two mixers with the same LO, shifted by 90&deg; in one of them. If the signal around the LO is the complex envelope z(t) (chapter 3), the outputs after the low-pass filters are proportional to its two parts:</p>
''' + eq('I &prop; Re z(t), &nbsp;&nbsp; Q &prop; Im z(t), &nbsp;&nbsp; I + jQ &prop; z(t)') + '''
<p>Each output alone is a real signal and cannot tell f<sub>LO</sub> + f from f<sub>LO</sub> &minus; f; both together can. The receiver needs no image filter and its channel filters are low-pass filters. What limits it:</p>
<ul>
<li><b>I/Q imbalance.</b> With an amplitude ratio g and a phase error &phi; the image is not cancelled completely. For small errors the image rejection is about 4 / (&epsilon;&sup2; + &phi;&sup2;), with the gain error &epsilon; = g &minus; 1 and &phi; in radians: 0.5 dB and 3&deg; give 28 dB, 0.1 dB and 1&deg; give 40 dB.</li>
<li><b>DC offset.</b> The LO that leaks to the RF input is converted to 0 Hz, in the middle of the channel.</li>
<li><b>Second-order distortion.</b> The difference frequency of two strong signals, or the envelope of a single one, lies at baseband. With tones of power P at the input its level, referred to the input, is 2P &minus; IIP2 (all in dB and dBm).</li>
<li><b>1/f noise</b> of the transistors, strongest near 0 Hz (not modelled).</li>
</ul>
<p>The noise figure of a quadrature mixer is a <b>double-sideband</b> value: the wanted signal arrives on both sides of the LO, just like the noise, so the image noise does not add the 3 dB of a superheterodyne receiver. Between the mixer and the I/Q combiner the signal has half of its RF bandwidth; the Cascade tab takes this into account (it adds 3 dB to the gain that divides the noise of the baseband stages).</p>
<p><b>See it in the program.</b> Example 12 is a zero-IF receiver for LTE at 2140 MHz, with one cell for each problem.</p>
''' + figure(img('ui_zero_if.png', 'Zero-IF receiver'), 'Example 12, cell 1: the wanted channel and a stronger neighbour at the antenna (left), and I + jQ (right), centred on 0 Hz.') + '''
<h2>Sampling and aliasing</h2>
<p>An ADC that takes f<sub>s</sub> samples per second cannot tell a frequency f from f + f<sub>s</sub>, nor from f<sub>s</sub> &minus; f: the samples are the same. Everything at its input therefore appears between 0 and f<sub>s</sub>/2, at</p>
''' + eq('f<sub>out</sub> = |f &minus; f<sub>s</sub> &middot; round(f / f<sub>s</sub>)|') + '''
<p>This is useful and dangerous. An IF can be sampled directly at a rate below its frequency (<b>undersampling</b>): at 400 MS/s the 500 MHz IF appears at 100 MHz. But a blocker at 700 MHz, or at 300 or 900 MHz, appears there too, and no digital filter can separate them afterwards. The <b>anti-aliasing filter</b> in front of the ADC must remove everything outside the chosen band of width f<sub>s</sub>/2, noise included: without it, the noise of all the bands adds up.</p>
<p><b>See it in the program.</b> Give the <b>ADC</b> block a <i>sampling rate</i> (0 leaves the signal at the rate of the simulation, without aliasing). The output is a real signal from 0 to f<sub>s</sub>/2. Only what is inside the simulated window can alias, so add the blockers with a <b>Combiner</b>, and set the <b>Bandwidth</b> in the toolbar to include the noise around the signal. Example 02, cell 4 shows the blocker with and without the filter.</p>
<h2>Other mixer effects</h2>
<ul>
<li><b>Conversion gain / loss</b>: passive diode mixers lose 6&ndash;9 dB; active mixers can have gain. The noise figure is roughly the loss.</li>
<li><b>Compression and IP3</b> are usually quoted at the <i>input</i> (IP1dB 0 &hellip; +10 dBm, IIP3 +10 &hellip; +20 dBm). A mixer after a high-gain LNA sees large signals and is often the linearity limit of the receiver (cascade tab: look at the cumulative OIP3).</li>
<li><b>Phase noise</b>: a real oscillator is not a single line; its phase jitters, and the mixer copies the jitter to every signal. Data sheets give the noise in 1 Hz at some offset from the carrier, in dBc/Hz. It has two effects. The points of the constellation turn, which raises the EVM. And the noise sidebands of a strong neighbour fall into the wanted channel, where no filter can remove them (<b>reciprocal mixing</b>). Both mixer blocks have the phase noise at 1 MHz offset and the loop bandwidth of the PLL as parameters: the noise is flat inside the loop bandwidth and falls 20 dB per decade outside. The default, &minus;200, switches it off. The Log shows the phase error in degrees rms; in radians it is about the EVM that it causes, less the slow part that the receiver corrects. Example 12, cell 5 compares a clean and a noisy LO.</li>
<li><b>Spurs</b>: real mixers produce m&middot;f<sub>RF</sub> &plusmn; n&middot;f<sub>LO</sub> products. Frequency planning chooses LO and IF so that low-order products do not fall into the IF band.</li>
<li><b>High-side vs low-side LO</b>: if the LO is above the RF, the output spectrum is <b>mirrored</b> (spectral inversion): the upper edge of the RF becomes the lower edge of the IF.</li>
</ul>
<h2>How the program models it</h2>
''' + table(['Representation', 'Behaviour'], [
 ['<b>Complex baseband</b>, window without the LO', 'Single-sideband conversion: the signal centre moves to |f<sub>RF</sub>&minus;f<sub>LO</sub>| (difference) or f<sub>RF</sub>+f<sub>LO</sub> (sum); a mirrored spectrum is conjugated. Only what is inside the window exists: an image outside it is not simulated.'],
 ['<b>Complex baseband</b>, window that contains the LO (difference mode)', 'Like a real multiplier: the spectrum is split at f<sub>LO</sub>; the part above it is shifted down, the part below it is <i>mirrored</i> and shifted up, and both land on |f&minus;f<sub>LO</sub>|. A wanted signal and an interferer at the image frequency, combined into one window with a <b>Combiner</b>, therefore fall on top of each other at the IF (example 09).'],
 ['<b>Real passband</b>', 'The waveform is multiplied by 2cos(2&pi;f<sub>LO</sub>t): sum and difference products both appear with the same level, together with the products of the amplifier-style nonlinearity at the RF port. A filter afterwards selects the wanted one, exactly like in hardware. Needs fs &gt; 2 &times; (f<sub>RF</sub>+f<sub>LO</sub>).'],
 ['<b>Quadrature Mixer</b> block', 'Always gives two real outputs, I and Q, that start at 0 Hz. A complex-baseband input is first centred on the LO (the window grows if necessary). The <b>I/Q Combiner</b> block turns them into a complex-baseband signal around 0 Hz.']]) + '''
<p>In the network analyzer the frequency is tracked through the mixer: block <i>k</i> is evaluated at the frequency present at its input, and the plot's x axis is the RF input frequency. That is why the IF filter at 500 MHz shows its passband at the RF frequency 3500 MHz in example 02.</p>
''' + tryit('<b>Example 08, cell 2 (real passband).</b> Two tones at 990 and 1010 MHz mixed with a 900 MHz LO. Press F5: the scope after the mixer shows the difference products at 90 and 110 MHz <i>and</i> the sum products at 1890 and 1910 MHz at equal level; the IF filter removes the sums. Change the LO to 1000 MHz: what happens to the products? (Both difference products now land on the same 10 MHz line, and the sums move to 1990 and 2010 MHz.) <b>Example 09</b> shows the image problem and its cure (open it and compare the two cells). <b>Example 02.</b> In the mixer set LO to 4000 MHz: the output spectrum is mirrored (see the Log) but the IF centre stays at 500 MHz. In the Network analyzer cell, move the VNA sweep to 2000&ndash;3000 MHz: you now see the filter response at the <i>image</i> frequency, where the IF filter still passes the signal but the image filter must reject it.')
    return lead, body

def propagation():
    lead = 'Between two antennas the signal loses 80 to 200 dB. Link budgets and path-loss models are the language of radio planning.'
    d = [10 ** (v / 20) for v in range(20, 81)]  # 10 m .. 10 km
    f = 3.5e9
    def uma(dd, los, hb=25.0, hm=1.5):
        d3 = math.sqrt(dd * dd + (hb - hm) ** 2); lf = 20 * math.log10(f / 1e9)
        bp = 4 * (hb - 1) * (hm - 1) * f / 299792458.0
        if dd <= bp: l = 28 + 22 * math.log10(d3) + lf
        else: l = 28 + 40 * math.log10(d3) + lf - 9 * math.log10(bp ** 2 + (hb - hm) ** 2)
        n = 13.54 + 39.08 * math.log10(d3) + lf - 0.6 * (hm - 1.5)
        return l if los else max(l, n)
    def tworay(dd, hb=25.0, hm=1.5):
        dc = 4 * math.pi * hb * hm * f / 299792458.0
        return fspl(dd, f) if dd <= dc else 40 * math.log10(dd) - 20 * math.log10(hb) - 20 * math.log10(hm)
    def logd(dd, n=3.2): return fspl(1.0, f) + 10 * n * math.log10(dd) if dd > 1 else fspl(dd, f)
    ser = [dict(x=d, y=[fspl(v, f) for v in d], label='free space', color='#888'),
           dict(x=d, y=[tworay(v) for v in d], label='two-ray (25 m / 1.5 m)', color=COLORS[1]),
           dict(x=d, y=[logd(v) for v in d], label='log-distance, n = 3.2', color=COLORS[3]),
           dict(x=d, y=[uma(v, True) for v in d], label='3GPP UMa LOS', color=COLORS[2]),
           dict(x=d, y=[uma(v, False) for v in d], label='3GPP UMa NLOS', color=COLORS[0])]
    fig = svg_plot(ser, 'distance (m)', 'path loss (dB)', xlim=(10, 10000), ylim=(60, 170), logx=True)
    pl300 = uma(300, False); pllos = uma(300, True)
    body = '''
<h2>Antennas and gain</h2>
<p>An antenna does not create power; it concentrates it. <b>Gain in dBi</b> is the power density in the best direction relative to an isotropic radiator. A transmit antenna of gain <i>G<sub>t</sub></i> fed with power <i>P<sub>t</sub></i> radiates the same power density in its main direction as an isotropic source of <b>EIRP = P<sub>t</sub> + G<sub>t</sub></b> (in dB). A receive antenna of gain <i>G<sub>r</sub></i> captures an effective area</p>
''' + eq('A<sub>e</sub> = G<sub>r</sub> &lambda;&sup2; / (4&pi;)') + '''
<p>The 1.2 m dish at 12 GHz has about 41 dBi, a handset 0 dBi or less, a 5G massive-MIMO array 20+ dBi. In the program the <b>Antenna</b> block applies a gain (minus pointing/polarization loss) to the signal; use one at each end of the link.</p>
<h2>Free space: the Friis equation</h2>
''' + eq('P<sub>r</sub> = P<sub>t</sub> G<sub>t</sub> G<sub>r</sub> (&lambda; / 4&pi;d)&sup2;') + '''
<p>In decibels, with the <b>free-space path loss</b> FSPL = 20 log<sub>10</sub>(4&pi;d f / c):</p>
''' + eq('FSPL(dB) = 32.44 + 20 log<sub>10</sub> d<sub>km</sub> + 20 log<sub>10</sub> f<sub>MHz</sub>') + '''
<p>FSPL grows 6 dB per doubling of distance <i>and</i> of frequency. Examples: 1 km at 1 GHz = 92.4 dB; 300 m at 3.5 GHz = 92.8 dB; geostationary satellite (35 786 km) at 11.7 GHz = 204.9 dB.</p>
<div class="calc"><b>Link budget calculator</b><br>
<label>Transmit power (dBm)</label><input id="l1" value="29" oninput="lb()"><br><label>Tx antenna gain (dBi)</label><input id="l2" value="17" oninput="lb()"><br>
<label>Frequency (MHz)</label><input id="l3" value="3500" oninput="lb()"><br><label>Distance (m)</label><input id="l4" value="300" oninput="lb()"><br>
<label>Extra loss (dB)</label><input id="l5" value="28.4" oninput="lb()"><br><label>Rx antenna gain (dBi)</label><input id="l6" value="-3" oninput="lb()"><br>
<label>Bandwidth (MHz)</label><input id="l7" value="98.28" oninput="lb()"><br><label>Receiver noise figure (dB)</label><input id="l8" value="2" oninput="lb()"><br>
Free-space loss: <span class="out" id="lo1"></span> dB &middot; received power: <span class="out" id="lo2"></span> dBm &middot; noise floor: <span class="out" id="lo3"></span> dBm &middot; <b>SNR: <span class="out" id="lo4"></span> dB</b></div>
<script>function lb(){var v=function(i){return parseFloat(document.getElementById(i).value)};var fs=32.44+20*Math.log10(v('l4')/1000)+20*Math.log10(v('l3'));
var pr=v('l1')+v('l2')-fs-v('l5')+v('l6');var n=-174+10*Math.log10(v('l7')*1e6)+v('l8');
document.getElementById('lo1').textContent=fs.toFixed(1);document.getElementById('lo2').textContent=pr.toFixed(1);document.getElementById('lo3').textContent=n.toFixed(1);document.getElementById('lo4').textContent=(pr-n).toFixed(1);}lb();</script>
<p>(The default &laquo;extra loss&raquo; of 28.4 dB is the difference between free space and the 3GPP urban NLOS model at 300 m, so the default values reproduce the table below.)</p>
<h2>Real channels: path-loss models</h2>
<p>Buildings, ground reflections and foliage make the real loss larger. Models fit measurements with a few parameters. The <b>Path Loss</b> block offers:</p>
''' + table(['Model', 'Formula idea', 'Valid for'], [
 ['Free space (Friis)', '20 log(4&pi;df/c)', 'Line of sight, any frequency'],
 ['Two-ray ground', 'Direct + ground-reflected ray: 40 log d &minus; 20 log(h<sub>t</sub>h<sub>r</sub>) beyond the crossover distance d<sub>c</sub> = 4&pi;h<sub>t</sub>h<sub>r</sub>/&lambda;', 'LOS over flat ground'],
 ['Log-distance', 'FSPL(d<sub>0</sub>) + 10 n log(d/d<sub>0</sub>); n = 2 free space, 3&ndash;4 urban, 4&ndash;6 indoor obstructed', 'Measured exponent'],
 ['Okumura-Hata', 'Empirical urban/suburban/open fits (Hata, 1980)', '150&ndash;1500 MHz, 1&ndash;20 km, h<sub>b</sub> 30&ndash;200 m'],
 ['COST 231-Hata', 'Hata extended upward, +3 dB in metropolitan centres', '1500&ndash;2000 MHz, 1&ndash;20 km'],
 ['3GPP TR 38.901 UMa / UMi / InH', 'Dual-slope LOS with a breakpoint distance; NLOS = max(LOS, NLOS formula)', '0.5&ndash;100 GHz; UMa/UMi to 5 km, InH to 150 m']]) + '''
<p>The block evaluates the loss at the <i>absolute frequency of every bin</i>, so a wideband signal sees the channel's frequency dependence, and it warns in the Log when frequency or distance fall outside the model's validity range. A free <b>extra loss</b> parameter stands for rain, foliage, body or fade margin (for satellite links at Ku band, 1&ndash;3 dB in clear conditions up to 10 dB or more in heavy rain).</p>
''' + figure(fig, 'Path loss at 3.5 GHz for a 25 m base station and a 1.5 m terminal (the program\'s formulas). The two-ray curve follows free space up to its crossover distance (5.5 km here) and then falls off at 40 dB per decade; the 3GPP urban models are specified up to 5 km and are shown beyond only for comparison. NLOS is far worse than line of sight.') + '''
<h2>A complete link: 5G downlink (example 03)</h2>
''' + table(['Step', 'Level', 'Comment'], [
 ['Source (gNB signal)', '&minus;10 dBm', 'NR 100 MHz'], ['PA, gain 40 dB', '+30 dBm', 'average; PAPR 10 dB &rarr; peaks +40 dBm, OP1dB 43'], ['Band filter, 1 dB', '+29 dBm', ''],
 ['Array antenna, 17 dBi', '+46 dBm EIRP', ''], ['3GPP UMa NLOS, 300 m, 3.5 GHz', '&minus;%.1f dB' % pl300, 'LOS would be only %.1f dB' % pllos], ['Handset antenna 0 dBi &minus; 3 dB body', '&minus;78.2 dBm', 'received signal at the antenna terminals'],
 ['Noise at the antenna: &minus;174 + 79.9 (98 MHz)', '&minus;94.1 dBm', 'k T<sub>0</sub> B; does not grow with antenna gain'], ['SNR at the antenna', '15.8 dB', ''],
 ['LNA noise figure 2 dB', '&minus;2 dB', ''], ['<b>SNR after the LNA</b>', '<b>about 14 dB</b>', 'enough for 16/64-QAM']]) + '''
<p>Press F5 in example 03 and open the Channel / ACLR table. At <i>Scope: received</i> the channel power is &minus;78.2 dBm and the &laquo;adjacent channel&raquo; power is the thermal noise floor, &minus;94.0 dBm: the 15.8 dB &laquo;ACLR&raquo; shown there is the SNR. At <i>Scope: LNA out</i> it is 13.9 dB: the LNA's 2 dB noise figure. Switch the channel to <b>LOS</b>: the received power rises to &minus;50.5 dBm (SNR 40 dB).</p>
''' + tryit('<b>Example 03, cell 2</b> compares six models at 200 m side by side. Free space is the optimistic bound; 3GPP UMa NLOS is about 25 dB worse; log-distance with n = 3.2 sits in between. Change the distance to 1000 m in all blocks (select each, edit <i>Distance</i>) and see how the spread between models changes: the models have different slopes (20, 40, 32, 22/40 and 39 dB per decade). <b>Example 06 (satellite).</b> Press F5: the carrier arrives at &minus;83.9 dBm at the dish terminals, against a noise floor of &minus;106.0 dBm in 18 MHz (the dish is set to 100 K), an SNR of 22 dB; after the LNB the Channel / ACLR table gives 20.4 dB. Raise the <i>extra loss</i> of the channel from 2 to 12 dB (heavy rain): the SNR falls by 10 dB to 10.7 dB, close to the limit of a robust QPSK link. Now set the dish noise temperature to 290 K: how much do you lose, and why does a satellite dish prefer a cold sky?')
    return lead, body

def sparams():
    lead = 'S-parameters describe how a network reflects and transmits waves. A network analyzer measures them; a datasheet or a Touchstone file stores them.'
    # Smith chart
    cx, cy, R = 250, 250, 220
    sm = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 500 500" width="500" font-family="Helvetica,Arial,sans-serif" font-size="12"><rect width="500" height="500" fill="#fff"/>',
          '<defs><clipPath id="u"><circle cx="%d" cy="%d" r="%d"/></clipPath></defs>' % (cx, cy, R),
          '<circle cx="%d" cy="%d" r="%d" fill="none" stroke="#333" stroke-width="1.5"/><line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#bbb"/>' % (cx, cy, R, cx - R, cy, cx + R, cy)]
    sm.append('<g clip-path="url(#u)" fill="none" stroke="#9aa5b1">')
    for r in (0.2, 0.5, 1, 2, 5):
        sm.append('<circle cx="%.1f" cy="%d" r="%.1f"/>' % (cx + R * r / (1 + r), cy, R / (1 + r)))
    for x in (0.2, 0.5, 1, 2, 5):
        for s in (1, -1): sm.append('<circle cx="%d" cy="%.1f" r="%.1f"/>' % (cx + R, cy - s * R / x, R / x))
    sm.append('</g>')
    for r in (0.2, 0.5, 1, 2, 5):
        sm.append('<text x="%.1f" y="%d" fill="#555" text-anchor="middle">%g</text>' % (cx + R * (r - 1) / (r + 1) + 0, cy + 14, r))
    pts = []
    for i in range(0, 60):
        t = i / 59.0; g = complex(0.6 * (1 - t) * math.cos(2.4 * t * math.pi + 0.5), 0.6 * (1 - t) * math.sin(2.4 * t * math.pi + 0.5))
        pts.append('%.1f,%.1f' % (cx + R * g.real, cy - R * g.imag))
    sm.append('<polyline points="%s" fill="none" stroke="#d62728" stroke-width="2"/><text x="%d" y="30" font-weight="bold">S11 of a matched filter: a spiral towards the centre (perfect match)</text></svg>' % (' '.join(pts), 8))
    two = svg_boxes(560, 170, [dict(x=200, y=50, w=160, h=70, text='Two-port\nnetwork [S]', fill='#eef3f8')],
                    arrows=[(40, 70, 200, 70, 'a1 (incident)'), (200, 100, 40, 100, 'b1 (reflected)'), (360, 70, 520, 70, 'b2 (transmitted)'), (520, 100, 360, 100, 'a2 (incident)')])
    ts = '''! 5G NR n78 band-pass filter - synthetic example data
# MHz S DB R 50
3000.00  -0.006 -54.00  -28.602 -144.00  -28.602 -144.00  -0.006 -54.00
3005.00  -0.006 -55.44  -28.285 -145.44  -28.285 -145.44  -0.006 -55.44
...'''
    body = '''
<h2>Waves, ports and S-parameters</h2>
<p>At RF frequencies the wavelength is comparable to the circuit size, so voltages and currents depend on position. Engineers describe a network by <b>waves</b>: <i>a</i> is the wave going <i>into</i> a port, <i>b</i> the wave coming <i>out</i>, both normalized to the reference impedance (50 &Omega;) so that |a|&sup2; and |b|&sup2; are powers.</p>
''' + figure(two, 'A two-port network.') + eq('b<sub>1</sub> = S<sub>11</sub>a<sub>1</sub> + S<sub>12</sub>a<sub>2</sub>;   b<sub>2</sub> = S<sub>21</sub>a<sub>1</sub> + S<sub>22</sub>a<sub>2</sub>') + table(['Parameter', 'Meaning', 'Typical use'], [
 ['<b>S11</b>', 'Reflection at port 1 with port 2 terminated', 'Input match: return loss'], ['<b>S21</b>', 'Transmission from port 1 to port 2', 'Gain, insertion loss, filter response'],
 ['<b>S12</b>', 'Reverse transmission', 'Isolation of an amplifier or isolator'], ['<b>S22</b>', 'Reflection at port 2', 'Output match']]) + '''
<h2>Return loss, VSWR, mismatch</h2>
''' + eq('RL(dB) = &minus;20 log<sub>10</sub>|S11|,   VSWR = (1+|S11|)/(1&minus;|S11|),   mismatch loss = &minus;10 log<sub>10</sub>(1&minus;|S11|&sup2;)') + '''
<p>A return loss of 10 dB (|S11| = 0.32, VSWR 1.92) reflects 10 % of the power. 20 dB (VSWR 1.22) reflects 1 %. Reflected power is not only wasted: it returns to an amplifier, and two mismatched ports form a resonator, which is why S11 and S21 show <b>ripples</b> that depend on cable length (try the delay of the Line block).</p>
<h2>The Smith chart</h2>
<p>The Smith chart maps the reflection coefficient &Gamma; (= S11 of a load) onto a disc where the circles are lines of constant resistance and the arcs lines of constant reactance, both normalized to 50 &Omega;. The centre is a perfect match, the left end a short, the right end an open circuit, the upper half inductive, the lower half capacitive. Moving along the cable rotates the point clockwise around the centre.</p>
''' + figure(''.join(sm), 'Smith chart with constant-resistance circles (0.2, 0.5, 1, 2, 5) and a reflection curve spiralling to the centre as the match improves.') + '''
<h2>Cascading two-ports</h2>
<p>For two networks A and B in series, with port 2 of A connected to port 1 of B, the total S-parameters include the <i>multiple reflections</i> between them:</p>
''' + eq('S<sub>21</sub> = A<sub>21</sub>B<sub>21</sub> / (1 &minus; A<sub>22</sub>B<sub>11</sub>);   S<sub>11</sub> = A<sub>11</sub> + A<sub>12</sub>A<sub>21</sub>B<sub>11</sub> / (1 &minus; A<sub>22</sub>B<sub>11</sub>)') + '''
<p>The program cascades every block of the device between the analyzer's ports with these formulas at each sweep frequency. If the two networks are perfectly matched (S11 = S22 = 0) the gains simply add in dB.</p>
<h2>The Network Analyzer block</h2>
<ul>
<li><b>Port 1</b> is on its right side and <b>port 2</b> on its left side. Wire one of them to the input of the device under test and the other to its output, in whichever order suits the drawing. S21 always goes from port 1 to port 2: with port 1 at the output of an amplifier, its gain is S12 and its input match is S22.</li>
<li>One port must be at an input and the other at an output of the chain. The transmission between two outputs (for example the isolation of a splitter) or between two inputs is not calculated; the log then says that there is no path.</li>
<li>Set start, stop and number of points, and press <kbd>F6</kbd>. The <i>Network 1</i> window shows S11, S21, S12, S22 as <b>magnitude</b>, <b>phase</b> or <b>Smith chart</b>, with markers (peak, min, band) like the spectrum.</li>
<li>Branches that leave the path (unused splitter outputs) are treated as matched terminations. Mixers translate the frequency along the path (the x axis is always the frequency at the input of the device, also when port 2 is there).</li>
<li>The analyzer itself does not accept a Touchstone file: it is the instrument that <i>measures</i> S-parameters, so it has none of its own. Amplifier, attenuator, filter, line, isolator, splitter, combiner, coupler, diplexer, mixer, antenna and path loss all have an S-parameter model. Return-loss and isolation parameters of these models affect the analyzer only, not the time-domain run.</li>
</ul>
<h2>Circuit-level cells</h2>
<p>In a circuit-level cell the S-parameters are those of the whole circuit between its <b>Ports</b>, found by nodal analysis: the program writes Kirchhoff's current law for every net and the equations of every component, applies a wave to each port in turn and reads the waves that come out. Any topology is allowed, with one to nine ports, each with its own reference impedance.</p>
<ul><li>Inductors and capacitors have an optional quality factor, constant with frequency. Lines are given by their impedance and an electrical or physical length, with a loss that grows with &radic;f.</li>
<li>An S-parameter file may have any number of ports: the number in its extension (.s3p &hellip;) sets the pins of the component. Its reference impedance is taken into account.</li>
<li>When the cell is used in a system-level cell its S-parameters are referred to 50 &Omega;. Port 1 is the input and the other ports are outputs.</li></ul>
<h2>Touchstone files</h2>
<p><b>Every block with an input accepts a Touchstone file</b> (exceptions: the network analyzer, which measures them, and the I/Q combiner, which is arithmetic). In <i>Properties &#9656; S-parameters</i> choose <i>Touchstone file</i> and select a <code>.s2p</code> (or <code>.s1p</code>, <code>.s3p</code>, &hellip;) file. The file replaces the built-in model: the network analyzer uses its S11/S21/S12/S22; the time-domain run uses its S21 as the block's complex frequency response (magnitude <i>and</i> phase). For nonlinear blocks (amplifier, mixer) the file sets the gain and its flatness, while compression and intercept points still come from the datasheet-style parameters. Relative file paths are resolved against the project's folder.</p>
<pre>''' + esc(ts) + '''</pre>
<ul><li>Format: option line <code># &lt;Hz|kHz|MHz|GHz&gt; S &lt;RI|MA|DB&gt; R 50</code>, then one line per frequency. Two-port column order is <b>S11, S21, S12, S22</b>; RI = real/imaginary, MA = magnitude/angle (degrees), DB = dB/angle.</li>
<li>Values between the tabulated frequencies are linearly interpolated; outside the table the end values are held.</li>
<li>For files with more than two ports the S-parameters between port 1 and port 2 are used (other ports assumed matched). For multi-port blocks (splitter, combiner, &hellip;) the file is used by the analyzer only; the Log says so.</li>
<li>The reference impedance is assumed to be 50 &Omega;.</li></ul>
''' + tryit('<b>Example 02, cell 2.</b> Press F6. The band filter and the LNA come from Touchstone files, so S21 shows the real-looking ripple and droop of the LNA. In the Properties of the filter, switch <i>S-parameters</i> back to <i>Built-in model</i> and press F6 again: the curve becomes the smooth Butterworth. <b>Example 07, cell 2.</b> Two analyzers measure the same coax, one with the built-in model, one with the file <code>coax_25m.s2p</code>: compare their S21 and phase; then use the Smith chart for S11. Use <i>Min</i> and <i>Peak</i> markers to read the lowest return loss.')
    return lead, body
