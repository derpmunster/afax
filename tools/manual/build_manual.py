"""Builds the ÄfÄX manual from docs/manual and the plugin's own data.

Usage: python3 build_manual.py <dump.json> <version> <docs/manual dir> <out dir>

<dump.json> comes from the afax_manual_dump tool (every parameter and factory preset,
read from the real processor). Writes to <out dir>:
  AFAX_Manual.md / .html, AFAX_Preset_Reference.md / .html, AFAX_QuickStart.html
Render the .html files to PDF with pdf.js. Needs the "markdown" package.
"""
import json, os, re, sys, pathlib
import markdown

dump_path, version, docs, out = sys.argv[1:5]
d = json.load(open(dump_path, encoding='utf-8'))
P = {p['id']: p for p in d['params']}
U = {u['id']: u for u in d['ui']}
KEYS = list(dict.fromkeys(u['id'].split('.')[0] for u in d['ui']))  # the effects, in the plugin's order
fxnames = P['effect']['choices'].split('|')
assert len(fxnames) == len(KEYS), 'the effect menu and the controls disagree'
short = [n.split(' (')[0] for n in fxnames]
counts = [sum(1 for x in d['presets'] if x['fx'] == k) for k in KEYS]

# "Every control in one sentence": the tooltips, straight from the plugin. Numbered bands that
# read the same are listed once.
def controls():
    out = ["## 9. Every Control in One Sentence", "",
           "The same words you see when you hold the pointer over a control. **S** marks the ones in the Simple view.", ""]
    for i, k in enumerate(KEYS):
        out += [f"### {fxnames[i]}", "", "| Control | | What it does |", "|---|---|---|"]
        seen = set()
        for u in d['ui']:
            if not u['id'].startswith(k + '.'):
                continue
            label = u['label']
            if k in ('iikuu', 'masteri') and re.match(r'%s\.b\d' % k, u['id']):
                name = re.sub(r'^b\d', '', u['id'].split('.')[1])
                if name in seen:
                    continue
                seen.add(name)
                label = 'Each band: ' + {'on': 'On', 'type': 'Type', 'freq': 'Freq', 'gain': 'Gain', 'q': 'Q', 'slope': 'Slope', 'route': 'Stereo',
                                         'dynthr': 'Dyn Thresh', 'dynrange': 'Dyn Range', 'ms': 'Channels'}[name]
            elif u['group'] and k in ('masteri', 'suodatin') and u['group'] != 'Main':
                label = f"{u['group']}: {label}"
            out.append(f"| {label} | {'S' if u['simple'] and not label.startswith('Each band') else ''} | {u['help']} |")
        out.append("")
    return "\n".join(out)

values = {
    'CONTROLS': controls(),
    'VERSION': version,
    'PRESETS': str(len(d['presets'])),
    'STACKS': str(len(d['stacks'])),
    'PARAMS': str(len(d['params'])),
    'EFFECT_PARAMS': str(len(d['ui'])),
    'GLOBAL_PARAMS': str(len(d['params']) - len(d['ui'])),
    'EFFECTS': str(len(KEYS)),
    'MIX_PRESETS': str(sum(1 for x in d['presets'] if any(n == 'mix' for n, _ in x['v']))),
    'PRESET_FAMILIES': ' · '.join(f"{n} {c}" for n, c in zip(short, counts)),
}

def fill(text):
    for k, v in values.items():
        text = text.replace('{{' + k + '}}', v)
    return text

def num(v):
    return ('%.4f' % v).rstrip('0').rstrip('.')

def unit_of(p):
    t = p['defText']
    for suf, u in [('kHz', ' Hz'), ('Hz', ' Hz'), ('dB', ' dB'), (' ms', ' ms'), (' s', ' s'), ('%', ' %'),
                   (' st', ' st'), (' bit', ' bit'), (':1', ':1'), ('x', 'x')]:
        if t.endswith(suf):
            return ' ms' if u == ' s' and 'ms' in p['minText'] + p['maxText'] else u
    return ''

def motion(name, v):
    p = P[name]
    if name == 'motion':
        return 'Motion = ' + ('On' if v > 0.5 else 'Off')
    if name == 'motion_target':
        return 'Motion moves ' + U[d['targets'][int(round(v))]]['label']
    if p['choices']:
        return f"{p['name']} = {p['choices'].split('|')[int(round(v))]} ({num(v)})"
    return f"{p['name']} = {num(v)}{unit_of(p)}"

def fmt(key, name, v):
    if name == 'mix':
        return f"Mix {num(v)} %"
    if name.startswith('motion'):
        return motion(name, v)
    p = P[f"{key}.{name}"]
    label = U[p['id']]['label']
    if p['choices']:
        return f"{label} = {p['choices'].split('|')[int(round(v))]} ({num(v)})"
    if p['min'] == 0 and p['max'] == 1 and p['defText'] in ('On', 'Off'):
        return f"{label} = {'On' if v > 0.5 else 'Off'} ({num(v)})"
    return f"{label} = {num(v)}{unit_of(p)}"

# Preset Reference, straight from the factory preset table.
ref = ["# ÄfÄX Factory Preset Reference", "",
       f"Every factory preset in ÄfÄX v{version}, with its values copied straight from the plugin (`src/Presets.cpp`). Nothing here is rounded or invented.", "",
       "**How to read it.** Each preset lists only the controls it changes. When you load a preset, ÄfÄX first resets every control of that effect to its default, then applies these values, so anything not listed sits at its default (see the manual's parameter tables). Mix goes to 100 % unless the preset lists a Mix value, Amount always goes to 100 %, and Motion is off unless the preset lists it. Input and Output are left as they are. Choice controls show the item name with its index in parentheses, the way the code stores it. Switches show On (1) or Off (0). Units are the ones on the knob: dB, Hz, ms, %, st (semitones), s.", "",
       "Preset names follow the pattern **Source: Job**, so the part before the colon tells you what to put it on.", "",
       "## Contents", ""]
ref += [f"{i + 1}. {fxnames[i]} ({counts[i]} presets)" for i in range(len(KEYS))]
ref += [f"{len(KEYS) + 1}. Stacks ({len(d['stacks'])} chains)", ""]
for i, k in enumerate(KEYS):
    ref += [f"## {i + 1}. {fxnames[i]}", "", f"{counts[i]} presets. Key `{k}`.", ""]
    for x in d['presets']:
        if x['fx'] == k:
            vals = "; ".join(fmt(k, n, v) for n, v in x['v']) or "all defaults"
            ref.append(f"- **{x['name']}**: {vals}")
    ref.append("")

ref += [f"## {len(KEYS) + 1}. Stacks", "",
        "Ready-made chains, in the **Stacks** menu. Each is a row of the presets above, in the order the sound goes through them. The last effect's Output is set so that the chain is about as loud as the dry sound.", ""]
for x in d['stacks']:
    ref.append(f"- **{x['name']}**: " + " → ".join(f"{fxnames[KEYS.index(k)].split(' (')[0]} › {n}" for k, n in x['steps']))
ref.append("")

CSS = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'manual.css'), encoding='utf-8').read()

# The plugin's own typeface and pictures, straight from the repository.
ROOT = pathlib.Path(__file__).resolve().parents[2]
FONTS = ''.join(f"@font-face {{ font-family:'IBM Plex Sans Condensed'; font-weight:{weight}; src:url('{(ROOT / 'assets/fonts' / f'IBMPlexSansCondensed-{name}.ttf').as_uri()}'); }}\n"
                for name, weight in (('Regular', 400), ('Medium', 500), ('SemiBold', 600)))
CSS = FONTS + CSS

def to_html(md_text, title, extra_class):
    body = markdown.markdown(md_text, extensions=['tables', 'fenced_code', 'sane_lists'])
    body = body.replace('<blockquote>', '<blockquote class="try">')
    return (f"<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'><title>{title}</title>"
            f"<style>{CSS}</style></head><body class='{extra_class}'>{body}</body></html>")

os.makedirs(out, exist_ok=True)
manual_md = fill(open(os.path.join(docs, 'AFAX_Manual.md'), encoding='utf-8').read())
ref_md = "\n".join(ref)
files = {
    'AFAX_Manual.md': manual_md,
    'AFAX_Manual.html': to_html(manual_md, 'ÄfÄX User Manual', 'manual'),
    'AFAX_Preset_Reference.md': ref_md,
    'AFAX_Preset_Reference.html': to_html(ref_md, 'ÄfÄX Factory Preset Reference', 'ref'),
    'AFAX_QuickStart.html': fill(open(os.path.join(docs, 'AFAX_QuickStart.html'), encoding='utf-8').read())
        .replace('/*FONTS*/', FONTS).replace('{{GALLERY}}', (ROOT / 'docs/gallery').as_uri()),
}
for name, text in files.items():
    with open(os.path.join(out, name), 'w', encoding='utf-8') as f:
        f.write(text)
left = [n for n, t in files.items() if '{{' in t]
if left:
    sys.exit(f"Unfilled placeholders in {left}")
print(f"Manual v{version}: {values['PRESETS']} presets, {values['PARAMS']} parameters -> {out}")
