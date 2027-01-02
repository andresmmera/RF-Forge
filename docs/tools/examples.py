"""The example projects: explanations, their HTML pages (examples/html, shown inside the program) and the data of manual chapter 11.

The pages are drawn by QTextBrowser, which knows only a subset of HTML 4 and CSS 2.1 (no flexbox, borders or max-width): colours,
fonts, margins and tables work. Two kinds of address belong to the program (src/gui/ExampleBrowser.cpp):
  open:<example>[#<cell>]            opens the project (at a cell, counted from 0)
  schematic:<example>/<cell>         picture of a cell, drawn by the program from the project itself
  thumbnail:<example>/<cell>         the same, small
  manual:<page>                      opens a page of the manual"""
import json, os
from lib import esc

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'examples')

# What each architecture of examples/index.json teaches.
ABOUT = {
 'Superheterodyne receivers': 'Filters are easier to make at a low, fixed frequency, and the gain is shared between two frequencies, which helps stability. The price is the <b>image frequency</b>: the mixer also converts the signal on the other side of the LO, so a filter must remove it <i>before</i> the mixer. Start with 09, which isolates that problem; 02 is a complete receiver whose ADC samples the IF; in 06 the converter sits at the dish (an LNB), so that the cable to the house carries the low IF instead of 11.7 GHz.',
 'Double-conversion transmitters and receivers': 'One intermediate frequency cannot do both jobs: a high one puts the image far away but makes a narrow filter difficult, a low one does the opposite. So the receiver uses both. At HF the first IF is <b>above</b> the whole 1.8&ndash;30 MHz band (up-conversion), and one fixed low-pass filter removes the image for every channel. The same oscillators and filters serve the transmitter in the opposite direction, which is why HF radios are transceivers.',
 'Zero-IF receivers (direct conversion)': 'With the LO at the carrier the image of the channel is the channel itself, mirrored. No RF filter could remove it, but two mixers 90&deg; apart keep the two halves apart. The channel filters become low-pass filters that fit in a chip, which is why phones and most modern radios use this architecture. The price is a sensitive region around 0 Hz (DC offset, second-order distortion, 1/f noise) and the need for two equal paths. Compare with example 09, where a filter solves the image problem.',
 'Heterodyne transmitters': 'The mixer produces the sum and the difference of the two frequencies, and the RF filter must keep only one. The last amplifier sets the output power and most of the distortion.',
 'RF amplifier chains (no mixer)': 'There is no image and there are no mixer products, so what remains is gain, noise and <b>distortion</b>. Example 01 is the output stage of a transmitter with one narrow signal: third-order products next to the channel matter. Example 07 is a cable network that carries many octaves: second-order products fall inside the band as well.',
 'Radio links, end to end': 'The question is whether enough signal arrives: transmitted power, antenna gains, path loss and receiver noise. The frequency conversion inside both radios is left out. Example 06 is also a complete link, but it is listed with the receivers because of its LNB.',
 'Building blocks and circuits': 'Example 08 tries splitters, couplers, a mixer and a diplexer one at a time; example 10 goes one level down and builds a filter and an LNA from components.',
}

# num, title; chapters: of the manual; aim: one sentence for the list; text: what the project contains; how: explanation;
# look: experiments; question.
EXAMPLES = [
 dict(num='01', title='LTE transmitter linearity (ACLR)', chapters=(4, 5),
  aim='How a power amplifier spreads a signal into its neighbours, and what ACLR measures.',
  text='A 20 MHz LTE signal at &minus;10 dBm goes through a PA driven into compression, a band-pass filter and a pad. Cell 2 sweeps the S-parameters of the same chain, and cell 3 measures its intercept points.',
  how='''<p>An amplifier is linear only while its output is far below its limit. Two datasheet numbers describe that limit here: the 1 dB compression point (OP1dB, 20 dBm) and the third-order intercept point (OIP3, 31 dBm). The source delivers &minus;10 dBm and the gain is 20 dB, so the average output is about +10 dBm. This is 10 dB below OP1dB, which looks safe, but an OFDM signal has peaks about 10 dB above its average: the peaks do reach the compression point.</p>
<p>When the peaks are bent, each pair of subcarriers creates third-order products at 2f<sub>1</sub> &minus; f<sub>2</sub>. Together they form a pedestal three times as wide as the signal. Its centre is hidden under the signal; its sides lie in the two neighbouring channels. The <b>adjacent channel leakage ratio</b> (ACLR) is the power in the wanted channel divided by the power that leaks into a neighbour.</p>
<p>The filter after the PA cannot repair this: the pedestal starts exactly where the signal ends, and a filter sharp enough to separate them would also cut the signal. Leakage must be avoided in the amplifier, by driving it less (back-off) or by choosing one with a higher intercept point.</p>''',
  look=['The source scope shows ACLR 41.6 dB; at the PA output it falls to about 40.5 dB and the output channel power is +9.9 dBm (a 20 dB gain would give +10).',
   'Set OIP3 to 25 dBm: ACLR 37.2 dB. Set it to 41 dBm: 41.3 dB: you cannot be cleaner than the input.',
   'The band-pass filter removes the far-out skirt but not the shoulder inside its passband. Widen its bandwidth to 80 MHz and compare.',
   'Cell 2: use the Smith chart, then change the cable delay from 4 ns to 40 ns and watch the S11 ripple become faster.',
   'Cell 3 (F6): the meter on the amplifier alone reads OIP3 = 31.0 and OIP2 = 55.0 dBm, its own parameters. Behind the filter and the pad OIP3 is 11 dB lower, 20.0 dBm, and the second-order product is gone. Raise the input power of the first meter to &minus;3 dBm: it reads 28.4 dBm, and the Log warns that the amplifier is close to compression.',
   'EVM at the PA output is 0.96 %, far below the 8 % that LTE allows with 64-QAM: here the ACLR, not the EVM, limits the power. Press F7 and <i>Run sweep</i> to see the EVM for source powers from &minus;30 to 0 dBm. At &minus;4 dBm it is 4.5 %, and at 0 dBm 12.5 %. Show the <i>ACLR</i> instead: it starts to fall much earlier.'],
  question='Why does ACLR at the PA output not simply equal the PA\'s IM3? (Because the wanted signal also loses gain to compression and the input already has leakage.)'),
 dict(num='02', title='5G NR n78 receiver front-end', chapters=(6, 8, 10),
  aim='A complete superheterodyne receiver, and how each stage adds to the noise figure.',
  text='A &minus;70 dBm NR 100 MHz signal with thermal noise passes the n78 band filter and LNA (both from Touchstone files), an image filter, a mixer (LO 3 GHz), the 500 MHz IF filter and amplifier, and a 12-bit ADC. Cell 4 shows aliasing in the ADC.',
  how='''<p>The signal arrives at 3500 MHz with &minus;70 dBm. The band filter keeps strong signals of other bands away from the LNA. The LNA adds 18 dB of gain, the image filter removes what is at 2500 MHz, and the mixer moves the channel to the intermediate frequency: 3500 &minus; 3000 = 500 MHz. There the IF filter selects the 100 MHz channel, and the IF amplifier raises it to the level that the ADC needs.</p>
<p>The <b>Cascade</b> tab shows the formula of Friis at work: F = F<sub>1</sub> + (F<sub>2</sub> &minus; 1)/G<sub>1</sub> + (F<sub>3</sub> &minus; 1)/(G<sub>1</sub>G<sub>2</sub>) + ... The noise of a stage is divided by all the gain before it. The loss of the first filter therefore adds in full, the LNA adds nearly in full, and the mixer, with a noise figure of 8 dB, adds only about 0.4 dB because the gain before it is 15 dB.</p>
<p>Linearity goes the other way. Gain before a stage makes the signal at that stage larger, so the late stages limit the intercept point. In the table the cumulative OIP3 falls from 22.5 to 2.8 dBm at the mixer. A receiver is always a compromise between the two columns.</p>''',
  look=['Cascade tab: the noise figure is 2.6 dB after the LNA, of which the first filter\'s 1.2 dB is almost half, and 3.9 dB at the ADC.',
   'Scope: antenna reads &minus;70 dBm; its &laquo;ACLR&raquo; of 24 dB is the SNR against the &minus;94 dBm noise floor. After the LNA the channel power is &minus;53.2 dBm.',
   'Set the ADC to 8 bit: the quantization floor now exceeds the thermal noise.',
   'Cell 2 (F6): S21 of the whole chain versus RF frequency; the mixer shifts the analysis to the IF filter.',
   'Cell 3 (F6): the noise figure analyzer shows 3.85 dB and a gain of 31.3 dB in the middle of the channel, as in the Cascade tab, and 4.8 dB at 3440 and 3560 MHz, the 3 dB edges of the IF filter.',
   'Cell 4 (F5): the ADC samples the 500 MHz IF at 400 MS/s, so it appears at 100 MHz. A blocker at 700 MHz, 2 dB stronger, appears at 100 MHz too, inside the channel: the channel power reads &minus;19.2 dBm, of which only &minus;23.3 dBm is the wanted signal. With the anti-aliasing filter the blocker is gone. Move the blocker to 640 MHz: it lands at 160 MHz, outside the channel.'],
  question='Where would you add gain to protect the ADC from clipping, and what does it do to the mixer\'s linearity (look at the cumulative OIP3)?'),
 dict(num='03', title='5G NR downlink link budget', chapters=(9,),
  aim='Why the radio channel, and not the electronics, decides the link budget.',
  text='Base station (PA, filter, 17 dBi array), 3GPP UMa NLOS channel at 300 m, handset antenna with body loss, LNA. Cell 2 compares six propagation models at 200 m.',
  how='''<p>A link budget is a sum in decibels. The PA and its filter deliver +28.9 dBm, and the 17 dBi array makes that +45.9 dBm of radiated power (EIRP). The channel takes 121.3 dB. The hand and the body of the user cost another 3 dB, so &minus;78.2 dBm reach the LNA.</p>
<p>On the other side is the noise. A 98.3 MHz wide channel at 290 K holds &minus;174 + 10 log<sub>10</sub>(98.3 &middot; 10<sup>6</sup>) = &minus;94.0 dBm. The difference, 15.8 dB, is the signal-to-noise ratio at the antenna. The LNA reduces it by its own noise figure of 2 dB, and no later stage can bring it back.</p>
<p>The largest number is the path loss, and it is also the least certain. The 3GPP urban macro model without line of sight (UMa NLOS) loses about 39 dB for every factor of ten in distance, twice as much as free space. Doubling the distance costs 12 dB. The second cell shows how much the answer depends on the propagation model.</p>''',
  look=['Transmitted channel power +28.9 dBm; received &minus;78.2 dBm; noise floor &minus;94.0 dBm; SNR 15.8 dB at the antenna and 13.9 dB after the LNA.',
   'Switch to LOS: received power &minus;50.5 dBm (SNR 40 dB). The NLOS penalty is 28 dB.',
   'Cell 2: free space is the optimistic bound; change all distances to 1000 m and see how the models diverge.'],
  question='The PA delivers +29 dBm. How many dB of extra loss (e.g. a wall) can the link tolerate before SNR falls below 10 dB?'),
 dict(num='04', title='5G NR n78 transmitter (up-conversion and PA ACLR)', chapters=(5, 8),
  aim='A transmitter that creates the signal at an IF, and how back-off trades power for a clean spectrum.',
  text='A 500 MHz IF signal is up-converted with a 3 GHz LO (sum), filtered, amplified by a driver and a PA that is driven into compression, and filtered again.',
  how='''<p>The 5G signal is generated at 500 MHz, where filters and converters are easy to build. The mixer with its 3000 MHz oscillator moves it to the sum, 3500 MHz. A real mixer also produces the difference, 2500 MHz, and leaks some of its oscillator: this is why the RF filter stands directly after it. (With this kind of signal the Mixer block calculates only the product selected in its properties. Example 08 shows both.)</p>
<p>The driver and the PA then add 45 dB of gain. The PA delivers +16.1 dBm on average with an OP1dB of 22 dBm: a back-off of 6 dB. The peaks of the OFDM signal are higher than that, so they are compressed and the spectrum grows shoulders, as in example 01.</p>
<p>Reducing the drive by 1 dB reduces the third-order products by about 3 dB, so the ACLR improves by about 2 dB per dB while the amplifier, and not the source, sets the limit. The price is output power and efficiency. Every transmitter designer has to choose this point.</p>''',
  look=['ACLR at the PA output about 35.6 dB; the output filter improves the far-out skirt.',
   'Driver gain 20 &rarr; 14 dB: ACLR 42 dB, channel power drops from +16.1 to +10.4 dBm (6 dB back-off costs 5.7 dB of power).',
   'Gain 10 dB: ACLR hardly improves, limited by the source\'s own 41&ndash;42 dB.'],
  question='Digital pre-distortion tries to keep ACLR while reducing back-off. What would you expect it to do to the efficiency?'),
 dict(num='05', title='Wi-Fi 6 (802.11ax, 80 MHz) indoor link', chapters=(4, 9),
  aim='A short indoor link in which bandwidth and distance use up the signal-to-noise ratio.',
  text='An 80 MHz 802.11ax signal, PA, 3 dBi antennas, the 3GPP InH office channel at 15 m (NLOS) and an LNA.',
  how='''<p>The access point transmits +12.9 dBm in an 80 MHz channel at 5530 MHz. The filter takes 1 dB, both antennas give 3 dB each, and 15 m of office without line of sight cost 81 dB: &minus;63.1 dBm arrive at the laptop.</p>
<p>A wide channel is fast, but it also collects more noise: 76.6 MHz of occupied bandwidth hold &minus;95.1 dBm, 6 dB more than a 20 MHz channel. The signal-to-noise ratio is therefore 32 dB at the antenna and 29 dB after the LNA with its noise figure of 3 dB.</p>
<p>The display shows slightly less, 31 and 28.6 dB, and this is a good lesson. It measures the power in the adjacent channel, and that contains two things: the noise of the receiver and the distortion of the transmitter&rsquo;s PA (38.7 dB below the signal), which travels through the air together with the signal.</p>''',
  look=['PA output +12.9 dBm with ACLR 38.7 dB; received &minus;63.1 dBm; SNR 31 dB at the antenna, 28.6 dB after the LNA.',
   'Increase the distance until the SNR drops to 15 dB: roughly what distance do you reach? (The InH NLOS exponent is 3.83: 10 dB costs a factor 1.8 in distance.)'],
  question='Wi-Fi 6 80 MHz needs about 30 dB SNR for 1024-QAM. At what distance is that no longer available?'),
 dict(num='06', title='Satellite Ku-band downlink with LNB', chapters=(6, 8, 9),
  aim='Why a satellite receiver has its LNA and its mixer at the dish.',
  text='A GEO satellite (44 dBm, 38 dBi) 35 786 km away, a 1.2 m dish (41 dBi, 100 K), and an LNB: LNA, image filter, 10.75 GHz mixer, IF amplifier.',
  how='''<p>The satellite radiates 44 dBm through a 38 dBi antenna, an EIRP of 82 dBm (52 dBW). After 35 786 km only &minus;125 dBm would reach an antenna of 0 dBi. The 1.2 m dish adds 41 dB, and the carrier comes out at &minus;83.9 dBm.</p>
<p>The dish looks at the cold sky, so its noise temperature is about 100 K instead of 290 K. With so little noise from outside, every kelvin of the receiver counts: a noise figure of 0.7 dB is equal to 51 K, and it lowers the signal-to-noise ratio by 10 log<sub>10</sub>(151/100) = 1.8 dB. The same amplifier behind an antenna at 290 K would cost only 0.7 dB.</p>
<p>A cable at 11.7 GHz would lose many decibels, and before the LNA each of them would be added to the noise figure. The <b>LNB</b> (low-noise block converter) at the focus of the dish solves this: it amplifies by 50 dB, removes the image at 9800 MHz and converts to 11 700 &minus; 10 750 = 950 MHz. The cable to the house then carries a strong signal at a low frequency.</p>''',
  look=['FSPL 204.9 dB (plus 2 dB rain margin); carrier &minus;83.9 dBm at the dish; noise &minus;106.0 dBm; SNR 22 dB at the dish and 20.4 dB at the IF output.',
   'Heavy rain: set the extra loss to 12 dB: SNR 10.7 dB.',
   'Set the dish temperature to 290 K: the noise floor rises by 4.6 dB.'],
  question='A bigger dish (3 m, +8 dB) costs more. What other change buys the same 8 dB of SNR?'),
 dict(num='07', title='CATV wideband downstream (real passband)', chapters=(5, 7),
  aim='Why a system with many octaves needs second-order linearity, which narrow-band radios can ignore.',
  text='159 carriers (54&ndash;1002 MHz, 6 MHz grid) with the 528 MHz channel left empty, 20 dB (at 1 GHz) of coax, equalizer, line amplifier and a 2-way splitter. Cell 2 compares the coax model with a Touchstone file.',
  how='''<p>A cable network carries 159 carriers from 54 to 1002 MHz at the same time. The loss of a coaxial cable grows with the square root of the frequency, so the highest carriers arrive much weaker than the lowest. The equalizer has the opposite slope, and after it all carriers are equal again. The line amplifier then replaces the lost power.</p>
<p>In a narrow-band radio the products f<sub>1</sub> + f<sub>2</sub> and f<sub>1</sub> &minus; f<sub>2</sub> fall far away and a filter removes them. Here the band is more than four octaves wide, and they fall <i>on other carriers</i>. With so many carriers, thousands of small products add up in each channel. They are called composite second order (CSO) and composite triple beat (CTB).</p>
<p>To make them visible, the channel at 528 MHz is left empty: everything measured there is distortion and noise. The simulation uses the real waveform (real passband) instead of a complex envelope, because only this representation contains the products at the sum and difference frequencies.</p>''',
  look=['Composite beat in the empty channel: &minus;47 dBc. OIP2 60&rarr;90 dBm: &minus;58 dBc. OIP3 41&rarr;51 dBm alone: &minus;49 dBc. Both: &minus;71 dBc. Second-order distortion dominates.',
   'The equalizer cancels the coax tilt: compare the scopes before the cable and after the amplifier.',
   'Home 1 and home 2 each lose 3.3 dB at the splitter.'],
  question='A push-pull amplifier cancels even-order products. Which parameter of this example would it improve?'),
 dict(num='08', title='RF building blocks lab', chapters=(7, 8),
  aim='The parts of every architecture, one at a time: coupler, splitter, combiner, mixer and diplexer.',
  text='Three cells: (1) coupler, splitter, combiner; (2) a real-passband mixer with sum and difference products and an IF filter; (3) a diplexer splitting 40 carriers into two bands.',
  how='''<p><b>Splitting and combining.</b> A 2-way splitter gives half of the power to each output: &minus;3 dB, plus 0.3 dB of real loss. A combiner is the same part used backwards. Two equal signals in phase add to the full power. When the signals differ, a part of the power goes into the internal resistor. The coupler takes a sample, 20 dB below the signal, and disturbs the main path very little. This is how transmitters measure their own power.</p>
<p><b>Mixing.</b> A mixer multiplies the signal by the oscillator: cos(a) &middot; cos(b) = &frac12;cos(a &minus; b) + &frac12;cos(a + b). Two frequencies come out, always. Tones at 990 and 1010 MHz with an oscillator of 900 MHz give 90 and 110 MHz, and also 1890 and 1910 MHz. The filter after the mixer decides whether this is a down-converter or an up-converter.</p>
<p><b>Diplexing.</b> A diplexer is a low-pass and a high-pass filter with one common port. It divides the signal by frequency and not by power, so each carrier leaves through one output with little loss. At the crossover frequency both outputs have half of the power.</p>''',
  look=['Cell 1: the coupled port is 20 dB down; each splitter output &minus;3.31 dB; leg B 6 dB weaker (&minus;19.6 dBm); the combined output is &minus;13.3 dBm. In the Cascade tab each of these passive paths has a noise figure equal to its loss: 20 dB at the coupled port, 9.6 dB at leg B.',
   'Cell 2: products at 90/110 MHz and 1890/1910 MHz; the IF filter keeps 90/110.',
   'Cell 3: 450 MHz crossover; carriers near it appear 3 dB down on both outputs.'],
  question='In cell 1 make leg B equal to leg A (0 dB pad). The combiner output rises by how many dB? Why is it not 3 dB?'),
 dict(num='09', title='Image frequency and image rejection', chapters=(8,),
  aim='The main weakness of the superheterodyne receiver, with and without the filter that cures it.',
  text='A wanted LTE 5 MHz signal at 3500 MHz (&minus;70 dBm) and an interferer 20 dB stronger at the image frequency 2500 MHz (&minus;50 dBm) enter a receiver with LO = 3000 MHz and IF = 500 MHz. Cell 1 has no image filter, cell 2 has a 300 MHz wide band-pass filter before the mixer, cell 3 sweeps the receiver response with the network analyzer.',
  how='''<p>A mixer responds to the distance between the signal and its oscillator, and it does not know the side. With LO = 3000 MHz and IF = 500 MHz, a signal at 3500 MHz comes out at 500 MHz, and so does a signal at 2500 MHz. The second one is the <b>image frequency</b>: it lies on the other side of the LO, two times the IF away from the wanted signal.</p>
<p>After the mixer both are at the same frequency, so no filter can separate them any more. The image must be removed <i>before</i> the mixer. In this example the interferer at the image is 20 dB stronger than the wanted signal. Without a filter the receiver simply receives the wrong station.</p>
<p>The filter needs to pass 3500 MHz and stop 2500 MHz. This is easy because the two are 1000 MHz apart. With a lower IF they would be closer together and the filter would be harder to build, while the channel filter at the IF would become easier. This conflict is the reason for the double conversion of example 11.</p>''',
  look=['Cell 1: the scope <i>before the LNA</i> (Spectrum 1) shows both signals, 1 GHz apart with the LO exactly between them; the scopes <i>wanted alone</i> and <i>interferer alone</i> (Spectrum 3) show &minus;70.1 and &minus;50.0 dBm. At the IF output (Spectrum 2, absolute channel position 500 MHz) there is a single signal of &minus;19.0 dBm: it is the interferer, amplified by the same gain as the wanted signal would have been (&minus;50 &minus; 3 + 18 &minus; 7 &minus; 2 + 25). The wanted signal, 20 dB weaker, is buried underneath.',
   'Cell 2: the image filter attenuates 2500 MHz by 50 dB (and the wanted signal by its 1.5 dB insertion loss). The IF channel power falls to &minus;40.6 dBm: this is the wanted signal alone (&minus;70 &minus; 3 + 18 &minus; 1.5 &minus; 7 &minus; 2 + 25 = &minus;40.5 dBm). The interferer is now about 30 dB <i>below</i> it. The scope <i>after the image filter</i> (Spectrum 1) shows the image already gone before the mixer.',
   'Cell 3 (F6): without the filter the receiver has two equally sensitive passbands, S21 = +9.4 dB at 3500 MHz and at 2500 MHz, mirror images around the LO. With the filter the image passband is at &minus;42.3 dB while the wanted one is at +7.8 dB: 50 dB of image rejection.',
   'Cascade tab: the noise figure at the IF output is 5.8 dB in cell 1 and 6.1 dB in cell 2, where the image filter adds its loss. In both, 3.0 dB come from the combiner that joins the two signals in place of the antenna; a real receiver would not have it.'],
  question='Move the LO to 4000 MHz (high-side injection). Where is the image now, and does the filter in front of the mixer still protect the receiver? (The image is at 4500 MHz; the filter at 3500 MHz still removes it.) What happens to the spectrum of the wanted signal at the IF? (It is mirrored.)'),
 dict(num='10', title='Circuit-level cells: LC filter and LNA', chapters=(1, 5, 7, 10),
  aim='From the block diagram down to components: an LC filter and an LNA that set the behaviour of a receiver.',
  text='A receiver front-end whose band filter and LNA are circuits of components. The project tree shows two system-level cells (the front-end and its S-parameter bench) and two circuit-level ones.',
  how='''<p>In the other examples a filter is a formula and an LNA is a list of numbers. Here both are circuits. The simulator solves the circuit at every frequency, and the block in the receiver takes its gain and its reflections from the solution.</p>
<p><b>The filter</b> is a third-order Chebyshev band-pass made of three resonators: L1&ndash;C1 and L3&ndash;C3 in parallel to ground, and L2&ndash;C2 in series between them. All three resonate at 2140 MHz, where the parallel ones disappear and the series one is a short circuit. Real inductors have losses. With a quality factor of 80 they cause most of the 1.8 dB of insertion loss, and before an LNA this adds directly to the noise figure.</p>
<p><b>The LNA</b> is a transistor model (a current source with g<sub>m</sub> = 140 mS and two small capacitors) with a 350 &Omega; resistor from output to input. The feedback matches the input without a lossy resistor in the signal path: the input is 50 &Omega; when R<sub>f</sub> = g<sub>m</sub>Z<sub>0</sub>&sup2;, and the gain is then 1 &minus; R<sub>f</sub>/Z<sub>0</sub> = &minus;6, or 15.6 dB. A linear circuit has no distortion, so the intercept points and the noise figure of the LNA are entered in its Nonlinear Parameters block.</p>''',
  look=['Open <i>LC band-pass</i> and press F6: at 2140 MHz the insertion loss is 1.8 dB and S11 is &minus;26 dB; at 1800 MHz the loss is 24 dB. Set the Q of the inductors to 0 (lossless) and see how much of the insertion loss they cause.',
   'Open <i>Feedback LNA</i> and press F6: the gain is 15.6 dB with S11 near &minus;26 dB, both set by the feedback resistor. Its OIP3, OIP2, OP1dB and noise figure are in the Nonlinear Parameters block.',
   'Open <i>Front-end</i> and press F5: the filter attenuates the interferer at 1800 MHz, and the Cascade tab uses the noise figure and the intercept point of the LNA cell. The total noise figure is 6.9 dB: 3.3 dB of the combiner that joins the two signals in place of the antenna, 1.8 dB of the filter and 1.8 dB of the LNA.',
   'Change <code>gm</code> in the LNA circuit and return to <i>Front-end</i>: it is simulated again with the new gain.'],
  question='The LNA is matched when R<sub>f</sub> = g<sub>m</sub> Z<sub>0</sub>&sup2;. Halve both g<sub>m</sub> and R<sub>f</sub>: what gain do you expect, and does the match survive? (S21 = 1 &minus; R<sub>f</sub>/Z<sub>0</sub> = &minus;2.5, 8 dB; it does.)'),
 dict(num='11', title='HF SSB transmitter and receiver (double conversion)', chapters=(5, 6, 8, 9),
  aim='A shortwave transceiver with two intermediate frequencies, where strong neighbours matter more than noise.',
  text='A 14.2 MHz single-sideband (SSB) voice link of 1000 km. Transmitter: 455 kHz &rarr; 45 MHz &rarr; 14.2 MHz, PA of 100 W peak envelope power (PEP), harmonic filter. Receiver: preselector, RF amplifier, 45 MHz first IF with a 15 kHz roofing filter, 455 kHz second IF with the SSB filter, 16-bit ADC. Both use the same oscillators, 59.2 and 45.455 MHz. Each oscillator is above the signal, so each mixer mirrors the spectrum and the two inversions cancel.',
  how='''<p><b>Why two conversions.</b> The receiver has to select a voice channel only 2.4 kHz wide, and this needs a low frequency: a 455 kHz filter. But with an IF of 455 kHz the image would be only 910 kHz from the wanted signal, and no preselector could remove it. The first IF of 45 MHz solves the problem: the image is at 59.2 + 45 = 104.2 MHz, far above the HF band. Between the two mixers a narrow <b>roofing filter</b> protects the following stages from strong stations nearby.</p>
<p><b>The transmitter</b> uses the same oscillators in the opposite direction. Its quality is measured with two tones: their third-order products (2f<sub>1</sub> &minus; f<sub>2</sub>) are what the neighbours on the band hear as splatter. The harmonics of the PA are a separate problem. They fall outside the band, so a filter can remove them.</p>
<p><b>The receiver</b> hears atmospheric and man-made noise that is about 35 dB above thermal noise. A receiver noise figure of 9 dB is therefore good enough, and an LNA with a lot of gain would do harm: it would only make the strong stations stronger. What counts is linearity in the stages before the roofing filter.</p>
<p>The signal levels, the 1000 km link and the noise are typical values and not a prediction for a certain day: HF propagation changes with the hour, the season and the solar cycle.</p>''',
  look=['<i>Transmitter</i> (F5): the two test tones carry +46.8 dBm on average, about 50 dBm PEP. Each third-order product is +12.3 dBm, 31 dB below one tone. Lower the exciter by 3 dB: the output falls by 2.7 dB and the products by 7.3 dB.',
   '<i>PA harmonics</i> (F5): at the PA the second harmonic (28.4 MHz) is 31 dB below the carrier and the third (42.6 MHz) 33 dB. After the harmonic filter they are 57 and 79 dB below; the United States rule for amateur transmitters asks for 43 dB (FCC 97.307).',
   '<i>Receiver</i> (F5): the wanted channel has &minus;81.9 dBm at the antenna scope and the external noise &minus;104.8 dBm: SNR 23 dB, and still 23 dB at the ADC.',
   'Raise the interferers from &minus;27 to &minus;17 dBm and switch the wanted signal off (&minus;150 dBm): at the ADC the channel holds &minus;37.8 dBm instead of the &minus;46.6 dBm of noise. This is 2 &times; 14.22 &minus; 14.24 = 14.20 MHz, the third-order product of two stations that are far outside the channel. No filter after the first mixer can remove it.',
   '<i>Receiver noise budget</i> (F5): the receiver alone has a noise figure of about 9 dB. The external noise, 35 dB, is what limits the SNR.',
   '<i>Receiver selectivity</i> (F6): the filters before the first mixer attenuate the image at 104.2 MHz by 175 dB and a signal at 45 MHz by 96 dB (ideal filters; leakage around a real one stops near 100 dB). The complete receiver is 80 dB down 3 kHz from the channel centre.'],
  question='Tune the receiver to 7.1 MHz: which oscillator changes and to what frequency, and where is the image? (Only the first, to 52.1 MHz; the image moves to 97.1 MHz and the same low-pass filter removes it.) The model has no oscillator phase noise, fading or automatic gain control. Which of them would let a strong neighbour disturb the wanted channel even with perfect linearity? (Phase noise: reciprocal mixing.)'),
 dict(num='12', title='Zero-IF receiver (direct conversion)', chapters=(5, 6, 8),
  aim='A receiver without an intermediate frequency: what I and Q are for, and the three problems that replace the image filter.',
  text='An LTE 5 MHz channel at 2140 MHz (&minus;85 dBm) goes through a band filter and an LNA to a quadrature (I/Q) mixer whose LO is also at 2140 MHz. The I and Q outputs have equal low-pass filters, amplifiers and 12-bit ADCs, and the digital part joins them as I + jQ. Cell 1 is the receiver with a strong neighbour, cell 2 shows I/Q imbalance, cell 3 DC offset and second-order distortion, cell 4 sweeps the selectivity, and cell 5 shows the phase noise of the LO.',
  how='''<p><b>Why two mixers.</b> With the LO in the centre of the channel, the frequencies 1 MHz above and 1 MHz below it both come out of a mixer at 1 MHz, one on top of the other. A second mixer, whose LO is shifted by 90&deg;, produces another mixture of the same two. From the two mixtures the digital part can calculate both originals: I + jQ is a complex signal with <i>separate</i> positive and negative frequencies. The word &laquo;quadrature&raquo; means this quarter of a period.</p>
<p><b>What it saves.</b> There is no image at another frequency, so there is no image filter. The channel filter is a low-pass filter at 2.5 MHz instead of a narrow band-pass filter at an IF, and to receive another channel only the LO moves. Almost everything fits in one chip.</p>
<p><b>Problem 1: the two paths are never equal.</b> A gain difference and a phase error between I and Q let a small part of the mirrored spectrum through. The <b>image rejection</b> is (1 + 2g cos &phi; + g&sup2;) / (1 &minus; 2g cos &phi; + g&sup2;), where g is the ratio of the two amplitudes and &phi; the phase error. For 0.5 dB and 3&deg; it is 28 dB. In cell 1 this is harmless, because the image of the channel is the channel itself, 28 dB weaker. In cell 2 the receiver takes two carriers at once, and the image of the strong one covers the weak one. Real receivers measure the error and correct it digitally.</p>
<p><b>Problem 2: DC offset.</b> A little of the LO leaks to the RF input of the mixer and is mixed with itself. The result is at 0 Hz, in the centre of the channel. The digital part can subtract it, and LTE helps by leaving the subcarrier at the centre of its downlink empty. But the offset also occupies a part of the range of the amplifiers and of the ADC, and there the subtraction comes too late.</p>
<p><b>Problem 3: second-order distortion.</b> Two strong signals at f<sub>1</sub> and f<sub>2</sub> produce a product at f<sub>2</sub> &minus; f<sub>1</sub>. In a superheterodyne receiver this low frequency is far from the IF and a filter removes it. Here it falls into the channel, whatever the distance of the strong signals from it. The input IP2 of the mixer decides how strong it is: a number that hardly matters in the other receivers.</p>
<p>The model does not include 1/f noise, which rises towards 0 Hz and is the fourth problem of real zero-IF receivers, above all with narrow channels.</p>''',
  look=['<i>Receiver</i> (F5): Spectrum 1 shows the wanted channel with &minus;85.0 dBm and the neighbour, 25 dB stronger. In Spectrum 2 the I signal is real, so it has only positive frequencies: the wanted channel occupies 0 to 2.25 MHz and the neighbour lies around 10 MHz, until the low-pass filter removes it. In Spectrum 3, I + jQ is complete again, from &minus;2.25 to +2.25 MHz, with &minus;19.7 dBm (65.5 dB of gain). The noise figure in the Cascade tab is 6.9 dB, of which 3.0 dB come from the combiner that joins the two signals in place of the antenna.',
   'Move the LO to 2150 MHz: now the neighbour is in Spectrum 3, with +5 dBm. Tuning needs nothing else. The Log warns that the ADCs clip: a real receiver would reduce its gain (AGC).',
   '<i>I-Q imbalance</i> (F5): the weak carrier should have about &minus;39.5 dBm at &minus;5 MHz, but the scope reads &minus;35.7 dBm. Switch the weak carrier off (&minus;150 dBm) and &minus;37.8 dBm remain: this is the image of the strong one, 28 dB below its &minus;9.8 dBm. With both imbalances at 0 the weak carrier is back at &minus;39.5 dBm.',
   'Set only the phase error to 0, then only the gain error. The channel power falls by 1.3 and 1.7 dB: both errors count about the same, because 0.5 dB of gain is as bad as 3.3&deg; of phase.',
   '<i>DC offset and IP2</i> (F5): the two tones are 15 MHz away from the channel, but there is a line at &plusmn;1 MHz, their difference, with &minus;51.8 dBm on each side. Switch the wanted signal off (&minus;150 dBm) to see the line alone, and lower both tones by 5 dB: it falls by 10 dB, 2 dB per dB. That is how to recognize second-order distortion. With an input IP2 of 40 dBm instead of 60 the line rises by 20 dB and is stronger than the wanted channel.',
   'In the same cell set <i>Remove the DC offset</i> to Off: a line of &minus;33.3 dBm appears at 0 Hz, 6 dB stronger than the complete channel.',
   '<i>Receiver selectivity</i> (F6): a single passband of &plusmn;2.5 MHz around the LO with 20.9 dB of gain. At &plusmn;5 MHz the response is 42 dB lower. Compare with cell 3 of example 09, which has two passbands.',
   '<i>Receiver</i>: the EVM at <i>Scope: I + jQ</i> is 12.6 %, or &minus;18 dB. It is the sum of the noise, 18.5 dB below the signal, and the 28 dB of image rejection. This is enough for QPSK, but not for 64-QAM, which needs 8 %.',
   '<i>LO phase noise</i> (F5): the spectra of the two mixers are almost the same, but the EVM is 0.8 % with the clean LO and 9.1 % with the noisy one. The Log gives a phase error of 5.7&deg; rms, which is 10 %. The receiver corrects the part that is common to all the subcarriers of a symbol.'],
  question='Move the LO to 2137 MHz. Where in Spectrum 3 of cell 1 is the wanted channel now, and what must change to receive it completely? (Its centre is at +3 MHz and it occupies +0.75 to +5.25 MHz: the low-pass filters need a cutoff above 5.25 MHz.) This is a <b>low-IF</b> receiver. What do you gain and what do you lose? (The channel no longer contains 0 Hz, so the DC offset does not disturb it; but its image, at 2134 MHz, is again a different signal, and only the I/Q balance rejects it.)')
]
BY_NUMBER = {e['num']: e for e in EXAMPLES}

def groups():
    """The architectures of examples/index.json, each with its chain in HTML and its examples (entries of EXAMPLES with their file name)."""
    with open(os.path.join(ROOT, 'index.json'), encoding='utf-8') as f:
        result = json.load(f)['architectures']
    for g in result:
        g['about'] = ABOUT[g['name']]
        g['chain'] = esc(g['chain']).replace('&gt;', '&rarr;')
        g['examples'] = [dict(BY_NUMBER[name.split('_')[0]], file=name) for name in g['examples']]
    assert sorted(e['num'] for g in result for e in g['examples']) == sorted(BY_NUMBER), 'examples/index.json and examples.py list different examples'
    return result

# ------------------------------------------------------------------------------------------------ pages for the program
CSS = """
body { color:#1f2933; } a { color:#1f6feb; text-decoration:none; }
h1 { font-size:x-large; margin-top:6px; margin-bottom:4px; } h2 { font-size:large; margin-top:24px; margin-bottom:6px; }
h3 { font-size:medium; margin-top:16px; margin-bottom:2px; } p { margin-top:4px; margin-bottom:8px; } li { margin-bottom:6px; }
.muted { color:#52606d; } .button { color:#ffffff; font-weight:bold; }
"""

def _write(name, title, body):
    os.makedirs(os.path.join(ROOT, 'html'), exist_ok=True)
    with open(os.path.join(ROOT, 'html', name + '.html'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8"><title>%s</title><style>%s</style></head>\n<body>\n%s\n</body></html>\n'
                % (esc(title), CSS, body))

def _button(href, text):
    return '<table cellspacing="0" cellpadding="8"><tr><td bgcolor="#1f6feb"><a class="button" href="%s">%s</a></td></tr></table>' % (href, text)

def _index(gs):
    body = ('<h1>Example projects</h1>\n<p>Ready-made projects, each a small lesson, grouped by RF architecture: the order of the blocks of a radio '
            'and the frequencies at which it filters, amplifies and digitizes. Read the explanation of an example, open it, and change it freely: '
            'the original always stays here.</p>')
    for g in gs:
        body += '\n<h2>%s</h2>\n<p>%s</p>' % (esc(g['name']), esc(g['summary']))
        if g['chain']: body += '\n<p class="muted">%s</p>' % g['chain']
        body += '\n<table width="100%" cellspacing="0" cellpadding="8">'
        for i, e in enumerate(g['examples']):
            body += ('\n<tr bgcolor="%s"><td width="250"><a href="%s.html"><img src="thumbnail:%s/0"></a></td><td valign="middle"><a href="%s.html"><b>%s &nbsp;%s</b></a>'
                     '<br>%s<br><a href="%s.html">Explanation</a> &nbsp;&middot;&nbsp; <a href="open:%s">Open project</a></td></tr>'
                     % (('#f3f6f9', '#ffffff')[i % 2], e['file'], e['file'], e['file'], e['num'], esc(e['title']), e['aim'], e['file'], e['file']))
        body += '\n</table>'
    _write('index', 'Example projects', body)

def _example(group, e, manual_titles):
    with open(os.path.join(ROOT, e['file'] + '.rfproj'), encoding='utf-8') as f:
        cells = json.load(f)['cells']
    body = '<p class="muted"><a href="index.html">Example projects</a> &nbsp;&#8250;&nbsp; %s</p>\n<h1>%s &nbsp;%s</h1>' % (esc(group['name']), e['num'], esc(e['title']))
    body += '\n<p><b>%s</b></p>\n<p>%s</p>\n%s' % (e['aim'], e['text'], _button('open:' + e['file'], 'Open this project'))
    body += '\n<h2>How it works</h2>\n' + e['how']
    body += '\n<h2>The %s</h2>\n<p class="muted">Click a schematic to open the project at that cell.</p>' % ('cells of the project' if len(cells) > 1 else 'schematic')
    for i, cell in enumerate(cells):
        sheet = cell['sheet']
        body += ('\n<h3>%s</h3>\n<p>%s</p>\n<p><a href="open:%s#%d"><img src="schematic:%s/%d"></a></p>'
                 % (esc(cell['name']), esc(sheet['comment']), e['file'], i, e['file'], i))
    body += '\n<h2>What to look at</h2>\n<ol>' + ''.join('\n<li>%s</li>' % o for o in e['look']) + '\n</ol>'
    body += '\n<h2>Question</h2>\n<table width="100%%" cellspacing="0" cellpadding="10"><tr><td bgcolor="#e9f8ee">%s</td></tr></table>' % e['question']
    body += '\n<h2>Read more</h2>\n<p><b>%s.</b> %s</p>' % (esc(group['name']), group['about'])
    body += '\n<p>Manual (opens in the web browser): ' + ' &nbsp;&middot;&nbsp; '.join('<a href="manual:%s">%s</a>' % manual_titles[c] for c in e['chapters']) + '</p>'
    _write(e['file'], '%s %s' % (e['num'], e['title']), body)

def write_pages(manual_titles):
    """Writes examples/html. manual_titles: chapter number -> (file name, title)."""
    gs = groups()
    _index(gs)
    for g in gs:
        for e in g['examples']: _example(g, e, manual_titles)
    return 1 + len(EXAMPLES)
