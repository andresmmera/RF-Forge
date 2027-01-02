# RF-Forge (Qt6 / C++17)

Block-diagram simulator for RF and communication systems. Draw a schematic of sources, amplifiers,
filters, mixers, cables, antennas and radio channels; connect **scopes** anywhere to see spectra,
channel power and ACLR; sweep **S-parameters** with a network analyzer; read the **cascade budget**
(gain, noise figure, intercept points); print the schematics to a **PDF**.

It is also a teaching tool: the HTML manual in `docs/html/` explains the communication-systems theory
behind every block, with twelve guided examples (5G NR front-end, 5G link budget, Wi-Fi 6, satellite, HF transceiver, image frequency,
CATV, ...).

![main window](docs/html/img/ui_transmitter_aclr.png)

**Try it in the browser:** <https://andresmmera.github.io/RF-Forge/> (a recent Chrome, Edge or Firefox). Nothing to install, and your
files stay on your computer. For long or very wide simulations the desktop version is faster.

## Quick start

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build -j
    ./build/RF-Forge              # opens the first example; press F5

Requirements: Qt 6 (Widgets), CMake >= 3.16, a C++17 compiler. Nothing else.
Optional: Doxygen + Graphviz (API docs), Python 3 (regenerates the HTML manual).

* **Press F5** to simulate (spectra), **F6** for the network and noise figure analyzers and the intercept point meter, **F1** for the manual,
  **Ctrl+P** to print the sheets to a PDF.
* **Examples** on the toolbar (**Ctrl+E**) opens a window with twelve ready-made projects, each explained on
  its own page and grouped by RF architecture (superheterodyne receivers, double conversion, zero-IF, heterodyne transmitters,
  amplifier chains, radio links, building blocks).

## Features

| Area | What you get |
|------|--------------|
| Schematic | Ribbon with block symbols; wires can be dragged from either port; engineering sheet (A4-A1) with 5 mm grid, zone references and a KiCad-style **title block** (title, company, author, date, revision, sheet, comment); multi-port blocks; **text blocks** written in markdown and **pasted images**; projects with several **cells**, managed in a **project tree**; undo, copy and paste |
| Custom blocks | Circuit-level cells made of components: R, L, C, transformer, transmission lines, stubs, coupled lines, controlled source, **S-parameter files**, up to 9 ports. They give S-parameters, carry their own OIP3 / OIP2 / OP1dB / NF, and can be used as a block in a system-level cell |
| Sources | LTE, 5G NR (5-400 MHz), Wi-Fi 6 OFDM (several sources can be **combined at different frequencies**); two-tone; multitone / CATV comb (complex or **real passband**); IQ file; thermal noise; optional common **simulated bandwidth** |
| Blocks | Amplifier (P1dB, IP3, IP2, NF), attenuator, filter (**Butterworth, Chebyshev I/II, elliptic** masks), **cable (sqrt-f)**, tilt/equalizer, isolator, **splitter, combiner, coupler, diplexer, mixer, quadrature (I/Q) mixer** (with LO phase noise), **antenna, radio channel**, ADC (**sampling rate and aliasing**), scope, network analyzer, **noise figure analyzer** |
| Propagation | Free space, two-ray, log-distance, Okumura-Hata, COST 231-Hata, 3GPP TR 38.901 UMa / UMi / InH |
| S-parameters | Every block with an input can use a **Touchstone** (.sNp) file; VNA with magnitude, phase, Smith chart, markers |
| Intercept points | **Intercept point meter**: OIP2, OIP3, OIP5 and OIP7 of any chain of blocks from a two-tone measurement with a chosen input power |
| Noise figure | **Noise figure analyzer**: noise figure, gain and noise temperature versus frequency of any chain of blocks, also through mixers |
| Measurements | Separate **display windows** for spectra, S-parameters and noise figure, each with its own traces, scale and markers (saved with the project); **graphs on the schematic** that follow a display; channel power, ACLR, **EVM and constellation**, cascade (Friis) table; **parameter sweep**; the last analysis **re-runs automatically** after every change |
| PDF | Prints the schematic sheets of the project, one page per cell, with their graphs, text blocks and images |
| Docs | 14-chapter HTML manual (`docs/html`), Doxygen API docs (`docs/api/html`) |

## Repository layout

    src/dsp      FFT, spectrum, amplifier model, noise, OFDM, Touchstone, channel measurement, two-port math
    src/core     Block, Circuit, Project (cells + title blocks), Simulator, NetworkAnalysis, CircuitSolver, CascadeAnalysis, BlockFactory
    src/blocks   one class per block type
    src/gui      main window, project tree, ribbon, schematic scene (sheet/grid/title block), display windows, plots, panels; Platform: what differs on the web
    examples/    twelve example projects + sample Touchstone files (embedded in the program);
                 index.json groups them by architecture;
                 html/ has the pages of the Examples window (written by docs/tools/examples.py);
                 examples/extra/ has more projects that are not in the Examples window (multiband LTE repeater)
    tests/       engine tests (110+ checks, also loads and runs every example) and tests of circuit-level cells and of the main window
    tools/       make_examples (rebuilds the examples), dump_blocks (feeds the block reference)
    docs/        html/ manual, Doxyfile + mainpage.dox, tools/build_docs.py (regenerates the manual)

`src/dsp`, `src/core` and `src/blocks` depend on QtCore only: the engine runs and is tested without a GUI.

## Everyday commands

    ctest --test-dir build --output-on-failure           # unit tests
    ./build/make_examples examples                       # rebuild example projects after changing blocks
    ./build/dump_blocks > docs/blocks.json && python3 docs/tools/build_docs.py   # rebuild the manual and examples/html
    cmake --build build --target doc                     # Doxygen API documentation

    # print the sheets to a PDF without opening a window
    QT_QPA_PLATFORM=offscreen ./build/RF-Forge --export-pdf schematics.pdf examples/02_5g_nr_n78_receiver_frontend.rfproj

## Web version

The same code runs in a web page, compiled to WebAssembly. `.github/workflows/web.yml` builds it and publishes it in GitHub Pages
together with the manual. To build it yourself you need Emscripten 4.0.7 and a Qt 6.10.2 built from source with
`-feature-wasm-exceptions -feature-wasm-jspi` (the workflow has the commands):

    <qt-wasm>/bin/qt-cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release -DQT_HOST_PATH=<desktop Qt>
    cmake --build build-web --target RF-Forge
    mkdir site && cp web/index.html build-web/{RF-Forge.js,RF-Forge.wasm,qtloader.js} site/ && cp -r docs/html site/manual
    python3 -m http.server -d site          # then open http://localhost:8000

`src/gui/Platform.*` has everything that differs from the desktop program: files, windows and the manual.

## Adding a block

Derive from `rf::Block`, declare parameters, implement `process()`; register it in
`core/BlockFactory.cpp`. The ribbon, property editor, project file, S-parameter option
and simulator pick it up automatically. A complete example is in the manual (chapter 13) and in the
Doxygen main page.

## Modelling in one paragraph

Signals are complex baseband (centre frequency + sample rate) or, for wideband systems, real
passband. Amplifiers and mixers are memoryless polynomial nonlinearities set by datasheet numbers;
noise follows the Friis model (white, added per block); filters have Butterworth magnitude and zero
phase; S-parameters are small-signal, 50 ohm. Chapter 13 of the manual lists every assumption and
its consequence. It is a behavioural system-level simulator, not a circuit simulator.

## Licence

Copyright (C) 2026-2027 Andrés Martínez-Mera

RF-Forge is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It comes without any warranty.
The full text is in [LICENSE](LICENSE).

It uses [Qt](https://www.qt.io), which is available under the GNU LGPL version 3.
