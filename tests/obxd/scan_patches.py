# Přehled továrních patchů OB-Xf: které jdou převést na OB-Xd (stejná kontrola
# jako gen_programs.py) – podle něj se vybíralo 64 programů do SELECTION.
#
# Použití: python tests/obxd/scan_patches.py [adresář_Patches]
# Výpis: počet převoditelných / všech podle složky, názvy, počet hlasů a unison,
# a nejčastější důvody, proč patch převést nejde.

import collections
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import gen_programs as g  # noqa: E402


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else g.DEFAULT_ROOT
    reasons = collections.Counter()
    total = ok = 0
    for folder in sorted(os.listdir(root)):
        path = os.path.join(root, folder)
        if not os.path.isdir(path):
            continue
        good = []
        count = 0
        for name in sorted(os.listdir(path)):
            if not name.endswith('.fxp'):
                continue
            count += 1
            a = g.read_patch(os.path.join(path, name))
            try:
                g.check(a, a['programName'])
            except SystemExit as e:
                for reason in str(e).split('(')[-1].rstrip(')').split(', '):
                    reasons[reason] += 1
                continue
            values, voices = g.convert(a)
            good.append(f"{a['programName']} (v{voices}{' unison' if values[g.P['UNISON']] else ''})")
        total += count
        ok += len(good)
        print(f'{folder}: {len(good)}/{count}')
        for item in good:
            print(f'    {item}')
    print(f'convertible {ok}/{total}; reasons: {dict(reasons.most_common())}')


if __name__ == '__main__':
    main()
