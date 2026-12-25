#!/usr/bin/env python3
"""prof.py PROFILE [N] - the N functions (default 45) taking most time

Reads a profile Hatari saved (tools/cutbench/prof.sh for a cutscene,
tools/bench/prof.sh for a replay) and prints, per symbol, the
milliseconds spent in the function itself, how much of them a TT or a
Falcon spent fetching instructions its cache had not kept, the time with
what it calls, and its call count. The first two come from the
instructions listed, so code with no symbol of its own counts towards
the one before it: the last one in the program has TOS's handlers. Call
counts for code inside the large asm blocks are unreliable; switch a
stage off with ab= to cost it instead.
"""
import re
import sys

MISS = 8                # cycles for two words from ST-RAM
hz = 8021247
own, miss, inc, calls = {}, {}, {}, {}
name = None
for l in open(sys.argv[1], errors='replace'):
    m = re.match(r'Cycles/second:\s+(\d+)', l)
    if m:
        hz = int(m.group(1))
    m = re.match(r'([A-Za-z_]\w*):$', l)
    if m:
        name = m.group(1)
        continue
    m = re.match(r'[0-9a-f]{8} .*\((\d+), (\d+), (\d+), (\d+)\)$', l)
    if m and name:
        own[name] = own.get(name, 0) + int(m.group(2))
        miss[name] = miss.get(name, 0) + int(m.group(3)) * MISS
        continue
    if l.startswith('0x'):
        n = l.rsplit(', ', 1)[1].strip()
        for m in re.finditer(r'= (\d+) \w+ \d+/\d+/(\d+)', l):
            calls[n] = calls.get(n, 0) + int(m.group(1))
            inc[n] = inc.get(n, 0) + int(m.group(2))
k = hz / 1000
top = int(sys.argv[2]) if len(sys.argv) > 2 else 45
print('total %.0f ms' % (sum(own.values()) / k))
print('      ms  fetching  with calls    calls')
for n, v in sorted(own.items(), key=lambda x: -x[1])[:top]:
    print('%8.0f  %8.0f  %10.0f %8d  %s' % (v / k, miss[n] / k, inc.get(n, 0) / k, calls.get(n, 0), n))
