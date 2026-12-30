/* Pages change in place, without a white flash. Without this script every link and button still works. */
(function () {
  var d = document, h = history, turn = 0;
  if (!window.fetch || !h.pushState || !window.DOMParser) return;
  try { h.scrollRestoration = 'manual'; } catch (e) {}
  function keep() { h.replaceState({ y: window.scrollY, n: (h.state && h.state.n) || 0 }, ''); }
  function back() { var a = d.querySelector('[data-back]'); if (a) a.classList.toggle('off', !(h.state && h.state.n)); }
  function show(url, push, y) {
    var me = ++turn;
    d.body.classList.add('busy');
    fetch(url, { credentials: 'same-origin' }).then(function (r) {
      if ((r.headers.get('Content-Type') || '').indexOf('text/html')) throw 0;
      return r.text();
    }).then(function (t) {
      if (me !== turn) return;
      var p = new DOMParser().parseFromString(t, 'text/html'), a = p.getElementById('view'), b = d.getElementById('view');
      if (!a || !b) throw 0;
      if (push) { var n = ((h.state && h.state.n) || 0) + 1; keep(); h.pushState({ y: 0, n: n }, '', url); }
      b.replaceWith(d.importNode(a, true));
      d.title = p.title;
      d.querySelector('main').classList.add('in');
      window.scrollTo(0, y || 0);
      d.body.classList.remove('busy');
      back();
    }).catch(function () { if (me === turn) location.href = url; });
  }
  d.addEventListener('click', function (e) {
    var a = e.target.closest && e.target.closest('a[href]');
    if (!a || e.defaultPrevented || e.button || e.ctrlKey || e.metaKey || e.shiftKey || a.target || a.origin !== location.origin) return;
    e.preventDefault();
    if (a.hasAttribute('data-back')) { if (h.state && h.state.n) h.back(); return; }
    show(a.href, a.href !== location.href);
  });
  d.addEventListener('submit', function (e) {
    var f = e.target;
    if (f.method !== 'get') { d.body.classList.add('busy'); return; }
    e.preventDefault();
    if (f.p.value.trim()) show(f.action + '?p=' + encodeURIComponent(f.p.value.trim()), true);
  });
  window.addEventListener('popstate', function (e) { show(location.href, false, e.state && e.state.y); });
  if (!h.state) h.replaceState({ y: 0, n: 0 }, '');
  back();
})();
