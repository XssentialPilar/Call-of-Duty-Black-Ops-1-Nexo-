"""Verify the isolated BO1 menu-languages run. Usage in tools/qa/menu_sweep.md."""
import argparse
import csv
import json
from pathlib import Path
import re
import struct

import audit_menu_catalog as menus


LOCALES = {19: 'es-419', 1: 'fr', 3: 'de', 5: 'it', 8: 'ru', 9: 'pl', 10: 'ko', 11: 'ja',
           14: 'pt-BR', 15: 'tr', 16: 'nl', 17: 'uk', 18: 'zh-CN'}
SCREENS = set("""blackout_3d_tv briefing credits default_menu dummy_menu
first_time_blackout_3d_tv first_time_safe_area_adjust fullscreen_error
levels_unlock lobby_leaderboard main main_setup match_performance_gametypes_list
match_performance_histogram menu_fileshare_aar_loading menu_fileshare_aar_wager_loading
menu_game_mode_upload_confirm menu_screenshot menu_toast_popup openblops_bot_settings
overheadmap pausedbkgnd popup_connectingtodwhandler popup_gettinglb
recent_performance_histogram server_browser_main systemlink_warning systemlink_warning_coop
uiblur zombietron_pausedbkgnd""".split())
# The game uses a virtual 640x480 canvas. These are width budgets for free
# anchors, not invented box sizes. The two mouse hints are 200 units apart.
BUDGET = dict(MENU_MENU_COULDNT_BE_FOUND=620, PLATFORM_SAFE_AREA_ADJUST_HORIZONTAL=448,
              PLATFORM_SAFE_AREA_ADJUST_VERTICAL=448, PLATFORM_CONTINUE=448,
              PLATFORM_SAFEAREA_INSTRUCTIONS=530, MENU_DOWNLOADING=600,
              PLATFORM_BACK=110, PLATFORM_DEMO_RATE_SCREENSHOT=165,
              PLATFORM_DEMO_SEERATING=165, PATCH_SCREENSHOT_PAN=188,
              PATCH_SCREENSHOT_ZOOM=188, MENU_FILESHARE_REPLACECONFIRM=234)


def require(condition, error):
    if not condition:
        raise ValueError(error)


def read_log(root, engine, pid, strict):
    lines = (root / f'puente-{engine}.log').read_text(encoding='utf-8', errors='replace').splitlines()
    lines = [l.split(' ', 2)[2] for l in lines if l.startswith(f'{pid} ')]
    require(lines.count('Menu language sweep PASS') == 1, (pid, 'incomplete run'))
    require(not any('Menu overflow ' in l or re.search(r'overflow=[1-9]', l) for l in lines),
            (pid, 'live overflow'))
    modes = set(re.findall(r'D3D9 .+?size=(\d+x\d+)', '\n'.join(lines)))
    require(len(modes) == 1, (pid, modes))
    result, hints, actions, captions = {}, {}, {}, {}
    for line in lines:
        m = re.fullmatch(r'Probe result (\d+) (\w+) painted=([01]) items=(\d+) texts=(\d+)', line)
        if m:
            key = int(m[1]), m[2]
            require(key not in result, (pid, key, 'duplicate'))
            result[key] = tuple(map(int, m.groups()[2:]))
        m = re.fullmatch(r'Probe hints (\d+) (\w+) count=(\d+)', line)
        if m:
            hints[int(m[1]), m[2]] = int(m[3])
        m = re.fullmatch(r'Probe dialogue (\d+) from=(-?\d+) to=(-?\d+)', line)
        if m:
            idx, old, new = map(int, m.groups())
            require(idx in LOCALES and idx not in captions and new < old, (pid, 'calibration', line))
            captions[idx] = old, new
        m = re.fullmatch(r'Probe action (\d+) row=(\d+) col=(\d+) span=([\d.]+) scale=([\d.]+) width=(\d+)', line)
        if m:
            idx, row, col = map(int, m.groups()[:3])
            span, scale, width = map(float, m.groups()[3:])
            group = actions.setdefault(idx, {})
            require(idx in LOCALES and row not in group and 0 < width <= span - 6 and scale > 0,
                    (pid, 'replacement action', line))
            group[row] = (col, scale)
    if strict:
        if engine == 'sp':
            require(captions.keys() == LOCALES.keys(), (pid, 'missing dialogue', captions.keys()))
        else:
            require(actions.keys() == LOCALES.keys(), (pid, 'missing confirmation', actions.keys()))
            for idx, rows in actions.items():
                require(rows.keys() == {0, 1} and rows[0] == rows[1],
                        (pid, LOCALES[idx], 'confirmation column or scale', rows))
    return modes.pop(), result, hints


def check_values(paths, table):
    wrong, labels, graphics = set(), {}, {}
    play = {"menu_xboxlive": set(), "live_flyout": set()}
    for path in paths:
        with path.open(encoding='utf-8') as f:
            for row in csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE):
                raw, value = row['key'], row['text']
                if row['menu'] == 'options_graphics' and row['kind'] == 'choice':
                    graphics.setdefault((path.name, row['item']), []).append(raw)
                if row['menu'] in play and raw:
                    play[row['menu']].add(raw)
                    if raw == 'JOIN BY LINK' and value != table['#JOIN BY LINK']:
                        wrong.add(row['menu'] + ':join translation')
                if not raw.startswith('@'):
                    continue
                key = raw[1:].upper()
                if key not in table:
                    continue
                if re.sub(r'[\x00-\x1f]', ' ', table[key]) != value:
                    wrong.add(key)
                if row['menu'] in SCREENS:
                    width = float(row['width'])
                    labels[key] = max(labels.get(key, 0), width)
    # Exercise the actual replacement entries, not the original stock actions.
    for menu, actual in play.items():
        expected = {'JOIN BY LINK', '@OPENBLOPS_HOST_MATCH'}
        expected.add('@OPENBLOPS_OFFLINE_MATCH' if menu == 'live_flyout' else '@OPENBLOPS_SERVER_BROWSER')
        stale = {'@MENU_RANKED_MATCH_CAPS', '@MPUI_WAGER_MATCH_CAPS', '@MPUI_CUSTOM_MATCH_CAPS'}
        for raw in (expected - actual) | (stale & actual):
            wrong.add(menu + ':' + raw)
    required = [table['#'+k] for k in ('OFF', 'LOW', 'MEDIUM', 'HIGH')]
    aa = [table['#'+k] for k in ('LOW (SMAA 1x)', 'MEDIUM (SMAA T2x)',
                                'HIGH (SMAA S2x)', 'ULTRA (SMAA 4x)')]
    for path in paths:
        choices = [v for (name, _), v in graphics.items() if name == path.name]
        # Only the story image has already populated the extension rows
        # at startup. MP can defer their creation until Graphics opens.
        if path != paths[0] and not any(any(not s.startswith('@') for s in row) for row in choices):
            continue
        if required not in choices:
            wrong.add(path.name + ':motion blur')
        lists = [[v for v in row if '(SMAA ' in v] for row in choices]
        if not any(lists) or any(v != aa[:len(v)] for v in lists):
            wrong.add(path.name + ':SMAA')
    require(labels.keys() == BUDGET.keys(), ('unexpected fixed key set', labels.keys() ^ BUDGET.keys()))
    return labels, sorted(wrong)


def check_picture(path, mode):
    with path.open('rb') as handle:
        header = handle.read(24)
    require(header[:8] == b'\x89PNG\r\n\x1a\n' and
            '%dx%d' % struct.unpack('>II', header[16:]) == mode, path)


def run(root, pairs, output, strict):
    tables = {tag: menus.source.load(menus.source.SOURCE / (tag + '.json')) for tag in LOCALES.values()}
    matrix, totals, issues, modes = [], [], [], set()
    for sp, mp in pairs:
        logs = {p: read_log(root, typ, p, strict) for p, typ in ((sp, 'sp'), (mp, 'mp'))}
        mode = logs[sp][0]
        require(logs[mp][0] == mode and mode not in modes, ('resolution', mode))
        modes.add(mode)
        for index, tag in LOCALES.items():
            paths = [root / f'language-{pid}-{index:02d}.tsv' for pid in (sp, mp)]
            info = menus.audit(paths, tag, tables)
            labels, wrong = check_values(paths, tables[tag])
            checks = {k: info[k] for k in ('missing', 'overflow', 'candidate_overflow', 'collisions',
                                           'inspect_literals', 'inspect_operands', 'inspect_small')}
            checks['mismatch'] = wrong
            if strict:
                require(info['shared_cells'] and info['baselines'] and info['paired_rows'],
                        (tag, 'missing layout probes'))
            checks['anchor'] = [k for k, w in labels.items() if not 0 < w <= BUDGET[k]]
            seen, pictures, painted, with_text, manual = set(), 0, 0, 0, 0
            for pid, (res, records, hints) in logs.items():
                found = {n for i, n in records if i == index}
                catalog = paths[0] if pid == sp else paths[1]
                registered = {n for n in SCREENS if catalog.name in
                              info['detail'].get(n, {}).get('files', [])}
                require(found == registered, (pid, tag, found ^ registered))
                for n in sorted(found):
                    is_drawn, items, texts = records[index, n]
                    extra = hints.get((index, n), 0)
                    expected = {'default_menu': 1, 'first_time_safe_area_adjust': 4,
                                'menu_game_mode_upload_confirm': 1}.get(n, 0)
                    if n == 'popup_gettinglb' and pid == sp:
                        expected = 1
                    require(texts >= expected, (pid, tag, n, 'missing paint calls'))
                    if n == 'menu_screenshot':
                        require(texts >= 2 or extra == 2, (pid, tag, 'missing mouse hints'))
                    image = root / f'menu-{pid}-probe-{index:02d}-{n}.png'
                    if is_drawn and (texts or extra or index == 19):
                        check_picture(image, res)
                        pictures += 1
                    seen.add(n)
                    painted += is_drawn
                    with_text += int(texts > 0)
                    manual += int(extra > 0)
                    keys = info['detail'][n]['keys']
                    matrix.append([res, tag, 'SP/ZM' if pid == sp else 'MP', n, items, is_drawn,
                                   texts, extra, ' '.join(keys), ' '.join(str(labels[k]) for k in keys),
                                   str(image) if image.exists() else ''])
            require(seen == SCREENS and info['names'] >= 473, (tag, seen ^ SCREENS, info['names']))
            if any(checks.values()):
                issues.append(dict(mode=mode, locale=tag, **checks))
            totals.append(dict(resolution=mode, locale=tag, screens=len(seen), drawn=painted,
                               with_text=with_text, hint_tests=manual, pictures=pictures,
                               **{k: info[k] for k in ('names', 'unique_keys', 'measurements',
                                                      'candidate_measurements', 'shared_cells',
                                                      'baselines', 'paired_rows')},
                               widths=labels, **{k: len(v) for k, v in checks.items()}))
        print(mode, 'checked', len(LOCALES), 'packs', flush=True)
    output.mkdir(exist_ok=True, parents=True)
    with (output/'Matriz.csv').open('w', encoding='utf-8-sig', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['Resolución', 'Idioma', 'Motor', 'Menú', 'Elementos', 'Dibujado',
                         'Textos observados', 'Ayudas aisladas', 'Claves', 'Anchos virtuales', 'Captura'])
        writer.writerows(matrix)
    for filename, data in [('Resumen', totals), ('Revisar', issues)]:
        (output/(filename+'.json')).write_text(json.dumps(data, indent=2, ensure_ascii=False)+'\n',
                                                encoding='utf-8')
    if any(any(v for k, v in x.items() if k not in ('mode', 'locale') and
               (strict or k != 'inspect_small')) for x in issues):
        raise SystemExit('Check Revisar.json')


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    cli.add_argument('root', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--run', type=int, nargs=2, action='append', required=True, metavar=('SP', 'MP'))
    cli.add_argument('--strict', action='store_true')
    args = cli.parse_args()
    run(args.root, args.run, args.output, args.strict)
