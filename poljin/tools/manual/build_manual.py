#!/usr/bin/env python3
"""Builds Poljin's Quick Start, manual and Boards Reference as HTML. The way it works is ÄfÄX's (tools/manual/build_manual.py).

Usage: python3 build_manual.py <folder> <out folder>

<folder> is what poljin_manual_dump wrote: manual-data.json and pictures/. The texts come from docs/manual/. Everything the program
knows (names, order, defaults, menus, numbers, boards, pictures) comes from the dump. The build stops if a pedal, knob, mode, amp,
cabinet, microphone, quick knob, category or board has no text, or if a text belongs to nothing that is there.

Each HTML file holds its pictures and its letters. pdf.js makes the PDFs of them. Needs the "markdown" package.
"""
import base64, html, json, pathlib, re, sys
import markdown

HERE = pathlib.Path(__file__).resolve().parent
POLJIN = HERE.parents[1]
DOCS = POLJIN / 'docs/manual'

wrong = []


def miss(words):
    wrong.append(words)


def read(name):
    return (DOCS / name).read_text(encoding='utf-8')


# ---------------------------------------------------------------- sources
def without_notes(text):
    """Takes out what is written for whoever edits the file, the license gap among it."""
    return re.sub(r'<!--.*?-->\n?', '', text, flags=re.S)


def choose(text, name, yes):
    """<!-- if name --> this <!-- else --> or that <!-- end -->"""
    return re.sub(r'<!-- if %s -->\n(.*?)<!-- else -->\n(.*?)<!-- end -->\n' % re.escape(name), lambda m: m[1 if yes else 2], text, flags=re.S)


def lines(text, where):
    """- Name: words. In their order."""
    found = {}
    for line in text.splitlines():
        if m := re.match(r'- (.+?): (.+)$', line):
            if m[1] in found:
                miss(f'{where}: "{m[1]}" is there twice')
            found[m[1]] = m[2]
    return found


def sections(text, mark):
    parts = re.split(r'^%s (.+)$' % mark, text, flags=re.M)
    return parts[0], dict(zip(parts[1::2], parts[2::2]))


def match(texts, names, where):
    """Every name has its words, and all words belong to a name. "*" stands for the names that aren't there."""
    out = {}
    for n in names:
        if n in texts or '*' in texts:
            out[n] = texts.get(n, texts.get('*'))
        else:
            miss(f'{where}: "{n}" has no text')
    for n in texts:
        if n != '*' and n not in names:
            miss(f'{where}: there is a text for "{n}", which Poljin doesn\'t have')
    return out


def table(head, rows, kind=''):
    cells = lambda tag, row: ''.join(f'<{tag}>{inline(c)}</{tag}>' for c in row)
    top = f'<thead><tr>{cells("th", head)}</tr></thead>' if head else ''
    return f'<table class="{kind}">{top}<tbody>' + ''.join(f'<tr>{cells("td", r)}</tr>' for r in rows) + '</tbody></table>'


def inline(text):
    """Markdown in one line."""
    out = markdown.markdown(text)
    return out[3:-4] if out.startswith('<p>') and out.count('<p>') == 1 else out


def spoken(names):
    return names[0] if len(names) == 1 else ', '.join(names[:-1]) + ' and ' + names[-1]


# ---------------------------------------------------------------- the pedals
def pedals(d):
    _, texts = sections(without_notes(read('PEDALS.md')), '##')
    match(texts, [p['id'] for p in d['pedals']], 'PEDALS.md')
    out = []
    for p in d['pedals']:
        if p['id'] not in texts:
            continue
        where = f'PEDALS.md, {p["name"]}'
        text = texts[p['id']]
        tip = re.search(r'^Tip: (.+)$', text, flags=re.M)
        if not tip:
            miss(f'{where}: no tip')
        head, menus = sections(re.sub(r'^Tip: .+$', '', text, flags=re.M), '###')
        about = head.split('\n- ')[0].strip()
        if not about:
            miss(f'{where}: no words of what it is')
        knobs = match(lines(head, where), [k['name'] for k in p['knobs']], where)
        body = table(['Knob', 'What it does', 'At first'], [[f'**{k["name"]}**', knobs.get(k['name'], ''), k['def']] for k in p['knobs']], 'knobs')
        match(menus, [m['name'] for m in p['menus']], f'{where}, menus')
        for m in p['menus']:
            places = match(lines(menus.get(m['name'], ''), where), m['places'], f'{where}, {m["name"]}')
            named = lines(menus.get(m['name'], ''), where)
            rows = [[f'**{n}**', w] for n, w in places.items() if n in named]
            others = [n for n in places if n not in named]
            if others:
                rows.append(['**The rest**', named.get('*', '') + ' ' + ', '.join(others) + '.'])
            body += table([m['name'], ''], rows, 'modes')
        body += f'<blockquote><p>{inline(tip[1] if tip else "")}</p></blockquote>'
        out.append(f'<section class="pedal"><h3 id="{p["id"]}">{p["name"]} <small>{html.escape(p["kind"])}</small></h3>'
                   f'<div class="beside"><img class="tile" src="pic:pedal-{p["id"]}" alt="{p["name"]}"><div>{markdown.markdown(about)}{body}</div></div></section>')
    return '\n'.join(out)


# ---------------------------------------------------------------- the boards
def moves(words, name):
    """What the window says of a quick knob, shorter."""
    if 'nothing to move' in words:
        return '–'
    if m := re.match(r'Moves (.+), and turns down (.+)$', words):
        return f'{m[1]}. Down: {m[2]}'
    if m := re.match(r'Moves (.+)$', words):
        return m[1]
    if m := re.match(r'Turns down (.+)$', words):
        return f'Down: {m[1]}'
    miss(f'What {name} moves is said in a new way: "{words}"')
    return words


def chain(b):
    out = []
    for i in range(len(b['pedals']) + 1):
        if i == b['before']:
            if b['amp']:
                out.append(f'<b>Amp</b> ({b["amp"]})')
            if b['cabinet']:
                mic = '' if b['cabinet'] == 'Own cabinet' else ', ' + b['mic'] + (f' and {b["mic2"]}' if b['mic2'] else '')
                out.append(f'<b>Cabinet</b> ({b["cabinet"]}{mic})')
        if i < len(b['pedals']):
            p = b['pedals'][i]
            extra = ', '.join([m for m in p['modes']] + ([] if p['on'] else ['off']))
            out.append(f'<b>{html.escape(p["name"])}</b>' + (f' ({html.escape(extra)})' if extra else ''))
    return ' → '.join(f'<span>{o}</span>' for o in out)


def boards(d, quick):
    texts = match(lines(read('BOARDS.md').split('<!-- categories -->')[1], 'BOARDS.md'), d['categories'], 'BOARDS.md')
    out = []
    for c in d['categories']:
        mine = [b for b in d['boards'] if b['category'] == c]
        if not mine:
            miss(f'The category {c} has no board')
        out.append(f'<h2 id="{anchor(c)}">{c} <small>{len(mine)} boards</small></h2><p>{inline(texts.get(c, ""))}</p>')
        for b in mine:
            if not b['use'].strip():
                miss(f'The board {b["name"]} doesn\'t say what it is for')
            rows = ''.join(f'<div><dt>{q}</dt><dd>{html.escape(moves(m["words"], q))}</dd></div>' for q, m in zip(quick, b['quick']))
            out.append(f'<section class="board"><h3>{html.escape(b["name"])}</h3><p class="use">{html.escape(b["use"])}</p>'
                       f'<p class="chain">{chain(b)}</p><dl>{rows}</dl></section>')
    if stray := {b['category'] for b in d['boards']} - set(d['categories']):
        miss(f'Boards in a category that isn\'t there: {stray}')
    return '\n'.join(out)


# ---------------------------------------------------------------- the pages
def anchor(words):
    return re.sub(r'[^a-z0-9]+', '-', re.sub(r'<.*?>', '', words).lower()).strip('-')


def data_uri(path, kind):
    return f'data:{kind};base64,' + base64.b64encode(path.read_bytes()).decode()


def page(source, title, kind, values, pictures):
    text = source
    for name, value in values.items():
        text = text.replace('{{' + name + '}}', value)
    text = re.sub(r'^!\[(.+?)\]\((.+?)\)$', r'<figure class="\2"><img src="pic:\2" alt="\1"><figcaption>\1</figcaption></figure>', text, flags=re.M)
    body = markdown.markdown(text, extensions=['tables', 'sane_lists', 'md_in_html'])
    heads = []

    def head(m):
        name = anchor(m[1])
        heads.append((name, re.sub(r' <small>.*', '', m[1])))
        return f'<h2 id="{name}">{m[1]}</h2>'
    body = re.sub(r'<h2(?: id=".*?")?>(.*?)</h2>', head, body)
    contents = '<nav class="contents"><ul>' + ''.join(f'<li><a href="#{a}">{t}</a></li>' for a, t in heads) + '</ul></nav>'
    body = body.replace('<p>{{CONTENTS}}</p>', contents)
    body = re.sub(r"(?<=\w)'(?=\w)", '’', body)

    def picture(m):
        file = pictures / (m[1] + '.jpg')
        if not file.exists():
            miss(f'{title}: no picture "{m[1]}"')
            return 'src=""'
        return f'src="{data_uri(file, "image/jpeg")}"'
    body = re.sub(r'src="pic:(.+?)"', picture, body)
    fonts = ''.join(f'@font-face {{ font-family: Inter; font-weight: {w}; src: url({data_uri(POLJIN / f"src/ui/fonts/Inter-{n}-subset.otf", "font/otf")}); }}\n'
                    for w, n in ((500, 'Medium'), (600, 'SemiBold')))
    css = (HERE / 'manual.css').read_text(encoding='utf-8')
    visible = re.sub(r'data:[^")]+', '', body)
    for left in re.findall(r'\{\{.*?\}\}', visible):
        miss(f'{title}: {left} is not filled in')
    if re.search('github', visible, flags=re.I):
        miss(f'{title}: a link to GitHub')
    return (f'<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
            f'<title>{title}</title><style>\n{fonts}{css}</style></head>\n<body class="{kind}">\n{body}\n</body></html>\n')


def credits():
    """Whatever docs/LICENSES.md says Poljin is made of is in the manual too, with its version."""
    manual = read('MANUAL.md').split('## Credits')[1]
    listed = (POLJIN / 'docs/LICENSES.md').read_text(encoding='utf-8').split('\n\n')[1]
    for row in listed.splitlines()[2:]:
        name, _, its = [c.strip() for c in row.strip('|').split('|')][:3]
        if its == "Eetu's own":
            continue
        name = re.split(r' and what | [0-9a-f]{7}$|, ', name)[0]
        if name not in manual:
            miss(f'MANUAL.md, Credits: "{name}" is in docs/LICENSES.md and not in the manual')


def main(folder, out):
    folder, out = pathlib.Path(folder), pathlib.Path(out)
    d = json.loads((folder / 'manual-data.json').read_text(encoding='utf-8'))
    _, parts = sections(without_notes(read('PARTS.md')), '##')
    part = lambda name, names: match(lines(parts.get(name, ''), f'PARTS.md, {name}'), names, f'PARTS.md, {name}')
    listed = lambda texts: table([], [[f'**{n}**', w] for n, w in texts.items()], 'names')
    offered = lambda menu: [p['name'] for p in d[menu] if p['ready']]
    params = {p['id']: p for p in d['params']}
    quick = [params['quick_' + q]['name'] for q in ('drive', 'body', 'bite', 'motion', 'space')]
    knobs = [params['amp_' + k]['name'].removeprefix('Amp ') for k in ('gain', 'master', 'bass', 'middle', 'treble', 'presence', 'sag')]
    says = part('Quick knobs', quick)

    def usual(moved):
        up, down = [m['name'] for m in moved if m['up']], [m['name'] for m in moved if not m['up']]
        return spoken(up) + (f'. Down: {spoken(down)}' if down else '')
    drivers = d['app']['drivers']
    whole = lambda x: str(int(x)) if x == int(x) else str(x)
    values = {
        'VERSION': d['version'], 'BOARDS': str(len(d['boards'])), 'PEDALS': str(len(d['pedals'])), 'NUMCATEGORIES': str(len(d['categories'])),
        'MOST': str(d['mostPedals']), 'VERSIONS': str(d['versions']), 'INPUT_DB': whole(d['mostInputDb']), 'OWNCAB_MS': str(d['ownCabinetMs']),
        'OWNAMP_KEPT': str(d['ownAmpKeptMb']), 'OWNAMP_MOST': str(d['ownAmpMostMb']), 'PARAMS': str(d['numParams']),
        'LATENCY': str(d['latency48']), 'LATENCY_MS': str(d['latency48'] * 1000 // 48000 + 1),
        'SUFFIX': d['app']['suffix'], 'BOARD_END': d['boardEnd'], 'OWN_CATEGORY': d['usualCategory'],
        'DRIVER_SHORT': drivers[0], 'DRIVER_SHORTEST_NAME': drivers[-1].split(' (')[0],
        'AMP_USUAL': params['amp_model']['def'], 'CABINET_USUAL': params['cab_model']['def'],
        'AMPS': listed(part('Amps', offered('amps'))), 'AMP_KNOBS': listed(part('Amp knobs', knobs)),
        'CABINETS': listed(part('Cabinets', offered('cabinets'))), 'MICS': listed(part('Microphones', offered('mics'))),
        'QUICK_USUAL': table(['Quick knob', 'Turn it up', 'What it usually moves'], [[f'**{q}**', says.get(q, ''), usual(m)] for q, m in zip(quick, d['usual'])]),
        'QUICK_SHORT': listed(says), 'PEDALS_TEXT': pedals(d),
        'NOT_READY': '\n'.join(f'- **The {a["name"]} amp.** It isn\'t in the list yet.' for a in d['amps'] if not a['ready']),
    }
    credits()
    mac = (POLJIN / 'installer/macos').exists()
    if not mac:
        print('Note: there is no installer for the Mac in installer/macos, so the pages say how to copy the files by hand.')
    source = lambda name: without_notes(choose(read(name), 'mac-installer', mac))
    pages = {
        'Poljin-Quick-Start': page(source('QUICKSTART.md'), 'Poljin Quick Start', 'quick', values, folder / 'pictures'),
        'Poljin-Manual': page(source('MANUAL.md'), 'Poljin Manual', 'manual', values, folder / 'pictures'),
        'Poljin-Boards-Reference': page(without_notes(read('BOARDS.md').split('<!-- categories -->')[0]) + '\n' + boards(d, quick), 'Poljin Boards Reference', 'boards',
                                        values, folder / 'pictures'),
    }
    if wrong:
        sys.exit('The manual can\'t be built:\n' + '\n'.join('  ' + w for w in dict.fromkeys(wrong)))
    out.mkdir(parents=True, exist_ok=True)
    for name, text in pages.items():
        (out / (name + '.html')).write_text(text, encoding='utf-8')
    print(f'Poljin {d["version"]}: {len(d["pedals"])} pedals, {len(d["boards"])} boards -> {out}')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
