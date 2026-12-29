"""Summarise a gcov -b -c file: lines, branches, and what was never reached."""
import re, sys
line = br = hit = bhit = 0; cur = None; miss = []; bmiss = {}
for l in open(sys.argv[1], encoding='utf-8', errors='replace'):
    m = re.match(r'\s*([-#=\d*]+):\s*(\d+):(.*)', l)
    if m:
        cur = (int(m[2]), m[3])
        if m[1] == '-' or cur[0] == 0: continue
        line += 1
        if m[1][0] in '#=': miss.append(cur)
        else: hit += 1
        continue
    m = re.match(r'branch\s+(\d+) (never executed|taken (\d+))', l)
    if m:
        br += 1
        if m[3] and int(m[3]) > 0: bhit += 1
        else: bmiss.setdefault(cur, []).append(int(m[1]))
print(f'COVERAGE lines {hit}/{line} = {hit*100/line:.1f}%   branches {bhit}/{br} = {bhit*100/br:.1f}%')
if '--list' in sys.argv:
    for n, t in miss: print(f'  line {n}: {t.strip()[:150]}')
    for (n, t), b in bmiss.items():
        if (n, t) not in miss: print(f'  branch {n} {b}: {t.strip()[:150]}')
