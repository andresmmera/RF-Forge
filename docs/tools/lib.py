"""Shared helpers for the documentation generator: page template, CSS, SVG figures."""
import html, math, os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'html')
PAGES = []          # (filename, title, group) in reading order, filled by build_docs.py

CSS = """
:root { --fg:#1f2933; --muted:#52606d; --bg:#ffffff; --side:#f3f6f9; --accent:#1f6feb; --line:#d9e2ec;
        --key:#e8f1ff; --try:#e9f8ee; --warn:#fff4e0; --code:#f4f6f8; }
* { box-sizing: border-box; }
body { margin:0; font:16px/1.6 -apple-system, "Segoe UI", Helvetica, Arial, sans-serif; color:var(--fg); background:var(--bg); }
nav { position:fixed; top:0; left:0; bottom:0; width:270px; overflow:auto; background:var(--side); border-right:1px solid var(--line); padding:18px 14px; font-size:14px; }
nav h1 { font-size:16px; margin:0 0 4px; } nav .sub { color:var(--muted); font-size:12px; margin-bottom:12px; }
nav .group { margin:14px 0 4px; font-weight:600; color:var(--muted); text-transform:uppercase; font-size:11px; letter-spacing:.06em; }
nav a { display:block; padding:3px 8px; color:var(--fg); text-decoration:none; border-radius:4px; }
nav a:hover { background:#e4ebf2; } nav a.current { background:var(--accent); color:#fff; }
main { margin-left:270px; max-width:960px; padding:28px 40px 80px; }
h1.title { font-size:32px; margin:0 0 6px; } p.lead { font-size:18px; color:var(--muted); margin-top:0; }
h2 { margin-top:38px; padding-top:8px; border-top:1px solid var(--line); font-size:24px; }
h3 { margin-top:26px; font-size:19px; } h4 { margin-bottom:4px; }
code, pre, kbd { font-family: "SFMono-Regular", Consolas, Menlo, monospace; font-size:.9em; }
code { background:var(--code); padding:1px 5px; border-radius:4px; }
pre { background:var(--code); padding:12px 14px; border-radius:6px; overflow:auto; border:1px solid var(--line); }
kbd { background:#fff; border:1px solid #bbb; border-bottom-width:2px; border-radius:4px; padding:0 5px; }
table { border-collapse:collapse; margin:14px 0; font-size:14.5px; width:100%; }
th, td { border:1px solid var(--line); padding:5px 9px; text-align:left; vertical-align:top; }
th { background:var(--side); } td.num, th.num { text-align:right; }
.callout { border-left:5px solid var(--accent); background:var(--key); padding:10px 16px; border-radius:0 6px 6px 0; margin:18px 0; }
.callout.try { border-color:#2da44e; background:var(--try); } .callout.warn { border-color:#d98a00; background:var(--warn); }
.callout .t { font-weight:700; display:block; margin-bottom:2px; }
figure { margin:20px 0; text-align:center; } figure img, figure svg { max-width:100%; height:auto; border:1px solid var(--line); border-radius:6px; background:#fff; }
figcaption { font-size:14px; color:var(--muted); margin-top:6px; }
.eq { text-align:center; margin:14px 0; font-family:"Cambria Math","STIX Two Math",Georgia,serif; font-size:19px; }
.pager { display:flex; justify-content:space-between; margin-top:50px; padding-top:14px; border-top:1px solid var(--line); }
.calc { border:1px solid var(--line); border-radius:8px; padding:12px 16px; margin:18px 0; background:#fafcff; }
.calc label { display:inline-block; min-width:210px; } .calc input, .calc select { width:110px; padding:3px 6px; margin:2px 0; }
.calc .out { font-weight:700; color:#0b5; } .grid2 { display:grid; grid-template-columns:1fr 1fr; gap:16px; }
@media (max-width: 900px) { nav { position:static; width:auto; border:0; } main { margin:0; padding:20px; } .grid2 { grid-template-columns:1fr; } }
@media print { nav, .pager { display:none; } main { margin:0; max-width:none; } }
"""

def esc(s): return html.escape(str(s))

def callout(kind, title, text):
    cls = {'key': '', 'try': ' try', 'warn': ' warn'}[kind]
    return '<div class="callout%s"><span class="t">%s</span>%s</div>' % (cls, esc(title), text)

def key(text, title='Key idea'): return callout('key', title, text)
def tryit(text, title='Try it in the program'): return callout('try', title, text)
def warn(text, title='Be careful'): return callout('warn', title, text)

def eq(text): return '<div class="eq">%s</div>' % text

def figure(svg_or_img, caption):
    return '<figure>%s<figcaption>%s</figcaption></figure>' % (svg_or_img, caption)

def img(name, alt=''): return '<img src="img/%s" alt="%s">' % (name, esc(alt))

def table(headers, rows, numeric=()):
    h = ''.join('<th%s>%s</th>' % (' class="num"' if i in numeric else '', c) for i, c in enumerate(headers))
    body = ''
    for r in rows:
        body += '<tr>' + ''.join('<td%s>%s</td>' % (' class="num"' if i in numeric else '', c) for i, c in enumerate(r)) + '</tr>'
    return '<table><tr>%s</tr>%s</table>' % (h, body)

def nav_html(current):
    out = ['<nav><h1>RF Spectrum Simulator</h1><div class="sub">Learn communication systems by simulating them</div>']
    group = None
    for fn, title, grp in PAGES:
        if grp != group:
            out.append('<div class="group">%s</div>' % esc(grp)); group = grp
        out.append('<a href="%s"%s>%s</a>' % (fn, ' class="current"' if fn == current else '', esc(title)))
    out.append('</nav>')
    return ''.join(out)

def write_page(filename, title, lead, body):
    idx = [p[0] for p in PAGES].index(filename)
    prev = PAGES[idx - 1] if idx > 0 else None
    nxt = PAGES[idx + 1] if idx + 1 < len(PAGES) else None
    pager = '<div class="pager"><span>%s</span><span>%s</span></div>' % (
        '&larr; <a href="%s">%s</a>' % (prev[0], esc(prev[1])) if prev else '',
        '<a href="%s">%s</a> &rarr;' % (nxt[0], esc(nxt[1])) if nxt else '')
    doc = ('<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
           '<title>%s - RF Spectrum Simulator</title><style>%s</style></head><body>%s<main><h1 class="title">%s</h1><p class="lead">%s</p>%s%s</main></body></html>'
           % (esc(title), CSS, nav_html(filename), esc(title), lead, body, pager))
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, filename), 'w', encoding='utf-8') as f:
        f.write(doc)

# ------------------------------------------------------------------------------------------------ SVG figures
COLORS = ['#1f77b4', '#d62728', '#2ca02c', '#ff7f0e', '#9467bd', '#8c564b']

def nice_ticks(lo, hi, n=6):
    span = hi - lo
    raw = span / n
    mag = 10 ** math.floor(math.log10(raw))
    step = [s for s in (1, 2, 2.5, 5, 10) if s * mag >= raw][0] * mag
    t = math.ceil(lo / step) * step
    out = []
    while t <= hi + 1e-9:
        out.append(round(t, 10)); t += step
    return out

def fmt(v):
    return ('%g' % v)

def svg_plot(series, xlabel='', ylabel='', xlim=None, ylim=None, width=680, height=380, title='',
             marks=(), hlines=(), vlines=(), logx=False):
    """series: list of dict(x=[...], y=[...], label=str, color=str, dash=bool). marks: (x, y, text)."""
    ml, mr, mt, mb = 62, 18, 30, 52
    pw, ph = width - ml - mr, height - mt - mb
    xs = [x for s in series for x in s['x']]; ys = [y for s in series for y in s['y']]
    x0, x1 = xlim or (min(xs), max(xs)); y0, y1 = ylim or (min(ys), max(ys))
    tx = (lambda x: math.log10(x)) if logx else (lambda x: x)
    X = lambda x: ml + (tx(x) - tx(x0)) / (tx(x1) - tx(x0)) * pw
    Y = lambda y: mt + ph - (y - y0) / (y1 - y0) * ph
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" font-family="Helvetica,Arial,sans-serif" font-size="12">' % (width, height, width)]
    o.append('<rect width="%d" height="%d" fill="#fff"/>' % (width, height))
    if title: o.append('<text x="%d" y="18" font-size="14" font-weight="bold" text-anchor="middle">%s</text>' % (width / 2, esc(title)))
    xt = ([10 ** k for k in range(int(math.floor(math.log10(x0))), int(math.ceil(math.log10(x1))) + 1) if x0 <= 10 ** k <= x1] if logx else nice_ticks(x0, x1))
    for t in xt:
        o.append('<line x1="%.1f" y1="%d" x2="%.1f" y2="%d" stroke="#e1e6eb"/><text x="%.1f" y="%d" text-anchor="middle">%s</text>' % (X(t), mt, X(t), mt + ph, X(t), mt + ph + 16, fmt(t)))
    for t in nice_ticks(y0, y1):
        o.append('<line x1="%d" y1="%.1f" x2="%d" y2="%.1f" stroke="#e1e6eb"/><text x="%d" y="%.1f" text-anchor="end">%s</text>' % (ml, Y(t), ml + pw, Y(t), ml - 6, Y(t) + 4, fmt(t)))
    o.append('<rect x="%d" y="%d" width="%d" height="%d" fill="none" stroke="#333"/>' % (ml, mt, pw, ph))
    for v in vlines: o.append('<line x1="%.1f" y1="%d" x2="%.1f" y2="%d" stroke="#888" stroke-dasharray="5 4"/>' % (X(v), mt, X(v), mt + ph))
    for v in hlines: o.append('<line x1="%d" y1="%.1f" x2="%d" y2="%.1f" stroke="#888" stroke-dasharray="5 4"/>' % (ml, Y(v), ml + pw, Y(v)))
    for i, s in enumerate(series):
        pts = ' '.join('%.1f,%.1f' % (X(x), Y(min(max(y, y0), y1))) for x, y in zip(s['x'], s['y']) if x0 <= x <= x1)
        c = s.get('color', COLORS[i % len(COLORS)])
        o.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="2"%s/>' % (pts, c, ' stroke-dasharray="6 4"' if s.get('dash') else ''))
    for (x, y, text) in marks:
        right = X(x) > ml + 0.55 * pw   # keep the label inside the plot
        o.append('<circle cx="%.1f" cy="%.1f" r="4.5" fill="#d62728"/><text x="%.1f" y="%.1f" fill="#d62728" text-anchor="%s">%s</text>' % (X(x), Y(y), X(x) + (-8 if right else 8), Y(y) + (18 if right else -8), 'end' if right else 'start', esc(text)))
    ly = mt + 14
    for i, s in enumerate(series):
        if s.get('label'):
            c = s.get('color', COLORS[i % len(COLORS)])
            o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="3"/><text x="%d" y="%d">%s</text>' % (ml + 10, ly - 4, ml + 34, ly - 4, c, ml + 40, ly, esc(s['label'])))
            ly += 17
    o.append('<text x="%d" y="%d" text-anchor="middle">%s</text>' % (ml + pw / 2, height - 10, esc(xlabel)))
    o.append('<text transform="translate(16,%d) rotate(-90)" text-anchor="middle">%s</text>' % (mt + ph / 2, esc(ylabel)))
    o.append('</svg>')
    return ''.join(o)

def svg_boxes(width, height, items, arrows=(), title=''):
    """items: dict(x,y,w,h,text,fill); arrows: (x1,y1,x2,y2[,label]). Simple block diagrams."""
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" font-family="Helvetica,Arial,sans-serif" font-size="12">' % (width, height, width),
         '<defs><marker id="a" markerWidth="9" markerHeight="9" refX="8" refY="4.5" orient="auto"><path d="M0,0 L9,4.5 L0,9 z" fill="#333"/></marker></defs>',
         '<rect width="%d" height="%d" fill="#fff"/>' % (width, height)]
    if title: o.append('<text x="%d" y="18" font-size="14" font-weight="bold" text-anchor="middle">%s</text>' % (width / 2, esc(title)))
    for a in arrows:
        o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#333" stroke-width="1.6" marker-end="url(#a)"/>' % a[:4])
        if len(a) > 4: o.append('<text x="%d" y="%d" text-anchor="middle" fill="#555">%s</text>' % ((a[0] + a[2]) / 2, (a[1] + a[3]) / 2 - 6, esc(a[4])))
    for it in items:
        o.append('<rect x="%d" y="%d" width="%d" height="%d" rx="6" fill="%s" stroke="#34495e"/>' % (it['x'], it['y'], it['w'], it['h'], it.get('fill', '#eef3f8')))
        lines = it['text'].split('\n')
        for k, ln in enumerate(lines):
            o.append('<text x="%d" y="%d" text-anchor="middle">%s</text>' % (it['x'] + it['w'] / 2, it['y'] + it['h'] / 2 + 4 + (k - (len(lines) - 1) / 2) * 14, esc(ln)))
    o.append('</svg>')
    return ''.join(o)

# ------------------------------------------------------------------------------------------------ models used by figures
def amp_pout_dbm(pin_dbm, gain_db=20.0, op1_dbm=20.0, oip3_dbm=31.0):
    """Output power of one tone through the amplifier polynomial (same maths as AmplifierModel)."""
    w = lambda dbm: 1e-3 * 10 ** (dbm / 10)
    iip3 = w(oip3_dbm - gain_db); ip1 = w(op1_dbm - gain_db + 1)
    c3 = -1 / iip3; k = 10 ** (-1 / 20)
    c5 = (k - 1 - c3 * ip1) / ip1 ** 2
    p = w(pin_dbm)
    # saturation: smallest positive root of 1 + 3 c3 u + 5 c5 u^2 = 0
    sat = None
    if abs(c5) < 1e-30:
        sat = -1 / (3 * c3)
    else:
        d = (3 * c3) ** 2 - 20 * c5
        if d >= 0:
            r = [(-3 * c3 - math.sqrt(d)) / (10 * c5), (-3 * c3 + math.sqrt(d)) / (10 * c5)]
            r = [x for x in r if x > 0]; sat = min(r) if r else None
    if sat is not None and p > sat: p = sat
    amp = math.sqrt(p) * (1 + c3 * p + c5 * p * p) * 10 ** (gain_db / 20)
    return 10 * math.log10(max(amp * amp, 1e-30) / 1e-3)

def fspl(d, f): return 20 * math.log10(4 * math.pi * d * f / 299792458.0)


def _agm_k(k):
    a, b = 1.0, math.sqrt(1 - k * k)
    for _ in range(40):
        a, b = (a + b) / 2, math.sqrt(a * b)
    return math.pi / (2 * a)

def _sncndn(u, m):
    a = [1.0]; c = [math.sqrt(m)]; b = math.sqrt(1 - m); n = 0
    while abs(c[-1]) > 1e-16 and n < 30:
        an = (a[-1] + b) / 2; cn = (a[-1] - b) / 2; b = math.sqrt(a[-1] * b); a.append(an); c.append(cn); n += 1
    phi = (2 ** n) * a[-1] * u
    for i in range(n, 0, -1):
        phi = (phi + math.asin(c[i] / a[i] * math.sin(phi))) / 2
    sn = math.sin(phi)
    return sn, math.cos(phi), math.sqrt(1 - m * sn * sn)

def _cheb(n, x):
    x = abs(x)
    return math.cos(n * math.acos(x)) if x <= 1 else math.cosh(min(n * math.acosh(x), 340))

def filter_gain_db(kind, n, x, rp=0.5, asb=50.0):
    """|H|^2 in dB of a low-pass prototype at normalised frequency x (same maths as dsp/FilterPrototype.cpp)."""
    if kind == 'butter':
        g = 1 / (1 + x ** (2 * n))
    elif kind == 'cheb1':
        e2 = 10 ** (rp / 10) - 1
        g = 1 / (1 + e2 * _cheb(n, x) ** 2)
    elif kind == 'cheb2':
        if x < 1e-9:
            return 0.0
        e2 = 1 / (10 ** (asb / 10) - 1)
        a = e2 * _cheb(n, 1 / x) ** 2
        g = a / (1 + a)
    else:
        eps = math.sqrt(10 ** (rp / 10) - 1)
        k1 = eps / math.sqrt(10 ** (asb / 10) - 1)
        nome = lambda k: math.exp(-math.pi * _agm_k(math.sqrt(1 - k * k)) / _agm_k(k))
        q = nome(k1) ** (1.0 / n)
        th2 = 2 * q ** 0.25 * sum(q ** (m * (m + 1)) for m in range(12))
        th3 = 1 + 2 * sum(q ** (m * m) for m in range(1, 12))
        k = (th2 / th3) ** 2
        xs = 1 / k
        K = _agm_k(k)
        z = []
        for i in range(1, n // 2 + 1):
            sn, cn, dn = _sncndn((2 * i - 1) / n * K, k * k)
            z.append(cn / dn)
        def R(v):
            r = v if n % 2 else 1.0
            for zi in z:
                r *= (v * v - zi * zi) / (v * v - xs * xs / (zi * zi) + 1e-300)
            return r
        r0 = 1 / abs(R(1.0))
        g = 1 / (1 + eps ** 2 * (r0 * R(x)) ** 2)
    return 10 * math.log10(max(g, 1e-30))
