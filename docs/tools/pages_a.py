from lib import *
import math

def index():
    lead = 'Build a radio system as a block diagram, press <b>Run</b>, and see what happens to the spectrum: noise, distortion, filtering, frequency conversion, propagation. These pages teach the communication-systems ideas behind every block.'
    body = '''
<h2>What the program does</h2>
<p>You draw a <b>schematic</b>: a signal source (an LTE, 5G NR or Wi-Fi OFDM waveform, a CATV carrier comb, a pair of test tones, or a captured IQ file) followed by amplifiers, filters, mixers, cables, antennas and radio channels. Instruments are connected anywhere: a <b>Scope</b> shows the spectrum with markers, channel power and ACLR; a <b>Network Analyzer</b> sweeps S-parameters; a <b>cascade table</b> gives gain, noise figure and intercept points stage by stage.</p>
<figure>''' + img('ui_transmitter_aclr.png', 'Main window') + '''<figcaption>The main window: ribbon with block symbols, schematic sheet with title block, spectrum analyzer with channel power and ACLR table.</figcaption></figure>
<h2>Five-minute tour</h2>
<ol>
<li>Start the program: it opens the example <i>LTE transmitter linearity</i>. Press <kbd>F5</kbd> (Run). The spectrum of three points in the chain appears.</li>
<li>Open the <b>Channel / ACLR</b> tab: the power in the wanted channel and in the two neighbours, and the ACLR in dB.</li>
<li>Click the amplifier, and in <b>Properties</b> lower <i>OIP3</i> by 6 dB. Press <kbd>F5</kbd> again: the spectral skirts grow and ACLR drops. You have just seen nonlinearity.</li>
<li>Click <b>Examples</b> on the toolbar and open another project (for instance the 5G n78 receiver) and look at the <b>Cascade</b> tab.</li>
<li>Press <kbd>Ctrl</kbd>+<kbd>P</kbd> to print the schematics to a PDF.</li>
</ol>
<h2>Learning path</h2>
<p>The chapters build on each other. Each ends with <i>Try it</i> boxes that use the examples shipped with the program.</p>
''' + table(['Chapter', 'You will learn', 'Example'], [
 ['<a href="01-getting-started.html">1. Getting started</a>', 'The interface, wiring, saving, printing', '01'],
 ['<a href="02-units-and-conventions.html">2. Units</a>', 'dB, dBm, dBc, noise density, how power is handled', '-'],
 ['<a href="03-signals-and-spectrum.html">3. Signals and spectrum</a>', 'Sampling, I/Q, complex baseband, FFT, resolution bandwidth', '01'],
 ['<a href="04-modulation-ofdm.html">4. Modulation and OFDM</a>', 'OFDM, QAM, PAPR, channel power, ACLR, EVM', '01, 04, 05'],
 ['<a href="05-amplifiers-nonlinearity.html">5. Amplifiers</a>', 'Gain, P1dB, IP3, IM3, back-off, CSO/CTB', '01, 04, 07, 12'],
 ['<a href="06-noise.html">6. Noise</a>', 'Thermal noise, noise figure, Friis, sensitivity', '02, 03, 06'],
 ['<a href="07-filters-and-passives.html">7. Filters and passives</a>', 'Filters, splitters, couplers, cables, isolators', '07, 08'],
 ['<a href="08-frequency-conversion.html">8. Frequency conversion</a>', 'Mixers, image frequency, superheterodyne and zero-IF receivers', '02, 04, 08, 09, 11, 12'],
 ['<a href="09-antennas-propagation.html">9. Antennas and propagation</a>', 'Friis, path loss models, link budgets', '03, 05, 06, 11'],
 ['<a href="10-s-parameters.html">10. S-parameters</a>', 'Return loss, VSWR, Smith chart, Touchstone files', '02, 07'],
 ['<a href="11-examples.html">11. Examples</a>', 'Guided experiments with questions', 'all'],
])
    body += '''<h2>How to read the numbers</h2>
<p>Everything is in <b>dBm</b> (power) and <b>dB</b> (ratios) unless stated. Spectrum plots show <b>power per FFT bin</b> (see the RBW under the plot), not per hertz; the Channel / ACLR table integrates over the channel bandwidth. Chapter 2 explains the conventions.</p>
''' + warn('This is a <b>behavioural</b> simulator. It teaches and predicts system-level effects (levels, noise, distortion, selectivity) quickly. It is not a circuit-level simulator and does not replace measurements or full protocol-compliant link simulation. Chapter 13 lists the assumptions.', 'What it is not')
    return lead, body

def getting_started():
    lead = 'A guided tour of the window, and how to build, run, save and print your first system.'
    body = '''
<h2>The window</h2>
<figure>''' + img('ui_5g_receiver_cascade.png', 'Receiver example') + '''<figcaption>The 5G receiver example after pressing Run, with the Cascade tab open.</figcaption></figure>
''' + table(['Area', 'What it is'], [
 ['<b>Ribbon</b> (top)', 'Tabs <i>Sources &amp; Gain</i>, <i>Passive</i>, <i>Radio</i>, <i>Instruments</i> with the block symbols. Click a symbol to place the block in the middle of the view. Hover for a description.'],
 ['<b>Project tree</b> (left)', 'A project contains several <i>cells</i>, each with its own schematic sheet, in two groups: <i>System level</i> and <i>Custom blocks</i>. A <b>system-level</b> cell is a block diagram of matched blocks; a custom block is a <b>circuit-level</b> cell, a circuit of components that gives S-parameters. Click a cell to open it, expand it to see its blocks, click a block to select it. <i>+ System cell</i> and <i>+ Circuit cell</i> add one; right-click a cell to rename, duplicate or delete it, or to edit its title block.'],
 ['<b>Schematic sheet</b>', 'An engineering drawing: double border with zone references (1, 2, 3 &hellip; and A, B, C &hellip;), a 5 mm dot grid (20 px) with a cross every 25 mm, and a <b>title block</b> at the bottom right (title, company, author, date, revision, sheet number, comment). Double-click the title block or press <kbd>F4</kbd> to edit it.'],
 ['<b>Properties</b> (right)', 'Edits the selected block: name, parameters, and the S-parameter source (built-in model or Touchstone file).'],
 ['<b>Cascade</b> and <b>Log</b> (bottom)', 'The gain / noise figure budget and the messages of the last run. Drag the edge to resize, or hide them (and the properties) in the <i>View</i> menu to give the schematic more room.'],
 ['<b>Display windows</b> (separate)', 'The instruments, each in a window of its own that can be moved, resized or put on a second monitor. <i>Spectrum 1, 2 &hellip;</i> show scope traces with a channel / ACLR table; <i>Network 1, 2 &hellip;</i> show S-parameters (magnitude, phase, Smith chart). Pressing Run opens the ones that have something to show; the <i>Displays</i> menu opens, closes and adds them.'],
])
    body += '''<h2>Building your first system</h2>
<ol>
<li><b>New project</b> (<kbd>Ctrl</kbd>+<kbd>N</kbd>). An empty cell appears.</li>
<li>Click <b>Source</b> in the ribbon, then <b>Amplifier</b>, then <b>Filter</b>. Drag the blocks to arrange them; they snap to the grid.</li>
<li><b>Wire</b> them: drag from the green <i>output</i> port of one block to the blue <i>input</i> port of the next &mdash; or the other way round, from an input to an output; the wire always joins one output and one input.</li>
<li>Click <b>Scope</b> in the ribbon and wire its input to the amplifier output. A scope is transparent: it only looks. An output can feed any number of scopes. In its properties, <i>Display (window)</i> selects the spectrum display where its trace appears (<i>Spectrum 1</i> by default).</li>
<li>Select the source and set <i>Waveform</i> to <i>LTE 20 MHz</i>, <i>Channel power</i> to &minus;10 dBm.</li>
<li>Select the scope and set <i>Channel / ACLR</i> to <i>LTE 20 MHz</i>.</li>
<li>Press <kbd>F5</kbd>. Read the spectrum and the table.</li>
<li>Save with <kbd>Ctrl</kbd>+<kbd>S</kbd> (<code>.rfproj</code> file).</li>
</ol>
<h3>Wiring rules</h3>
<ul><li>An <b>output</b> may drive several inputs (a lossless junction). An <b>input</b> accepts exactly one wire. Outputs are green and inputs are blue.</li>
<li>The two ports of a <b>Network Analyzer</b>, a <b>Noise Figure Analyzer</b> or an <b>Intercept Point Meter</b> are purple and numbered: each of them can be wired to an input or to an output, with one wire. See <a href="10-s-parameters.html">S-parameters and the VNA</a> and <a href="06-noise.html">Noise and sensitivity</a>.</li>
<li>Blocks with several ports (splitter, combiner, coupler, diplexer) show port numbers. Changing the number of splitter outputs adds or removes ports; wires on removed ports disappear.</li>
<li>Delete: select blocks or wires and press <kbd>Delete</kbd> while the schematic has the focus.</li>
<li>Undo and redo: <kbd>Ctrl</kbd>+<kbd>Z</kbd> and <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd>, or the <b>Edit</b> menu. They cover everything in the schematics: blocks, wires, parameters, positions, graphs, text blocks, images, title blocks, and cells that are added or deleted. Traces, scales and markers of the displays are not part of it. To undo a parameter, click the schematic first: in a text field the keys belong to the field.</li>
<li>Copy, cut and paste: <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> and <kbd>Ctrl</kbd>+<kbd>V</kbd> act on the selected blocks with the wires between them, and on graphs, text blocks and images. Paste in the same cell or in another one of the same type, also in a second RF-Forge window. Drag with the mouse on the empty sheet to select several blocks; <kbd>Ctrl</kbd>+<kbd>A</kbd> selects all.</li></ul>
<h2>Circuit-level cells</h2>
<p>Use a circuit-level cell for a filter, a matching network or an amplifier stage that you want to describe with components. A new one contains two <b>Ports</b>, an <b>S-Parameter Sweep</b> and the <b>Nonlinear Parameters</b> of the cell.</p>
<ol>
<li>Click <b>+ Circuit cell</b> in the project tree. The ribbon now shows components: R, L, C, transformer, transmission line, stub, coupled lines, controlled source, S-parameter file, port and ground. The sweep and the nonlinear parameters are on the page <i>Analysis</i>.</li>
<li>Click components to place them, press <kbd>R</kbd> to rotate, and drag from pin to pin to wire them. Pins have no direction and accept any number of wires; a wire can also end on another wire. A hollow red pin is not connected.</li>
<li>Set the frequency range in the sweep block and press <kbd>F6</kbd>: the S-parameters appear in its network display. There is no spectrum at this level.</li>
<li>To use the circuit in a system, open a system-level cell, right-click the circuit in the tree and choose <i>Place in the open system cell</i> (or add a <b>Circuit Cell</b> block from the ribbon and select the cell in its properties). Double-click the block to open its circuit.</li>
</ol>
<p>S-parameters are linear, so OIP3, OIP2, OP1dB and the noise figure of the circuit cannot come from them. Enter them in the <b>Nonlinear Parameters</b> block: they are used when the cell is part of a system. Leave it <i>Linear</i> for passive circuits; their noise figure is then computed from their losses.</p>
<h2>Instruments</h2>
<ul>
<li><b>Run spectrum</b> (<kbd>F5</kbd>) simulates the signal through the cell. <b>Run network analysis</b> (<kbd>F6</kbd>) sweeps the S-parameters of every Network Analyzer and the noise figure of every Noise Figure Analyzer, and measures with every Intercept Point Meter.</li>
<li><b>Channel / ACLR set-up.</b> A scope measures the channel at a position that is either an <i>offset from the window centre</i> or an <i>absolute frequency</i> (property <i>Channel position is</i>). Use the absolute frequency after a mixer or a combiner, where the window centre is not where you expect the signal.</li>
<li><b>Parameter sweep</b> (<i>Simulation</i> menu, <kbd>F7</kbd>) plots a result against one parameter of a block. Choose the block, the parameter, its range and the number of points, and press <i>Run sweep</i>. Every point is a complete simulation. <i>Show</i> selects the result, for every scope of the cell: total power, channel power, ACLR, EVM, or the gain, noise figure and OIP3 of the Cascade table. The schematic is not changed, and the set-up is saved with the cell.</li>
<li><b>Auto re-run</b> (toolbar and <i>Simulation</i> menu, on by default): the <i>last analysis you ran</i> in the cell (spectrum or S-parameters) is repeated automatically about 0.3 s after any change: a parameter, a wire, a new or deleted block. Changes that only affect presentation (block names, display choice, show/hide, channel measurement set-up) just redraw. Switch it off for very heavy simulations and press F5/F6 yourself.</li>
<li><b>Several displays.</b> The <i>Display</i> property of a scope, network analyzer or noise figure analyzer selects the window where its trace appears by default, which separates signals that do not belong on one axis (for example RF at 3500 MHz and IF at 500 MHz). <i>Displays &#9656; New spectrum display</i> and <i>New network display</i> add empty windows.</li>
<li><b>Traces.</b> Every display lists all the scopes (or S-parameters) of the cell in its <i>Traces</i> tab. Tick the ones to draw; the same trace can be in several displays, for example once at full span and once zoomed in.</li>
<li><b>Scale.</b> The row above each plot sets the scale of that display only. <i>Auto Y</i> follows the data; type a <i>Top</i> level to fix the axis, and a <i>Range</i> for the vertical span. <i>Start</i> and <i>Stop</i> set the frequency range, <i>Full span</i> shows everything. Magnitude and phase of a network display keep separate vertical scales.</li>
<li><b>Graphs on the sheet.</b> <i>Spectrum Graph</i>, <i>Network Graph</i>, <i>Noise Graph</i> and <i>Intercept Graph</i> in the ribbon (page <i>Instruments</i>, or <i>Analysis</i> in a circuit-level cell), or <i>Place in schematic</i> in a display window, put a graph on the schematic. Drag it to move it, drag its bottom right corner to resize it, and press <kbd>Delete</kbd> to remove it. It is a live picture of a display, with its traces, scale and marker values: double-click it to open the display and change them, or right-click it to show another display. To change its name, double-click the name above the plot, or right-click the graph and choose <i>Rename graph</i>; an empty name restores that of the display. Run does not open the window of a display that is on the sheet. Graphs are printed with the schematic in the PDF.</li>
<li><b>Text blocks.</b> <i>Text Block</i> in the ribbon (group <i>Notes</i>, next to the graphs), or a right-click on the empty sheet, opens a small markdown editor with a live preview. It understands headings (<code># Title</code>), <code>**bold**</code>, <code>*italic*</code>, <code>`code`</code>, lists, check boxes (<code>- [ ]</code>), tables and quotes; the buttons above the text write the marks for you. <kbd>Ctrl</kbd>+<kbd>Enter</kbd> accepts the text. Double-click a block to edit it. Drag its bottom right corner to change the width; the height follows from the text. HTML and pictures inside the text are not supported.</li>
<li><b>Images.</b> Copy an image, for example a screenshot, a figure from a data sheet or an image file in the file manager, click the schematic and press <kbd>Ctrl</kbd>+<kbd>V</kbd>: it appears at the mouse pointer. <i>Paste Image</i> in the ribbon does the same in the middle of the view. The corner resizes it and keeps its proportions. Images lie behind the blocks and wires. They are stored in the project file at full resolution, so large ones make the file larger.</li>
<li>Text blocks and images are saved with the cell, copied when you duplicate it, and printed with the schematic in the PDF. <kbd>Delete</kbd> removes the selected ones.</li>
<li>Traces, scale and markers of each display belong to the cell and are saved with the project.</li>
<li><b>Bandwidth</b> (toolbar) is the simulated bandwidth of the open schematic. <i>Automatic</i> gives each source a window just wide enough for its signal. With a value, for example 1000 MHz, all the sources that can meet share one window of that width, filled with thermal noise: you see the noise floor far from the carriers, the skirts of the filters, and the out-of-band noise that an ADC aliases. A wide window needs more memory and time (at most 16 million samples per signal), and the same FFT size gives a coarser resolution.</li>
<li><b>FFT size</b> (toolbar) sets the resolution bandwidth of all scopes: RBW = sample rate / FFT size.</li>
<li><b>Markers</b>: click the plot to place one, drag to move, type a frequency in the table, or use <i>Peak</i>, <i>Min</i>, <i>&#9664; Peak</i>, <i>Peak &#9654;</i>. The table also shows the band power between marker 1 and 2.</li>
<li><b>Zoom</b> a plot with the mouse wheel, double-click to reset. In the schematic use <kbd>Ctrl</kbd>+wheel, or <b>View</b> menu (<kbd>Ctrl</kbd>+<kbd>9</kbd> zoom to content, <kbd>Ctrl</kbd>+<kbd>0</kbd> whole sheet).</li>
</ul>
<figure>''' + img('ui_sweep.png', 'Parameter sweep') + '''<figcaption>Parameter sweep of example 01: EVM versus the power of the source. The power amplifier limits it above about &minus;8 dBm.</figcaption></figure>
<figure>''' + img('ui_repeater_displays.png', 'Display windows') + '''<figcaption>The multiband repeater example: five sources combined, with one of its three spectrum displays in front of the schematic.</figcaption></figure>
<h2>Projects, examples, printing</h2>
<ul>
<li><b>File &#9656; Save project</b> stores all cells (blocks, positions, parameters, wires, title blocks, text blocks, images), the display settings and the FFT size in one <code>.rfproj</code> JSON file. Old single-schematic <code>.rfsim</code> files still open. If there are unsaved changes, the program asks before it closes or opens another project.</li>
<li><b>Examples</b> on the toolbar (<kbd>Ctrl</kbd>+<kbd>E</kbd>, also in the Help menu) opens a window with the twelve shipped examples, grouped by architecture. Every example has a page that explains it, with its schematics; click <i>Open project</i>, or a schematic, to load it in the main window. The window stays open, so you can read the explanation while you work. <a href="11-examples.html">Chapter 11</a> has the same text.</li>
<li><b>File &#9656; Export PDF</b> (<kbd>Ctrl</kbd>+<kbd>P</kbd>) prints the schematic sheets: one page per cell, in the paper size of its sheet, with its title block, graphs, text blocks and images. If a graph has no results yet, its cell is simulated first.</li>
</ul>
<figure>''' + img('pdf_sheet.png', 'A printed schematic sheet') + '''<figcaption>A page of the PDF: the sheet with grid, zone references and title block.</figcaption></figure>
''' + callout('key', 'Command line', 'The program can also print the sheets without opening a window: <pre>RF-Forge --export-pdf schematics.pdf project.rfproj</pre> (use <code>QT_QPA_PLATFORM=offscreen</code> on a machine without a display). Useful for documenting design variants automatically.') + '''
<h2>In the web browser</h2>
<p>RF-Forge also runs at <a href="https://andresmmera.github.io/RF-Forge/">andresmmera.github.io/RF-Forge</a>, in a recent Chrome, Edge or Firefox. It is the same program and it runs on your computer: no project or file is sent anywhere. The differences:</p>
<ul>
<li><b>Save</b> and <b>Export PDF</b> download a file, and <b>Open</b> asks for one. Nothing stays in the browser, so save before you close the page; it warns you about unsaved changes.</li>
<li>S-parameter and IQ files are copies that last until you close the page. Choose them again when you open a project that uses them.</li>
<li>Simulations are slower, the page does not respond while they run, and they can use at most 4 GB of memory.</li>
</ul>
<h2>Keyboard shortcuts</h2>
''' + table(['Key', 'Action'], [
 ['F5', 'Run spectrum (time domain)'], ['F6', 'Run network analysis (S-parameters, noise figure, intercept points)'], ['F7', 'Parameter sweep'], ['F1', 'Open this documentation'], ['F2', 'Rename cell'], ['F4', 'Sheet properties (title block)'],
 ['Ctrl+N / O / S', 'New / open / save project'], ['Ctrl+P', 'Print the sheets to a PDF'], ['Ctrl+9 / Ctrl+0', 'Zoom to content / whole sheet'], ['Delete', 'Delete the selection in the schematic'], ['Ctrl+Z / Ctrl+Shift+Z', 'Undo / redo'], ['Ctrl+X / C / V', 'Cut / copy / paste blocks; paste an image'], ['Ctrl+A', 'Select all'], ['R', 'Rotate the selected components (circuit-level cells)']])
    return lead, body

def units():
    lead = 'Decibels turn multiplication into addition, which is why every RF budget is written in dB. This chapter fixes the vocabulary used everywhere else.'
    body = '''
<h2>Decibels</h2>
<p>A <b>decibel</b> expresses a ratio on a logarithmic scale. For powers:</p>
''' + eq('G<sub>dB</sub> = 10 log<sub>10</sub>(P<sub>out</sub> / P<sub>in</sub>)') + '''
<p>For voltages or amplitudes (same impedance) the factor is 20 because power goes with the square of the voltage:</p>
''' + eq('G<sub>dB</sub> = 20 log<sub>10</sub>(V<sub>out</sub> / V<sub>in</sub>)') + table(['Ratio (power)', 'dB', 'Ratio (amplitude)'], [
 ['&times;1', '0', '&times;1'], ['&times;2', '+3.01', '&times;1.41'], ['&times;4', '+6.02', '&times;2'], ['&times;10', '+10', '&times;3.16'],
 ['&times;100', '+20', '&times;10'], ['&times;1000', '+30', '&times;31.6'], ['&times;0.5', '&minus;3.01', '&times;0.71'], ['&times;0.1', '&minus;10', '&times;0.316']], numeric=(1,)) + key('Memorize three numbers: <b>3 dB = double the power</b>, <b>10 dB = ten times</b>, <b>6 dB = double the amplitude</b>. Everything else follows by adding.')
    body += '''
<h2>Absolute levels</h2>
<ul><li><b>dBm</b>: power relative to 1 mW. 0 dBm = 1 mW, +30 dBm = 1 W, &minus;30 dBm = 1 &micro;W.</li>
<li><b>dBW</b>: relative to 1 W (dBm &minus; 30).</li>
<li><b>dBc</b>: relative to the carrier (or the wanted signal). Spurious levels and ACLR are quoted this way.</li>
<li><b>dBm/Hz</b>: a power spectral density. Thermal noise at room temperature is <b>&minus;174 dBm/Hz</b>.</li>
<li><b>dBi</b>: antenna gain relative to an isotropic radiator.</li></ul>
<div class="calc" id="c1"><b>Converter</b><br>
<label>Power (dBm)</label><input id="c1a" value="20" oninput="c1()"> &rarr; <span class="out" id="c1b"></span><br>
<label>Bandwidth (MHz)</label><input id="c1c" value="98.28" oninput="c1()"> &rarr; noise floor kT0&middot;B: <span class="out" id="c1d"></span></div>
<script>function c1(){var p=parseFloat(document.getElementById('c1a').value);var w=Math.pow(10,p/10)*1e-3;
document.getElementById('c1b').textContent=(w>=1?w.toFixed(3)+' W':(w>=1e-3?(w*1e3).toFixed(3)+' mW':(w*1e6>=1?(w*1e6).toFixed(3)+' \\u00b5W':(w*1e9).toFixed(3)+' nW')))+' = '+(p-30).toFixed(1)+' dBW';
var b=parseFloat(document.getElementById('c1c').value)*1e6;document.getElementById('c1d').textContent=(-174+10*Math.log10(b)).toFixed(2)+' dBm';}c1();</script>
<h2>Adding levels</h2>
<p>A budget is a column of additions: <i>received level = transmit level + gains &minus; losses</i>. For example &minus;10 dBm in, +20 dB amplifier, &minus;1 dB filter: &minus;10 + 20 &minus; 1 = +9 dBm. You may add a <i>dB</i> to a <i>dBm</i> (result in dBm) but never two dBm values; to add powers, convert to watts, add, convert back (two equal &minus;10 dBm signals give &minus;7 dBm).</p>
<h2>How the program handles power</h2>
<ul>
<li>A signal is a sequence of complex samples <i>x[n]</i> scaled so that <b>|x|&sup2; is power in watts</b>. The average power is mean(|x|&sup2;). Blocks scale amplitudes by 10<sup>(dB/20)</sup>.</li>
<li>Frequencies are in hertz internally and MHz in the dialogs.</li>
<li>Impedance never appears: only power ratios matter, and the 50&nbsp;&Omega; reference of S-parameters cancels.</li>
<li>The <b>spectrum plot</b> shows power <i>per bin</i> (dBm in one resolution bandwidth). The sum of all bins equals the total power. A 3-bin Hann main lobe means a single tone is spread over 3 bins, so one bin shows about 1.8 dB less than the tone power; use the band power between two markers or the channel measurement for accurate totals.</li>
<li>The <b>Channel / ACLR</b> table integrates the power over a bandwidth, so it is independent of the FFT size.</li>
</ul>
''' + tryit('Open the 5G receiver example and press F5. The scope after the antenna reads &minus;70 dBm of channel power, equal to the Source setting. Change the Source power to &minus;60 dBm: the channel power in every row moves by exactly 10 dB. The adjacent-channel power at the antenna scope hardly moves (it stays near &minus;94 dBm), so the &laquo;ACLR&raquo; there rises from 24 dB to 33.5 dB. Why? (Hint: with thermal noise on, what is in the adjacent channel at the antenna? Chapter 6.)')
    return lead, body

def signals():
    lead = 'How a radio signal is represented in the computer, and how a spectrum analyzer (real or simulated) turns it into a picture.'
    t = [x/10 for x in range(-30, 31)]
    body = '''
<h2>From RF waveform to samples</h2>
<p>A real RF signal at 3.5&nbsp;GHz oscillates 3.5 billion times per second, but the <i>information</i> lives in a band of 100&nbsp;MHz around it. Sampling the RF waveform would need more than 7&nbsp;GS/s (Nyquist: at least twice the highest frequency). The trick used by almost all system simulators is to represent the signal by its <b>complex envelope</b>:</p>
''' + eq('s(t) = &radic;2 &middot; Re{ x(t) &middot; e<sup>j2&pi;f<sub>c</sub>t</sup> }') + '''
<p><i>x(t) = I(t) + jQ(t)</i> is the <b>complex baseband</b> signal: <i>I</i> (in-phase) and <i>Q</i> (quadrature) are two real signals. Its frequencies are measured from the carrier <i>f<sub>c</sub></i>, so a 100&nbsp;MHz wide signal needs only a bit more than 100&nbsp;MS/s <i>complex</i> samples. In this program every signal has a <b>sample rate</b> (the simulated bandwidth) and a <b>centre frequency</b> (the RF frequency of baseband zero).</p>
''' + key('The simulated window is <i>fs</i> wide, centred on <i>f<sub>c</sub></i>. Anything outside it does not exist. That is why you choose a sample rate several times the signal bandwidth (the OFDM source has an <i>Oversampling</i> setting): the room next to the signal is where distortion skirts and noise show up.') + '''
<h3>Two representations</h3>
''' + table(['', 'Complex baseband (default)', 'Real passband'], [
 ['Samples', 'Complex, around a centre frequency', 'Real RF waveform, centre = 0'],
 ['Sample rate', '&ge; signal bandwidth (times oversampling)', '&gt; 2 &times; highest frequency'],
 ['Spectrum shown', 'Centre &plusmn; fs/2', '0 &hellip; fs/2 (negative half folded in)'],
 ['Even-order products (IM2, CSO), mixer sum products', 'Only the part around DC; sum products are outside the window', '<b>Exact</b>, all products inside 0&hellip;fs/2'],
 ['Cost', 'Cheap', 'Needs fs of several GS/s for GHz carriers'],
 ['Use for', 'LTE/5G/Wi-Fi, links, receivers', 'CATV, wideband (octave) systems, mixer spurs'],
]) + '''
<p>The multitone source has a <i>Signal representation</i> parameter: <i>Complex baseband</i> or <i>Real passband (wideband)</i>. Amplifiers and mixers detect the representation and switch their model (chapter 5, chapter 8).</p>
<h2>The spectrum analyzer</h2>
<p>A scope computes the spectrum with the <b>FFT</b>. A block of <i>N</i> samples gives <i>N</i> frequency bins spaced by</p>
''' + eq('RBW = f<sub>s</sub> / N') + '''
<p>This is the <b>resolution bandwidth</b>: two tones closer than about one RBW cannot be separated, and the noise floor you see is the noise in one RBW. A bigger FFT gives a finer RBW and a lower noise floor, but a slower update. Because a block is cut out of a longer signal, the program multiplies it with a <b>Hann window</b> (to avoid leakage of strong signals over the whole spectrum) and averages overlapping blocks (<i>Welch method</i>), which smooths the trace of noise-like signals.</p>
<h3>Why a window?</h3>
<p>An FFT assumes the block repeats forever. If a tone does not fit an integer number of periods into the block, the jump at the edge spreads its energy over all bins (<i>spectral leakage</i>). The Hann window fades the signal in and out, so leakage falls rapidly (the first side lobe is &minus;31 dB, then it decays by 18&nbsp;dB per octave). The price: the main lobe is three bins wide.</p>
<h2>Aliasing</h2>
<p>Everything above half the sample rate folds back into the window. Nonlinear blocks create new frequencies (harmonics, intermodulation): if the window is too narrow they alias onto the signal and are mistaken for in-band distortion. Always simulate with enough room around the signal.</p>
''' + tryit('Open example 01, select the <i>Source</i> block and change <i>Oversampling</i> from 4 to 1. The window shrinks from &plusmn;61 MHz to &plusmn;15 MHz around 2140 MHz: the PA output has no room for its skirts, and the plot looks very different. Set it back to 4.') + tryit('Change the <i>FFT size</i> in the toolbar from 8192 to 65536. The RBW drops from 15 kHz to 1.9 kHz and the noise-like trace of the signal moves down by 9 dB (per-bin power), but the <i>channel power</i> in the Channel / ACLR table stays the same.')
    return lead, body

def modulation():
    lead = 'Modern wireless standards use OFDM. Understanding its shape explains why amplifiers must be linear, and how ACLR is measured.'
    n = list(range(0, 41)); 
    # sinc^2 subcarriers
    def sinc2(x): return 1.0 if x == 0 else (math.sin(math.pi*x)/(math.pi*x))**2
    xs = [i/20 for i in range(-120, 121)]
    ser = []
    for k in range(-2, 3):
        ser.append(dict(x=xs, y=[sinc2(x - k) for x in xs], label='subcarrier %+d' % k if k in (-2, 0, 2) else '', color=COLORS[(k+2) % 6]))
    fig = svg_plot(ser, 'frequency (in subcarrier spacings)', 'amplitude spectrum (power)', ylim=(-0.05, 1.05), width=640, height=300, vlines=[-2,-1,0,1,2])
    body = '''
<h2>OFDM in one page</h2>
<p><b>Orthogonal Frequency Division Multiplexing</b> splits a fast data stream into many slow ones, each on its own <i>subcarrier</i>. Subcarriers are spaced by &Delta;f = 1/T<sub>u</sub>, where <i>T<sub>u</sub></i> is the useful symbol duration. With this spacing each subcarrier's spectrum (a sinc) is zero at the centre of all the others: they overlap but do not interfere (<i>orthogonality</i>).</p>
''' + figure(fig, 'Five subcarriers: each peak sits on the zeros of its neighbours.') + '''
<p>A transmitter builds a symbol with an <b>inverse FFT</b>: the data (complex QAM points) are placed on the subcarriers, the IFFT turns them into <i>N</i> time samples, and a <b>cyclic prefix</b> (CP, a copy of the symbol end) is put in front. The CP absorbs multipath echoes shorter than its length, so the receiver can decode with a simple FFT.</p>
<h3>QAM</h3>
<p>Each subcarrier carries a point of a <b>QAM</b> constellation: QPSK (2 bits), 16-QAM (4), 64-QAM (6), 256-QAM (8). Denser constellations need a higher signal-to-noise ratio and a more linear transmitter (error vector magnitude, EVM). In the program the Source block lets you choose the order; the data are random, which is what matters for spectrum and distortion.</p>
<h3>Peak-to-average power ratio</h3>
<p>The sum of many independent subcarriers behaves like Gaussian noise: its instantaneous power follows a Rayleigh envelope, with peaks <b>8&ndash;12 dB</b> above the average (PAPR). An amplifier must stay linear at these peaks or it clips them, creating intermodulation products that spill into neighbouring channels. This is the root of the <i>back-off</i> rule: operate the PA several dB below its compression point.</p>
<h2>Numerologies in the program</h2>
''' + table(['Waveform (Source preset)', 'Subcarrier spacing', 'Used subcarriers', 'Occupied bandwidth', 'CP'], [
 ['LTE 5 / 10 / 20 MHz', '15 kHz', '300 / 600 / 1200', '4.5 / 9 / 18 MHz', '7% (normal)'],
 ['NR 20 MHz', '15 kHz', '1272', '19.08 MHz', '7%'], ['NR 50 MHz', '30 kHz', '1596', '47.88 MHz', '7%'], ['NR 100 MHz', '30 kHz', '3276', '98.28 MHz', '7%'],
 ['NR 400 MHz (FR2)', '120 kHz', '3168', '380.16 MHz', '7%'],
 ['Wi-Fi 20 MHz (11a/g/n)', '312.5 kHz', '52', '16.25 MHz', '25%'], ['Wi-Fi 80 MHz (11ac)', '312.5 kHz', '242', '75.6 MHz', '25%'],
 ['Wi-Fi 6 80 / 160 MHz (11ax)', '78.125 kHz', '980 / 1960', '76.6 / 153.1 MHz', '6.25%']], numeric=()) + '''
<p>The occupied bandwidth is the number of used subcarriers times the spacing; the channel bandwidth (5, 10, 20, 100 MHz) is slightly larger, leaving a guard band.</p>
''' + warn('The built-in source reproduces the <b>spectral occupancy, subcarrier spacing, QAM statistics, cyclic prefix and PAPR</b> of these standards. It has no reference signals, no transmit windowing / filtering and no frame structure. It is the right stimulus for linearity, noise and ACLR studies. For protocol-exact signals, capture IQ (srsRAN, OpenAirInterface, an SDR) and use the <i>IQ file</i> source.') + '''
<h2>Channel power and ACLR</h2>
<p><b>Channel power</b> is the power integrated over the channel bandwidth. <b>ACLR</b> (adjacent channel leakage ratio) compares it with the power that leaks into a neighbouring channel:</p>
''' + eq('ACLR = P<sub>channel</sub> / P<sub>adjacent</sub>   [dB: P<sub>ch</sub>(dBm) &minus; P<sub>adj</sub>(dBm)]') + '''
<p>The leakage comes from the transmitter's nonlinearity (intermodulation of the many subcarriers) and from phase noise. Standards set minimum ACLR: for example about 45&nbsp;dB for 5G NR base stations (3GPP TS 38.104) and 30&ndash;33&nbsp;dB for LTE user equipment. A scope with a <i>Channel / ACLR</i> setting integrates the wanted channel and the adjacent channels (1&ndash;3 per side) and shades them in the plot.</p>
<h2>EVM and the constellation</h2>
<p>ACLR tells what a transmitter does to its neighbours. The <b>error vector magnitude</b> (EVM) tells how well the signal itself can be received. The receiver recovers the QAM points and measures how far each one is from where it was sent:</p>
''' + eq('EVM = &radic;( mean |received &minus; sent|&sup2; / mean |sent|&sup2; )') + '''
<p>It joins everything that disturbs the signal in one number: noise, distortion, I/Q imbalance, phase noise, interference. If these are independent, their powers add. With noise alone, EVM in dB is the negative of the SNR: 20 dB of SNR give &minus;20 dB, or 10 %. The denser the constellation, the smaller the error it stands. 3GPP allows a base station 17.5 % with QPSK, 12.5 % with 16-QAM, 8 % with 64-QAM and 3.5 % with 256-QAM.</p>
<p><b>In the program:</b> in the properties of a scope, choose the waveform of the source in <i>Channel / ACLR</i>, check the channel position, and set <i>EVM and constellation</i> to On. After <kbd>F5</kbd> the value is in the <i>Channel / ACLR</i> table and in the Log. Switch the display of the scope from <i>Spectrum</i> to <i>Constellation</i> to see the points; a graph on the sheet follows it. To see both at once, show the trace in two displays.</p>
<ul><li>The program knows the data of its OFDM sources and compares with them. If several sources before the scope have this waveform, it reports the one that it recognizes best: with a strong interferer in the channel that is the interferer. IQ files have no reference, so they have no EVM.</li>
<li>Like a real receiver, it corrects the gain and phase of each subcarrier and the common phase of each symbol. The slope of a filter or a delay is therefore no error.</li></ul>
''' + tryit('Open example 04 (5G transmitter). The PA is driven into compression. Read the ACLR at <i>Scope: PA out</i> and at <i>Scope: antenna</i>. Now reduce the <i>Driver</i> gain by 6 dB and press F5 again. The channel power at the PA output falls from +16.1 to +10.4 dBm (you gave up 5.7 dB) and ACLR rises from about 35.5 dB to about 42 dB. Reduce it by another 4 dB: ACLR hardly improves any more (43 dB). Why? Because the <i>generated signal itself</i> only has about 41&ndash;42 dB ACLR (the OFDM source has no transmit windowing): a transmitter cannot be cleaner than its input. Real 5G transmitters add filtering or windowing to reach the 45 dB of the standard.')
    return lead, body

def amplifiers():
    lead = 'Real amplifiers are linear only for small signals. Gain compression and intermodulation are the central trade-off of transmitter design.'
    pin = [x/2 for x in range(-80, 31)]
    comp = svg_plot([dict(x=pin, y=[p+20 for p in pin], label='ideal (gain 20 dB)', color='#888', dash=True),
                     dict(x=pin, y=[amp_pout_dbm(p) for p in pin], label='real amplifier', color='#1f77b4')],
                    'input power (dBm)', 'output power (dBm)', xlim=(-40, 15), ylim=(-20, 35), marks=[(-1, 19, 'P1dB: 1 dB below ideal')])
    p3 = [x/2 for x in range(-120, 41)]
    ip3 = svg_plot([dict(x=p3, y=[p+20 for p in p3], label='fundamental (slope 1)', color='#1f77b4'),
                    dict(x=p3, y=[3*(p+20) - 62 for p in p3], label='third-order product (slope 3)', color='#d62728')],
                   'input power per tone (dBm)', 'output power (dBm)', xlim=(-50, 20), ylim=(-100, 40), marks=[(11, 31, 'IIP3 = 11 dBm, OIP3 = 31 dBm')], vlines=[11])
    body = '''
<h2>Gain and compression</h2>
<p>An ideal amplifier multiplies the signal: P<sub>out</sub> = G &middot; P<sub>in</sub>. A real one saturates: at high input the output stops growing. The <b>1 dB compression point (P1dB)</b> is the output power at which the gain has dropped by 1 dB below its small-signal value. Datasheets quote it at the output (<b>OP1dB</b>) or input (<b>IP1dB</b> = OP1dB &minus; G + 1).</p>
''' + figure(comp, 'Output power versus input power of a 20 dB amplifier with OP1dB = 20 dBm (the program\'s model).') + '''
<h2>Intermodulation and the intercept point</h2>
<p>Send <i>two</i> tones f<sub>1</sub>, f<sub>2</sub> into a nonlinear device. A cubic term creates new products at <b>2f<sub>1</sub>&minus;f<sub>2</sub></b> and <b>2f<sub>2</sub>&minus;f<sub>1</sub></b>, right next to the wanted tones where no filter can remove them. Their power grows <b>3 dB per 1 dB</b> of input, three times as fast (in dB) as the wanted tones (slope 1). Extrapolate both lines: they would cross at the <b>third-order intercept point (IP3)</b>.</p>
''' + figure(ip3, 'The classic IP3 picture: the lines cross at IIP3 (input referred) and OIP3 (output referred). The crossing is never reached: the amplifier compresses first.') + eq('P<sub>IM3</sub>(dBm) = 3&middot;P<sub>out,tone</sub> &minus; 2&middot;OIP3') + '''
<p>From this you can predict distortion from two numbers. With P<sub>out,tone</sub> = &minus;20 dBm and OIP3 = +30 dBm, IM3 = &minus;60 &minus; 60 = &minus;120 dBm, 100 dB below the tones. (The unit test of the program verifies exactly this number.) A useful rule: <b>P1dB &asymp; IP3 &minus; 9.6 dB</b> for a purely cubic nonlinearity; real amplifiers have OIP3 &minus; OP1dB between 8 and 15 dB, and the program warns outside 6&ndash;16 dB.</p>
<h2>Measuring the intercept points</h2>
<p>The <b>Intercept Point Meter</b> (ribbon page <i>Instruments</i>) does the measurement of the laboratory: it sends two tones into a device and reads the tones and their products at the output. Wire one of its purple ports to the input of the device and the other to its output, in either order, set the <b>input power per tone</b>, the centre frequency and the tone spacing, and press <kbd>F6</kbd>. The output intercept points appear on the block, and the <i>Intercept 1</i> window opens with the classic plot of output against input power. Dots are measurements; dashed lines extrapolate the values at the chosen input power with slopes of 1 dB per dB for the tone and <i>n</i> for the product of order <i>n</i>, and cross at the intercept points. <i>Place in schematic</i>, or <i>Intercept Graph</i> in the ribbon, puts the plot on the sheet. The second order is measured at the chosen input power only. The Log adds the gain, the input intercept points and the level and frequency of each product.</p>
<figure>''' + img('ui_intercept.png', 'Intercept display') + '''<figcaption>Example 01, cell 3: the amplifier alone. Close to compression the dots leave the dashed lines.</figcaption></figure>
<p>A product of order <i>n</i> grows <i>n</i> dB per dB of input. One measurement is therefore enough:</p>
''' + eq('OIP<sub>n</sub> = P<sub>out,tone</sub> + (P<sub>out,tone</sub> &minus; P<sub>IMn</sub>) / (n &minus; 1),   IIP<sub>n</sub> = OIP<sub>n</sub> &minus; G') + '''
<ul>
<li><b>OIP3, OIP5, OIP7</b> come from the products next to the tones: 2f<sub>2</sub>&minus;f<sub>1</sub>, 3f<sub>2</sub>&minus;2f<sub>1</sub>, 4f<sub>2</sub>&minus;3f<sub>1</sub> and their mirror images. They also work through mixers. <b>OIP2</b> comes from f<sub>1</sub>+f<sub>2</sub> and is not measured through a mixer. A filter in the device changes it, because that product lies at twice the frequency.</li>
<li>A dash means that there is no such product, or that it is more than 200 dB below the tones: one amplifier of this program makes no seventh order, for instance, but two in a row do, if the input power is high enough.</li>
<li><b>Choose the input power well below compression.</b> Near compression the higher orders add to the third-order product and the result is no longer an intercept point. The Log warns when OIP3 depends on the input power.</li>
<li>The third-order value of a chain agrees with &Sigma; OIP3 in the Cascade tab. The noise of the blocks is left out.</li>
</ul>
<h2>The model inside the program</h2>
<p>For complex-baseband signals each amplifier applies a <b>memoryless polynomial</b> to the complex envelope <i>x</i> (with <i>P</i> = |x|&sup2;):</p>
''' + eq('y = G &middot; x &middot; (1 + c<sub>3</sub>P + c<sub>5</sub>P&sup2;),   c<sub>3</sub> = &minus;1/IIP3') + '''
<p><i>c<sub>3</sub></i> is fixed by the IP3; <i>c<sub>5</sub></i> is solved so that the gain falls exactly 1 dB at P1dB; the output holds constant beyond the polynomial's peak (hard saturation). A modulated signal such as OFDM passes through this curve sample by sample: its peaks compress, and the resulting distortion spreads the spectrum. The model has <b>no memory and no AM/PM</b>: the output depends only on the instantaneous input amplitude.</p>
<h2>Back-off and ACLR</h2>
<p>A modulated signal with PAPR of 10 dB and average level <i>P<sub>avg</sub></i> reaches peaks of <i>P<sub>avg</sub></i> + 10 dB. The <b>back-off</b> is OP1dB &minus; <i>P<sub>avg</sub></i>. For third-order distortion, each dB of back-off improves ACLR by about <b>2 dB</b> (IM3 products fall 3 dB, the wanted signal 1 dB). The price is efficiency: a PA at 8 dB back-off draws far more DC power per watt of output. This trade-off drives digital pre-distortion and Doherty amplifiers.</p>
<h2>Even-order distortion: IP2, CSO and CTB</h2>
<p>A quadratic term creates products at f<sub>1</sub>&plusmn;f<sub>2</sub> and 2f<sub>1</sub>, 2f<sub>2</sub>. For a narrowband signal these are far away (near DC and 2f<sub>c</sub>) and filtered out, so IP2 hardly matters; in an <b>octave-wide</b> system such as cable TV they land <i>inside</i> the band. In the CATV world they are named <b>CSO</b> (composite second order) and <b>CTB</b> (composite triple beat): beats of many carriers add up in the empty or weakest channel.</p>
''' + callout('warn', 'Complex versus real passband', 'In complex-baseband mode only the part of the second-order product that falls around DC is generated (and only if 0 Hz is inside the window), and the sum products f<sub>1</sub>+f<sub>2</sub> are missing. For wideband systems use the <b>real passband</b> multitone source: the amplifier then applies <i>y = G(v + b<sub>2</sub>v&sup2; + b<sub>3</sub>v&sup3; + b<sub>5</sub>v<sup>5</sup>)</i> to the real waveform with b<sub>2</sub> = 1/&radic;(2&middot;IIP2), b<sub>3</sub> = (2/3)c<sub>3</sub>, b<sub>5</sub> = (2/5)c<sub>5</sub>, and every product inside 0&hellip;fs/2 appears with the right level.') + '''
<h2>Typical numbers</h2>
''' + table(['Device', 'Gain (dB)', 'NF (dB)', 'OP1dB (dBm)', 'OIP3 (dBm)'], [
 ['LNA, 3.5 GHz', '15&ndash;20', '0.7&ndash;1.5', '10&ndash;15', '22&ndash;30'], ['Driver amplifier', '15&ndash;25', '3&ndash;6', '15&ndash;25', '28&ndash;38'],
 ['Base-station PA (small cell)', '25&ndash;35', '4&ndash;6', '30&ndash;37', '45&ndash;55'], ['Wi-Fi front-end module PA', '25&ndash;30', '5&ndash;6', '20&ndash;25', '33&ndash;37'],
 ['CATV line amplifier', '20&ndash;30', '5&ndash;9', '30&ndash;35', '40&ndash;50'], ['Mixer (input referred)', '&minus;7 (conversion)', '7&ndash;9', 'P1dB 0&ndash;10', 'IIP3 10&ndash;20']]) + '''
''' + tryit('<b>Example 01.</b> Select the amplifier and set OIP3 to 25 dBm: ACLR at the PA output falls from 40.5 to 37.2 dB. Set it to 41 dBm instead (the Log warns that OIP3 &minus; OP1dB is unusual): ACLR rises only to 41 dB. It stops there because the <i>input signal</i> has about 41.6 dB ACLR on its own; distortion can only add to it. <b>Example 07 (CATV).</b> Look at the power in the empty channel at 528 MHz (Channel / ACLR tab, scope <i>amplifier out</i>): about &minus;57 dBm against &minus;9.5 dBm for a neighbouring carrier, i.e. a composite beat of about <b>&minus;47 dBc</b> (a cable-TV operator typically requires &minus;53 dBc or better). Raise OIP2 from 60 to 90 dBm: it falls to &minus;58 dBc. Restore OIP2 and raise OIP3 from 41 to 51 dBm instead: only &minus;49 dBc. Raise both: &minus;71 dBc. Which distortion dominates here, and what does that tell you about the amplifier design?')
    return lead, body
