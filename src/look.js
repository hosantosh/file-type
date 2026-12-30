/* Pages change in place, without a white flash, and the page notices by itself when File Type was replaced, stopped or
   started again. Without this script every link and button still works. */
(function () {
  var d = document, h = history, turn = 0, live = d.body.getAttribute('data-live'), misses = 0, gone = false, want = null, note = null, last = null;
  if (!window.fetch || !h.pushState || !window.DOMParser) return;
  try { h.scrollRestoration = 'manual'; } catch (e) {}
  function num() { return (h.state && h.state.n) || 0; }
  function keep() { h.replaceState({ y: window.scrollY, n: num() }, ''); }
  function back() { var a = d.querySelector('[data-back]'); if (a) a.classList.toggle('off', !num()); }
  /* a real load, with the look and script of the version that runs now; the place in the page and Back are kept */
  function load(url, push, y) {
    try { sessionStorage.setItem('ft', JSON.stringify({ y: y || 0, n: num() + (push ? 1 : 0) })); } catch (e) {}
    if (push) { keep(); location.href = url; } else location.replace(url);
  }
  function lost(on) {
    gone = on;
    if (on && !note && location.pathname !== '/quit') {
      note = d.createElement('div'); note.id = 'gone'; note.setAttribute('role', 'status');
      note.innerHTML = '<b>File Type is not running</b><span>Start filetype.elf again. This page then goes on by itself.</span>';
      d.body.appendChild(note);
    }
    if (!on && note) { d.body.removeChild(note); note = null; }
    d.body.classList.toggle('lost', !!note);
  }
  function show(url, push, y) {
    var me = ++turn;
    d.body.classList.add('busy');
    fetch(url, { credentials: 'same-origin' }).catch(function () { throw 'net'; }).then(function (r) {
      if ((r.headers.get('Content-Type') || '').indexOf('text/html')) throw 0;
      return r.text().catch(function () { throw 'net'; });
    }).then(function (t) {
      if (me !== turn) return;
      var p = new DOMParser().parseFromString(t, 'text/html'), a = p.getElementById('view'), b = d.getElementById('view');
      if (!a || !b) throw 0;
      want = null; lost(false); misses = 0;
      if (p.body.getAttribute('data-live') !== live) { load(url, push, y); return; }
      if (push) { var n = num() + 1; keep(); h.pushState({ y: 0, n: n }, '', url); }
      b.replaceWith(d.importNode(a, true));
      d.title = p.title;
      d.querySelector('main').classList.add('in');
      window.scrollTo(0, y || 0);
      d.body.classList.remove('busy');
      back();
    }).catch(function (e) {
      if (me !== turn) return;
      if (e !== 'net' || !live) { location.href = url; return; }
      d.body.classList.remove('busy');
      want = { url: url, push: push, y: y }; lost(true); soon(1000);   /* goes there as soon as File Type is back */
    });
  }
  function typing() { var i = d.querySelector('.find input'); return i && i.value.trim(); }
  function soon(ms) { clearTimeout(last); last = setTimeout(ask, ms); }
  /* asks which version runs. No time limit: during a long folder check the answer is only late, not missing */
  function ask() {
    if (d.hidden || d.body.classList.contains('busy')) { soon(2000); return; }
    fetch('/ping', { cache: 'no-store' }).then(function (r) { return r.text(); }).then(function (t) {
      if (t.indexOf('filetype ')) throw 0;
      var w = want, form = location.pathname === '/quit' || location.pathname === '/icon';
      misses = 0;
      if (d.body.classList.contains('busy')) { soon(2000); return; }
      lost(false);
      if (w) { want = null; show(w.url, w.push, w.y); }
      else if (location.pathname === '/quit') { load('/', false, 0); return; }
      else if (t !== 'filetype ' + live && !typing()) { load(form ? '/' : location.href, false, form ? 0 : window.scrollY); return; }
      soon(5000);
    }).catch(function () { if (++misses > 1 && !gone) lost(true); soon(2000); });
  }
  d.addEventListener('click', function (e) {
    var a = e.target.closest && e.target.closest('a[href]');
    if (!a || e.defaultPrevented || e.button || e.ctrlKey || e.metaKey || e.shiftKey || a.target || a.origin !== location.origin) return;
    e.preventDefault();
    if (a.hasAttribute('data-back')) { if (num()) h.back(); return; }
    show(a.href, a.href !== location.href);
  });
  d.addEventListener('submit', function (e) {
    var f = e.target;
    if (f.method !== 'get') { if (gone) e.preventDefault(); else d.body.classList.add('busy'); return; }
    e.preventDefault();
    if (f.p.value.trim()) show(f.action + '?p=' + encodeURIComponent(f.p.value.trim()), true);
  });
  window.addEventListener('popstate', function (e) { show(location.href, false, e.state && e.state.y); });
  window.addEventListener('pageshow', function (e) { if (e.persisted) d.body.classList.remove('busy'); });
  var s = null; try { s = JSON.parse(sessionStorage.getItem('ft')); sessionStorage.removeItem('ft'); } catch (e) {}
  if (s) { h.replaceState(s, ''); window.scrollTo(0, s.y); } else if (!h.state) h.replaceState({ y: 0, n: 0 }, '');
  back();
  if (live) { d.addEventListener('visibilitychange', function () { if (!d.hidden) soon(300); }); soon(5000); }
})();
