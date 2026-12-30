# PS5 File Type. GPLv3 or later.
"""test_life.py <folder with filetype_pc.exe, selftest_pc.exe and samples>
Forces every kind of failure on the PC build and checks that the program ends cleanly, says why, and gives everything back.
Four groups run side by side, each on its own port and in its own folder."""
import atexit, os, re, shutil, socket, subprocess, sys, time, urllib.error, urllib.parse, urllib.request
X = os.path.abspath(sys.argv[1]).replace('\\', '/'); S = X + '/samples'; bad = 0
if len(sys.argv) < 3:
    t = time.time(); ps = [subprocess.Popen([sys.executable, '-I', __file__, X, str(i)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for i in range(4)]
    for p in ps: print(p.communicate()[0], end='')
    bad = sum(p.returncode != 0 for p in ps); print(f'life test: {bad} of 4 groups wrong, {time.time() - t:.0f} s'); sys.exit(bad != 0)
G = int(sys.argv[2]); PORT = 9797 + 2 * G; W = f'{X}/g{G}'; os.makedirs(W, exist_ok=True); LOG = W + '/lifelog'; U = f'http://127.0.0.1:{PORT}'

V = re.search(r'define VERSION "([^"]+)', open(os.path.dirname(os.path.abspath(__file__)) + '/../src/main.c', encoding='utf-8').read())[1]
ALL = []
atexit.register(lambda: [p.kill() for p in ALL if p.poll() is None])   # leave nothing behind, also when a test breaks
def ok(name, good, more=''):
    global bad
    bad += not good
    print(('ok   ' if good else 'BAD  ') + name + (': ' + str(more) if more != '' else ''), flush=True)
def start(exe='filetype_pc.exe', args=(), wait=True, **env):
    shutil.rmtree(LOG, ignore_errors=True)
    return again(exe, args, wait, **env)
def again(exe='filetype_pc.exe', args=(), wait=True, **env):
    f = open(W + '/out.txt', 'wb')
    p = subprocess.Popen([X + '/' + exe, *args], env={**os.environ, 'FILETYPE_DIR': LOG, 'FT_PORT': str(PORT), 'FT_PROCS': 'elfldr.elf:81', **env}, stdout=f, stderr=subprocess.STDOUT); f.close(); ALL.append(p)
    end = time.time() + 40
    while wait and p.poll() is None and time.time() < end and ' READY ' not in out(): time.sleep(.05)
    return p
def out(): return open(W + '/out.txt', encoding='utf-8', errors='replace').read()
def log(): 
    try: return open(LOG + '/launch.log', encoding='utf-8', errors='replace').read()
    except OSError: return ''
def get(path, data=None, t=40):
    try: r = urllib.request.urlopen(U + path, data=data, timeout=t); return r.status, r.read().decode('utf-8', 'replace')
    except urllib.error.HTTPError as e: return e.code, e.read().decode('utf-8', 'replace')
    except OSError as e: return 0, str(e)
def q(p): return '?p=' + urllib.parse.quote(p)
CLEAN = 'still in use: 0 memory blocks, 0 files, 0 connections'
def ended(p, name, code, *texts, clean=True, t=15):
    try: c = p.wait(t)
    except subprocess.TimeoutExpired: p.kill(); ok(name, False, 'did not end'); return
    l = log() + out(); miss = [x for x in texts if x not in l]
    if clean and CLEAN not in log(): miss.append('clean end')
    if os.path.exists(LOG + '/running') == clean: miss.append('the running mark')
    ok(name, c == code and not miss, f'code {c}' + (f', missing {miss}' if miss else ''))

# use it, then stop from the page
if G == 0:
    p = start(); r = [get('/')[0], get('/ls' + q(S))[0], get('/scan' + q(S))[0], get('/check' + q(S + '/a.png'))[0], get('/check' + q('/nope'))[0], get('/log')[0], get('/ls' + q('/nope'))[0]]
    ok('all pages', r == [200] * 7, r); get('/quit', b''); ended(p, 'stop button', 0, 'stopped from the page', '[notification] PS5 File Type has stopped')
    # it waits for the icon, and opens its port again after rest mode (here: after every second)
    p = start(FT_SLEPT='0'); time.sleep(4); one = get('/ping')
    if not one[0]: print('     asked again, the first one came while the port was being reopened:', one[1]); one = get('/ping')
    r = [one[0], get('/')[0], get('/look.css')[0], get('/look.js')[0], get('/open' + q(S))[0], get('/open' + q(S + '/a.png'))[0]]
    ok('waits; port opened again after rest mode', p.poll() is None and r == [200] * 6 and log().count('the network is opened again') >= 2, r); get('/quit', b''); ended(p, 'clean after that', 0)
    p = start(); r = [get(u + q(x))[0] for u in ('/ls', '/scan', '/check', '/open') for x in ('', '/', '//', 'a', 'a/b', 'D:', '/a//b/', '/..', 'x' * 900, '/' + 'y/' * 450)]
    ok('odd paths do no harm', all(r) and p.poll() is None, r); get('/quit', b''); ended(p, 'clean after that', 0)
    # what an open page needs to notice a new version; its questions stay out of the log
    p = start(); n = log().count('\n')
    for i in range(6): urllib.request.urlopen(urllib.request.Request(U + '/ping', headers={'User-Agent': f'browser {i % 2}'})).read()
    ok('pages name the version; asking for it is not logged', f'data-live="{V}"' in get('/')[1] and get('/ping')[1] == 'filetype ' + V and 'browser ' not in log() and log().count('\n') - n <= 1, log().count('\n') - n); get('/quit', b''); ended(p, 'clean after that', 0)
    # only the loader is in the list; the others are under "All payload processes", and only while they run
    def parts(): h = get('/')[1].split('Programs on this console</h2>')[1]; return h.split('<details>')
    p = start(); a, z = parts(); ok('no other program runs: only elfldr is shown', 'elfldr' in a and a.count('class="row"') == 1 and 'class="row"' not in z and not any(x in a + z for x in ('ShadowMount', 'kstuff', 'HEN', 'explorer'))); get('/quit', b''); ended(p, 'clean after that', 0)
    p = start(FT_PROCS='elfldr.elf:88,kstuff.elf:83,nexHEN Daemon:91,etaHEN Critical services:92,etaHEN Utility Daemon:93,shadowmountplus.elf:89'); a, z = parts()
    ok('running programs are under All payload processes', a.count('class="row"') == 1 and 'kstuff' not in a and z.count('class="row"') == 4 and all(x in z for x in ('>kstuff<', '>nexHEN<', '>etaHEN<', '>ShadowMount+', 'process 83', 'process 91', 'process 92', 'kstuff.elf (83)')) and z.count('Version not reported') == 3 and 'CHECK nexHEN: RUNNING' in log()); get('/quit', b''); ended(p, 'clean after that', 0)
    p = start(FT_PROCS='fail'); a, z = parts(); ok('unreadable process list', 'could not be read' in a and 'None seen' in z); get('/quit', b''); ended(p, 'clean after that', 0)
    p = start(); h, t = get('/check' + q(S + '/a.png'))[1], get('/check.txt' + q(S + '/a.png'))[1]; ok('table of packages, with links', h.count('<tr><td>') == 3 and 'href="https://github.com/owendswang/ps5-web-file-manager"' in h and '| https://github.com/ItsBlurf/BFpilot' in t and 'list firmware' not in h and 'lists firmware 14.20' in h)
    open(W + '/what.xyz', 'wb').write(bytes(range(1, 200))); h = get('/check' + q(W + '/what.xyz'))[1]; ok('no package known: says so', 'No handler package found.' in h and '<table' not in h); get('/quit', b''); ended(p, 'clean after that', 0)
# slow and rubbish connections
if G == 1:
    p = start(); c = socket.create_connection(('127.0.0.1', PORT)); t = time.time()
    try:
        while time.time() - t < 20: c.sendall(b'G'); time.sleep(.4)
    except OSError: pass
    t = time.time() - t; ok('request drop by drop is cut off', t < 8, f'{t:.1f} s'); c.close()
    big = W + '/bigdir'; os.makedirs(big, exist_ok=True)
    for i in range(2600): open(f'{big}/{"n" * 90}{i:05}.bin', 'wb').close()
    c = socket.socket(); c.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 2048); c.connect(('127.0.0.1', PORT)); c.sendall(f'GET /ls{q(big)} HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n'.encode()); t = time.time(); time.sleep(.5)
    s, _ = get('/ping', t=35); t = time.time() - t; ok('a browser that takes nothing is dropped', s == 200 and t < 25, f'{t:.1f} s'); c.close()
    for d in (b'', b'GET', b'\0\xff' * 4000, b'GET / HTTP/1.1\r\n'): c = socket.create_connection(('127.0.0.1', PORT)); c.sendall(d); c.close()
    ok('rubbish connections', get('/ping')[0] == 200); get('/quit', b''); ended(p, 'clean after that', 0, 'did not take the page')
# time limit of a folder check, and Continue reaches the end
if G == 2:
    slow = W + '/slowdir'; os.makedirs(slow, exist_ok=True)
    for i in range(12): open(f'{slow}/HOOK-slow{i:02}.png', 'wb').write(b'not a png \1\2')
    p = start(FT_SCAN='1000'); u = '/scan' + q(slow); seen = []; n = 0
    while u and n < 20: s, b = get(u); n += 1; seen += re.findall(r'>(HOOK-slow\d+\.png)<', b); m = re.search(r'href="(/scan\?from=[^"]*)">Continue', b); u = m and m.group(1).replace('&amp;', '&')
    ok('Continue: every file once', n > 1 and sorted(seen) == sorted(os.listdir(slow)) and len(set(seen)) == 12, f'{n} parts, {len(seen)} files')
    many = W + '/manydir'; os.makedirs(many, exist_ok=True)
    for i in range(120): open(f'{many}/x{i:03}.png', 'wb').write(b'\1\2\3 no picture')
    a = log().count('\n'); get('/scan' + q(many)); a = log().count('\n') - a; ok('log lines of 120 wrong files', a <= 53, a); get('/quit', b''); ended(p, 'clean after checks', 0)
# out of memory at every single request
if G == 3:
    r = []
    for i in list(range(1, 16)) + [20, 30, 60, 100]:
        p = start(FT_FAILMEM=str(i)); codes = [get(x, t=15)[0] for x in ('/', '/ls' + q(S), '/scan' + q(S), '/check' + q(S + '/a.png'))]; get('/quit', b'')
        try: c = p.wait(10)
        except subprocess.TimeoutExpired: p.kill(); c = 'hang'
        if c != 0 or CLEAN not in log(): r.append((i, codes, c))
    ok('no memory, at 19 different moments', not r, r or '')
    p = start(FT_FAILMEM='1'); s, b = get('/'); ok('and the browser is told', s == 507 and 'Not enough memory' in b, (s, b[:60])); get('/quit', b''); p.wait(10)
# folder page over the limit
if G == 2:
    deep = W + '/' + 'd' * 60; os.makedirs(deep, exist_ok=True)
    for i in range(3000): open(f'{deep}/{"#" * 120}{i:05}', 'wb').close()
    p = start(FT_PAGE=str(1 << 20)); s, b = get('/ls' + q(deep)); ok('page over the limit: a clear message', s == 507 and 'larger than 4 MB' in b, (s, b[:40])); get('/quit', b''); ended(p, 'clean after it', 0)
    # drive full
    p = start(FT_FULL='1'); s, b = get('/'); ok('drive full: still works and says so', s == 200 and 'cannot be written' in b, s); get('/quit', b''); ok('and ends', p.wait(10) == 0)
    # port taken by another program
    l = socket.socket(); l.bind(('0.0.0.0', PORT)); l.listen(); t = time.time(); p = start(); ended(p, 'port in use', 1, 'the port is in use', '[notification] PS5 File Type ended'); l.close()
# crash and hang
if G == 0:
    p = start(); get('/check' + q(S + '/HOOK-crash'), t=10); ended(p, 'crash', 1, 'CRASH test exception, while: checking', '[notification] PS5 File Type ended itself', clean=False)
    p = again(); ok('the next start tells of it', 'the run before did not end by itself' in log()); get('/quit', b''); p.wait(10)
    for w in ('/check', '/scan'):
        h = W + '/hang'; os.makedirs(h, exist_ok=True); open(h + '/HOOK-hang.bin', 'wb').write(b'x' * 99)
        p = start(FT_HANG='3'); t = time.time(); get(w + q(h + ('/HOOK-hang.bin' if w == '/check' else '')), t=10); ended(p, f'hanging drive ({w})', 3, 'HANG no progress', 'HOOK-hang', '[notification] PS5 File Type ended itself', clean=False)
    # a second start asks first
    def ask(answer, name, code, *texts, **env):
        o = start(**env.pop('old', {})); env.setdefault('FT_PROCS', f'elfldr.elf:81,filetype.elf:{o.pid}'); n = again(wait=False, **env); t = time.time(); m = None
        while not m and time.time() - t < 15 and n.poll() is None: m = re.search(r'ASK (.*?) \| answer at \S+ \| key (\w+)', out()); time.sleep(.05)
        return o, n, m
    A = f'http://127.0.0.1:{PORT + 1}'
    def post(p):
        try: return urllib.request.urlopen(A + p, data=b'', timeout=10).status
        except urllib.error.HTTPError as e: return e.code
        except OSError: return 0
    o, n, m = ask(1, '', 0); pg = urllib.request.urlopen(A, timeout=5).read().decode(); ok('asks, on its page too', m and f'version {V}' in m[1] and 'same version' in pg and 'Already running' in pg and 'data-live' not in pg and '[notification] PS5 File Type is already running' in out())
    ok('a wrong key is refused', post('/yes?k=1') == 403 and post('/yes') == 403 and o.poll() is None)
    x = again(wait=False, FT_PROCS=f'filetype.elf:{o.pid},filetype-new.elf:{n.pid}'); ok('a third start ends at once', x.wait(10) == 0 and 'another start is already waiting' in log())
    r = post('/yes?k=' + m[2]); c = o.wait(15); t = time.time()
    while time.time() - t < 10 and log().count(' READY ') < 2: time.sleep(.05)
    ok('yes: the old one ends cleanly, then the new one starts', r == 200 and c == 0 and n.poll() is None and get('/ping')[0] == 200 and CLEAN in log() and 'STOPPED the running copy' in log() and 'by force' not in log() and 'did not end by itself' not in log())
    ok('and in that order', log().index('END stopped from the page') < log().index('STOPPED') < log().rindex(' READY ')); get('/quit', b''); ended(n, 'then stop', 0)
    o, n, m = ask(-1, '', 0); r = post('/no?k=' + m[2]); c = n.wait(10); ok('no: the old one stays', r == 200 and c == 0 and get('/ping')[0] == 200 and o.poll() is None and os.path.exists(LOG + '/running') and 'as you chose' in log()); get('/quit', b''); ended(o, 'then stop', 0)
    o, n, m = ask(0, '', 0, FT_ASK='2'); c = n.wait(12); ok('no answer: the old one stays', c == 0 and 'no answer' in log() and get('/ping')[0] == 200)
    s1, b1 = get('/'); ok('needs no web explorer', s1 == 200 and 'Places' in b1 and 'xplorer' not in b1); s1, b1 = get('/check.txt' + q(S + '/a.png')); ok('answer as text', 'Real type: ' in b1); get('/quit', b''); ended(o, 'then stop', 0)
    # a stuck copy is found by its process and ended by force, after a yes
    o = start(FT_HANG='99'); h = W + '/hang'; import threading; threading.Thread(target=lambda: get('/check' + q(h + '/HOOK-hang.bin'), t=20), daemon=True).start(); time.sleep(.5)
    n = again(wait=False, FT_PROCS=f'filetype.elf:{o.pid}', FT_SOFT='1', FT_HARD='3'); t = time.time(); m = None
    while not m and time.time() - t < 15: m = re.search(r'ASK (.*?) \| answer at \S+ \| key (\w+)', out()); time.sleep(.05)
    r = post('/yes?k=' + m[2]); t = time.time()
    while time.time() - t < 25 and log().count(' READY ') < 2: time.sleep(.1)
    ok('a stuck copy: ended by force', 'does not answer' in m[1] and r == 200 and o.poll() is not None and get('/ping')[0] == 200 and 'by force' in log() and 'did not end by itself' in log()); get('/quit', b''); n.wait(10)
    # an earlier version (1.1, asked through the old way) if it is at hand
    old = os.environ.get('OLD_EXE')
    if old:
        shutil.copy(old, X + '/old_pc.exe'); o = start('old_pc.exe'); n = again(wait=False, FT_PROCS=f'filetype.elf:{o.pid}'); t = time.time(); m = None
        while not m and time.time() - t < 15: m = re.search(r'ASK (.*?) \| answer at \S+ \| key (\w+)', out()); time.sleep(.05)
        r = post('/yes?k=' + m[2]); c = o.wait(15); time.sleep(1.5); ok('an earlier version is replaced', 'version 1.' in m[1] and 'newer' in m[1] and c == 0 and get('/ping')[1] == 'filetype ' + V); get('/quit', b''); ended(n, 'then stop', 0)
    # the start test
    p = start('selftest_pc.exe', wait=False); ended(p, 'start test program', 0, 'TEST RESULT: ALL OK', 'all 8 checks passed')
# the icon button
if G == 1:
    A = W + '/app'; T = A + '/FTYP09797'; P = [T + '/sce_sys/param.json', T + '/sce_sys/icon0.png']; I = os.path.dirname(os.path.abspath(__file__)) + '/../icon/'
    def right(): return all(os.path.exists(f) and open(f, 'rb').read() == open(I + os.path.basename(f), 'rb').read() for f in P)
    BIG, SMALL = 'Add icon to Media bar', 'Icon in the Media bar'
    def press(h=None):
        try: r = urllib.request.urlopen(urllib.request.Request(U + '/icon', data=b'', headers=h or {}), timeout=30); return r.status, r.read().decode()
        except urllib.error.HTTPError as e: return e.code, ''
        except OSError: return 0, ''
    def icon(name, good, *texts, files, code=200, **env):   # press, look, stop
        p = start(FT_APPROOT=A, **env); s, b = press(); l = log(); miss = [x for x in texts if x not in l + b]
        ok('icon: ' + name, s == code and (s != 200 or ('The icon is added' if good else 'was not added') in b) and not miss and (right() if files else not os.path.exists(T)) and get('/ping')[0] == code, (s, miss) if miss or s != code else '')
        get('/quit', b''); ended(p, '  clean after that', 0)
    shutil.rmtree(A, ignore_errors=True)
    p = start(FT_APPROOT=A); b = get('/')[1]; ok('icon: no app folder, no button', BIG not in b and SMALL not in b and 'app folder is not there' in press()[1]); get('/quit', b''); p.wait(10); os.makedirs(A)
    icon('installer does not start', 0, 'did not start (0x', files=False, FT_INIT='5')
    icon('installer refuses', 0, 'refused the icon (0x80990015)', 'UNDO', files=False, FT_INSTALL='-2137456619')
    icon('installer cannot be loaded', 0, 'libSceAppInstUtil.sprx could not be loaded', files=False, FT_NOLIB='AppInst')
    icon('system service cannot be loaded', 0, 'libSceSystemService.sprx could not be loaded', files=False, FT_NOLIB='SystemService')
    icon('no memory', 0, 'UNDO', files=False, code=507, FT_FAILMEM='1')
    icon('firmware without the single call', 1, 'through the list of all apps', 'called for all', files=True, FT_NODIR='1'); shutil.rmtree(T)
    icon('"was already there"', 1, 'answered 0x80990002', 'OK, added', files=True, FT_INSTALL='-2137456638'); shutil.rmtree(T)
    p = start(FT_APPROOT=A); b = get('/')[1]; ok('icon: the button is there, and nothing happens without it', BIG in b and not os.path.exists(T) and 'LIB ' not in log())
    H = f'127.0.0.1:{PORT}'; ok('icon: other web sites are refused', [press({'Origin': o})[0] for o in ('http://evil.example', 'null', 'http://127.0.0.1:1')] == [403] * 3 and get('/icon')[0] == 404 and not os.path.exists(T))
    s, b = press({'Origin': 'http://' + H}); b2 = get('/')[1]; ok('icon: new, from the page itself', s == 200 and 'The icon is added' in b and right() and BIG not in b2 and SMALL not in b2 and 'NEW ' in log() and f'installer called for FTYP09797 in {A}/' in log())
    s, b = press(); ok('icon: again, in the same run', s == 200 and 'AGAIN' in log() and right() and log().count('LIB ') == 3)
    shutil.rmtree(T); ok('icon: deleted, so the button is back', BIG in get('/')[1]); get('/quit', b''); ended(p, '  clean after that', 0)
    os.makedirs(T + '/sce_sys'); open(P[1], 'wb').write(b'old'); icon('an older icon', 1, 'UPDATE', files=True)
    p = start(FT_APPROOT=A, FT_INSTALL='7'); s, b = press(); ok('icon: a refused repeat leaves the good files', 'was not added' in b and right() and 'UNDO' not in log()); get('/quit', b''); p.wait(10)
    for name, env, code, texts in (('crash in the installer is told', {'FT_HOOK': 'HOOK-crash'}, 1, ['CRASH', 'installer is adding the icon']), ('a stuck installer is ended', {'FT_HOOK': 'HOOK-hang', 'FT_HANG': '2'}, 3, ['HANG', 'installer is adding the icon']), ('stuck while loading it', {'FT_HOOKLIB': 'HOOK-hang', 'FT_HANG': '2'}, 3, ['HANG', "while: loading the console's libSceAppInstUtil.sprx"])):
        shutil.rmtree(T, ignore_errors=True); p = start(FT_APPROOT=A, **env); press(); ended(p, 'icon: ' + name, code, *texts, clean=False)
# again and again
n = int(os.environ.get('ROUNDS', 5)); t = time.time(); r = 0
for i in range(n):
    p = start(); get('/ls' + q(S)); get('/quit', b''); r += p.wait(20) == 0 and CLEAN in log()
ok(f'{n} starts and stops', r == n, f'{r} clean, {time.time() - t:.0f} s')
sys.exit(bad != 0)
