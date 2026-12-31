# PS5 File Type. GPLv3 or later.
"""check_elf.py <elf>...: can the built ELF start on every firmware the SDK knows?
The SDK's start-up code ends a program silently, before main(), on a firmware it does not know, and when the console lacks one
function that the program names. So: the newest firmwares have to be in, and functions no other payload was seen to use have to be weak."""
import struct, sys
NEWEST = (0x1420, 0x1422, 0x1423, 0x1440, 0x1442)
RARE = {'_exit', 'alarm', 'getenv', 'islower', 'sigaltstack', 'sprintf', 'stpcpy'}
bad = 0
for p in sys.argv[1:]:
    d = open(p, 'rb').read(); ph, n = struct.unpack_from('<Q', d, 32)[0], struct.unpack_from('<H', d, 56)[0]; seg = []; dyn = {}
    for i in range(n):
        t, f, o, v, pa, fs, ms, al = struct.unpack_from('<IIQQQQQQ', d, ph + 56 * i)
        if t == 1: seg.append((v, o, fs))
        if t == 2:
            for j in range(0, fs, 16): k, x = struct.unpack_from('<QQ', d, o + j); dyn.setdefault(k, x)
    off = lambda a: next(o + a - v for v, o, fs in seg if v <= a < v + fs)
    s, st = off(dyn[6]), off(dyn[5]); count = struct.unpack_from('<Q', d, off(dyn[0x6ffffef5]))[0] if 0x6ffffef5 in dyn else 0
    names, weak, i = set(), set(), 1
    while s + 24 * i < st:
        nm, info, oth, sh, val, sz = struct.unpack_from('<IBBHQQ', d, s + 24 * i); i += 1
        if nm and not sh: (weak if info >> 4 == 2 else names).add(d[st + nm:d.index(b'\0', st + nm)].decode())
    miss = ['%x.%02x' % (v >> 8, v & 255) for v in NEWEST if struct.pack('<I', v << 16) not in d]; hard = sorted(names & RARE)
    bad += bool(miss or hard) or not names
    print(f'{p}: {len(names)} console functions needed, {len(weak)} optional; ' + ('firmware up to 14.42 known' if not miss else 'SDK TOO OLD, does not know ' + ' '.join(miss)) + (', RARE FUNCTIONS NEEDED: ' + ' '.join(hard) if hard else ''))
sys.exit(bad != 0)
