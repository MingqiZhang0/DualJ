(() => {
  const data = window.DLR_CONTENT;
  const docs = new Map(data.docs.map(d => [d.id, d]));
  const $ = sel => document.querySelector(sel);
  const navTree = $('#navTree');
  const content = $('#docContent');
  const docMeta = $('#docMeta');
  const toc = $('#toc');
  const sourceLink = $('#sourceLink');
  const overlay = $('#searchOverlay');
  const searchInput = $('#searchInput');
  const searchResults = $('#searchResults');
  const sidebar = $('#sidebar');
  let currentDocId = null;
  let selectedSearchIndex = -1;
  let lastResults = [];

  function esc(s) { return String(s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c])); }
  function routeFor(id, anchor='') { return '#doc=' + encodeURIComponent(id) + (anchor ? '&anchor=' + encodeURIComponent(anchor) : ''); }
  function parseRoute() {
    const hash = location.hash.startsWith('#') ? location.hash.slice(1) : location.hash;
    const p = new URLSearchParams(hash);
    return { id: p.get('doc') ? decodeURIComponent(p.get('doc')) : data.defaultDoc, anchor: p.get('anchor') ? decodeURIComponent(p.get('anchor')) : '' };
  }

  function itemLabel(doc) {
    if (!doc) return 'Missing page';
    const t = doc.title;
    if (t.endsWith(' Reference') && doc.id.endsWith('/README.md')) return 'Overview';
    return t;
  }

  function renderNavList(items) {
    return items.map(id => {
      const d = docs.get(id);
      return `<a class="nav-link" data-doc-id="${esc(id)}" href="${routeFor(id)}">${esc(itemLabel(d))}</a>`;
    }).join('');
  }

  function renderNav() {
    navTree.innerHTML = data.nav.map(section => {
      let html = `<section class="nav-section"><div class="nav-section-title">${esc(section.title)}</div>`;
      html += renderNavList(section.items || []);
      for (const group of section.groups || []) {
        html += `<div class="nav-group"><div class="nav-group-title">${esc(group.title)}</div>${renderNavList(group.items || [])}</div>`;
      }
      return html + '</section>';
    }).join('');
  }

  function renderMeta(doc) {
    const chips = [];
    const m = doc.meta || {};
    if (m.applies_to) chips.push(`<span class="meta-chip">DualJ ${esc(m.applies_to)}</span>`);
    if (m.document_kind) chips.push(`<span class="meta-chip">${esc(String(m.document_kind).replaceAll('-', ' '))}</span>`);
    const ids = Array.isArray(m.surface_ids) ? m.surface_ids : (m.surface_ids ? [m.surface_ids] : []);
    for (const id of ids) chips.push(`<span class="meta-chip surface">${esc(id)}</span>`);
    docMeta.innerHTML = chips.join('');
  }

  function renderToc(doc) {
    const hs = (doc.headings || []).filter(h => h.level >= 2 && h.level <= 4);
    toc.innerHTML = hs.length ? hs.map(h => `<a class="level-${h.level}" href="${routeFor(doc.id, h.id)}">${esc(h.text)}</a>`).join('') : '<div class="search-hint">No subsections.</div>';
  }

  function decorateContent() {
    content.querySelectorAll('.copy-code').forEach(btn => {
      btn.addEventListener('click', async () => {
        const code = btn.closest('.code-block')?.querySelector('code')?.textContent || '';
        try {
          await navigator.clipboard.writeText(code);
          const old = btn.textContent; btn.textContent = 'Copied';
          setTimeout(() => btn.textContent = old, 1100);
        } catch {
          const ta = document.createElement('textarea'); ta.value = code; document.body.appendChild(ta); ta.select();
          document.execCommand('copy'); ta.remove();
          const old = btn.textContent; btn.textContent = 'Copied'; setTimeout(() => btn.textContent = old, 1100);
        }
      });
    });
  }

  function renderDoc(id, anchor='') {
    const doc = docs.get(id) || docs.get(data.defaultDoc);
    if (!doc) return;
    currentDocId = doc.id;
    document.title = `${doc.title} · DualJ 0.0.1`;
    content.innerHTML = doc.html;
    renderMeta(doc);
    renderToc(doc);
    sourceLink.href = doc.sourcePath;
    sourceLink.textContent = 'Open source Markdown · ' + doc.id;
    document.querySelectorAll('.nav-link').forEach(a => a.classList.toggle('active', a.dataset.docId === doc.id));
    decorateContent();
    sidebar.classList.remove('open');
    requestAnimationFrame(() => {
      if (anchor) {
        const el = document.getElementById(anchor);
        if (el) el.scrollIntoView({block:'start'}); else window.scrollTo({top:0, behavior:'auto'});
      } else window.scrollTo({top:0, behavior:'auto'});
    });
  }

  function handleRoute() { const r = parseRoute(); renderDoc(r.id, r.anchor); }

  function openSearch() {
    overlay.hidden = false;
    searchInput.value = '';
    searchResults.innerHTML = '';
    selectedSearchIndex = -1;
    lastResults = [];
    requestAnimationFrame(() => searchInput.focus());
  }
  function closeSearch() { overlay.hidden = true; }

  function normalize(s) { return String(s || '').toLowerCase(); }
  function snippetFor(text, q) {
    const low = text.toLowerCase(); const idx = low.indexOf(q.toLowerCase());
    if (idx < 0) return text.slice(0, 155) + (text.length > 155 ? '…' : '');
    const start = Math.max(0, idx - 58), end = Math.min(text.length, idx + q.length + 95);
    return (start ? '…' : '') + text.slice(start, end) + (end < text.length ? '…' : '');
  }
  function highlight(s, q) {
    if (!q) return esc(s);
    const parts = String(s).split(new RegExp('(' + q.replace(/[.*+?^${}()|[\]\\]/g, '\\$&') + ')', 'ig'));
    return parts.map((p,i) => i % 2 ? `<mark>${esc(p)}</mark>` : esc(p)).join('');
  }
  function search(q) {
    q = q.trim();
    if (!q) { searchResults.innerHTML = ''; lastResults = []; return; }
    const terms = normalize(q).split(/\s+/).filter(Boolean);
    const scored = [];
    for (const d of data.docs) {
      const title = normalize(d.title), body = normalize(d.searchText), headings = normalize((d.headings || []).map(h => h.text).join(' '));
      let score = 0; let ok = true;
      for (const term of terms) {
        const has = title.includes(term) || headings.includes(term) || body.includes(term);
        if (!has) { ok = false; break; }
        if (title === term) score += 130; else if (title.startsWith(term)) score += 85; else if (title.includes(term)) score += 60;
        if (headings.includes(term)) score += 35;
        const occurrences = body.split(term).length - 1; score += Math.min(occurrences, 8) * 4;
      }
      if (ok) scored.push({d, score});
    }
    scored.sort((a,b) => b.score - a.score || a.d.title.localeCompare(b.d.title));
    lastResults = scored.slice(0, 24).map(x => x.d);
    selectedSearchIndex = lastResults.length ? 0 : -1;
    searchResults.innerHTML = lastResults.length ? lastResults.map((d,i) => {
      const snip = snippetFor(d.searchText, terms[0]);
      return `<a class="search-result${i===0?' selected':''}" data-search-index="${i}" href="${routeFor(d.id)}"><div class="search-result-title">${highlight(d.title, terms[0])}</div><div class="search-result-path">${esc(d.id)}</div><div class="search-result-snippet">${highlight(snip, terms[0])}</div></a>`;
    }).join('') : '<div class="search-hint">No matching reference pages.</div>';
  }
  function updateSelectedResult() {
    searchResults.querySelectorAll('.search-result').forEach((el,i) => el.classList.toggle('selected', i === selectedSearchIndex));
    const el = searchResults.querySelector(`[data-search-index="${selectedSearchIndex}"]`); if (el) el.scrollIntoView({block:'nearest'});
  }

  $('#searchButton').addEventListener('click', openSearch);
  $('#searchClose').addEventListener('click', closeSearch);
  $('#sidebarToggle').addEventListener('click', () => sidebar.classList.toggle('open'));
  overlay.addEventListener('click', e => { if (e.target === overlay) closeSearch(); });
  searchInput.addEventListener('input', e => search(e.target.value));
  searchResults.addEventListener('click', () => closeSearch());
  searchInput.addEventListener('keydown', e => {
    if (e.key === 'ArrowDown' && lastResults.length) { e.preventDefault(); selectedSearchIndex = Math.min(lastResults.length-1, selectedSearchIndex+1); updateSelectedResult(); }
    if (e.key === 'ArrowUp' && lastResults.length) { e.preventDefault(); selectedSearchIndex = Math.max(0, selectedSearchIndex-1); updateSelectedResult(); }
    if (e.key === 'Enter' && selectedSearchIndex >= 0) { e.preventDefault(); const d = lastResults[selectedSearchIndex]; closeSearch(); location.hash = routeFor(d.id); }
    if (e.key === 'Escape') closeSearch();
  });
  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); overlay.hidden ? openSearch() : closeSearch(); }
    else if (e.key === 'Escape' && !overlay.hidden) closeSearch();
  });

  const themeBtn = $('#themeToggle');
  function setTheme(t) { document.documentElement.dataset.theme = t; localStorage.setItem('dualj-dlr-theme', t); themeBtn.textContent = t === 'dark' ? 'Light' : 'Dark'; }
  const savedTheme = localStorage.getItem('dualj-dlr-theme');
  const initialTheme = savedTheme || (matchMedia('(prefers-color-scheme: light)').matches ? 'light' : 'dark');
  setTheme(initialTheme);
  themeBtn.addEventListener('click', () => setTheme(document.documentElement.dataset.theme === 'dark' ? 'light' : 'dark'));

  renderNav();
  window.addEventListener('hashchange', handleRoute);
  if (!location.hash) location.hash = routeFor(data.defaultDoc); else handleRoute();
})();
