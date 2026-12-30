#!/usr/bin/env python3
"""Generates the HTML documentation in docs/html and the example pages in examples/html.  Run:  python3 docs/tools/build_docs.py
Regenerate docs/blocks.json first when blocks changed:  ./build/dump_blocks > docs/blocks.json"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
import examples, pages_a, pages_b, pages_c

CHAPTERS = [
    ('index.html', 'Welcome', 'Start', pages_a.index),
    ('01-getting-started.html', '1. Getting started', 'Using the program', pages_a.getting_started),
    ('02-units-and-conventions.html', '2. Units and conventions', 'Fundamentals', pages_a.units),
    ('03-signals-and-spectrum.html', '3. Signals and spectrum', 'Fundamentals', pages_a.signals),
    ('04-modulation-ofdm.html', '4. Modulation, OFDM, ACLR', 'Fundamentals', pages_a.modulation),
    ('05-amplifiers-nonlinearity.html', '5. Amplifiers and nonlinearity', 'Building blocks', pages_a.amplifiers),
    ('06-noise.html', '6. Noise and sensitivity', 'Building blocks', pages_b.noise),
    ('07-filters-and-passives.html', '7. Filters and passives', 'Building blocks', pages_b.filters),
    ('08-frequency-conversion.html', '8. Frequency conversion', 'Building blocks', pages_b.conversion),
    ('09-antennas-propagation.html', '9. Antennas and propagation', 'Systems', pages_b.propagation),
    ('10-s-parameters.html', '10. S-parameters and the VNA', 'Systems', pages_b.sparams),
    ('11-examples.html', '11. Guided examples', 'Practice', pages_c.examples),
    ('12-block-reference.html', '12. Block reference', 'Reference', pages_c.blockref),
    ('13-internals-and-limits.html', '13. Internals, limits, extending', 'Reference', pages_c.internals),
    ('14-glossary.html', '14. Glossary and reading', 'Reference', pages_c.glossary),
]
TITLES = {c[0]: c[1] for c in CHAPTERS}
for fn, title, group, _ in CHAPTERS:
    lib.PAGES.append((fn, title, group))
for fn, title, group, fn_build in CHAPTERS:
    lead, body = fn_build()
    lib.write_page(fn, 'RF-Forge' if fn == 'index.html' else title, lead, body)
print('wrote %d pages to %s' % (len(CHAPTERS), os.path.abspath(lib.OUT)))
count = examples.write_pages({int(fn[:2]): (fn, title) for fn, title, _, _ in CHAPTERS if fn[:2].isdigit()})
print('wrote %d pages to %s' % (count, os.path.join(os.path.abspath(examples.ROOT), 'html')))
