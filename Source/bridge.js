/* MusicApps VST3 host bridge.
   Injected before the app's own scripts. The app HTML is not modified.
   - Web MIDI shim: adds "Host MIDI In/Out (Studio One)" ports (optionally merged with real hardware ports).
   - Per-instance localStorage, saved inside the Studio One song via the plugin state.
   - window.MusicAppsHost: read-only host transport info for future use. */
(function () {
  'use strict';
  if (window.__MA_BRIDGE__) return;
  window.__MA_BRIDGE__ = true;

  var CFG = window.__MA_CFG__ || {};
  var B = (window.__JUCE__ && window.__JUCE__.backend) || null;
  var ORIGIN = performance.timeOrigin;
  var hasOwn = Object.prototype.hasOwnProperty;
  function nowEpoch() { return ORIGIN + performance.now(); }
  function emit(id, obj) { try { if (B) B.emitEvent(id, obj); } catch (e) {} }
  /** Runs fn as soon as <html> exists (the bridge runs before the document is parsed). */
  function whenRoot(fn) {
    if (document.documentElement) { try { fn(); } catch (e) { console.error(e); } return; }
    var mo = new MutationObserver(function () {
      if (!document.documentElement) return;
      mo.disconnect();
      try { fn(); } catch (e) { console.error(e); }
    });
    mo.observe(document, { childList: true });
  }

  /* ------------------------------------------------------------------ storage */
  var SKEY = '__musicapps_instance_ls__';
  var prefixes = (CFG.lsPrefixes || []).filter(Boolean);
  function ours(k) {
    if (!prefixes.length) return true;
    for (var i = 0; i < prefixes.length; i++) if (k.indexOf(prefixes[i]) === 0) return true;
    return false;
  }
  var realLS = null;
  try { realLS = window.localStorage; } catch (e) {}

  // In-place restore (song load / Reload): the plugin sends ma_restore, we park the data in
  // sessionStorage and reload the page, so the WebView itself is never re-created.
  var RKEY = '__musicapps_restore_cfg__';
  try {
    var rc = sessionStorage.getItem(RKEY);
    if (rc) {
      rc = JSON.parse(rc);
      if (typeof rc.gen === 'number') CFG.gen = rc.gen;
      if (typeof rc.hwMidi === 'boolean') CFG.hwMidi = rc.hwMidi;
    }
  } catch (e) {}
  if (B) {
    B.addEventListener('ma_restore', function (o) {
      try {
        var json = (o && typeof o.json === 'string' && o.json) ? o.json : '{}';
        try { JSON.parse(json); } catch (x) { json = '{}'; }
        sessionStorage.setItem(SKEY, json);
        sessionStorage.setItem(RKEY, JSON.stringify({ gen: o && o.gen | 0, hwMidi: !!(o && o.hwMidi) }));
      } catch (e) {}
      window.__MA_RELOADING__ = true;
      if (saveTimer) { clearTimeout(saveTimer); saveTimer = 0; }
      location.reload();
    });
  }

  var mem = null;
  try { var ss = sessionStorage.getItem(SKEY); if (ss) mem = JSON.parse(ss); } catch (e) {}
  if (!mem && CFG.snapshot && typeof CFG.snapshot === 'object') mem = CFG.snapshot;
  if (!mem) {
    /* New instance: start from the last-used settings on this PC (same as the standalone app). */
    mem = {};
    try {
      for (var i = 0; realLS && i < realLS.length; i++) {
        var k0 = realLS.key(i);
        if (k0 !== SKEY && ours(k0)) mem[k0] = realLS.getItem(k0);
      }
    } catch (e) {}
  }

  var saveTimer = 0;
  function persistNow() {
    saveTimer = 0;
    if (window.__MA_RELOADING__) return;
    var json;
    try { json = JSON.stringify(mem); } catch (e) { return; }
    try { sessionStorage.setItem(SKEY, json); } catch (e) {}
    emit('ma_state', { json: json, gen: CFG.gen | 0 });
  }
  function dirty() { if (!saveTimer) saveTimer = setTimeout(persistNow, 400); }
  window.addEventListener('pagehide', function () {
    if (window.__MA_RELOADING__) return;   // restoring: keep the data the plugin just handed over
    if (saveTimer) { clearTimeout(saveTimer); persistNow(); }
  });

  function InstanceStorage() {}
  InstanceStorage.prototype.getItem = function (k) { k = String(k); return hasOwn.call(mem, k) ? mem[k] : null; };
  InstanceStorage.prototype.setItem = function (k, v) {
    k = String(k); v = String(v); mem[k] = v;
    try { if (realLS) realLS.setItem(k, v); } catch (e) {}   /* keeps "last used" defaults for new instances */
    dirty();
  };
  InstanceStorage.prototype.removeItem = function (k) {
    k = String(k); delete mem[k];
    try { if (realLS) realLS.removeItem(k); } catch (e) {}
    dirty();
  };
  InstanceStorage.prototype.clear = function () { mem = {}; dirty(); };
  InstanceStorage.prototype.key = function (i) { var ks = Object.keys(mem); return i >= 0 && i < ks.length ? ks[i] : null; };
  Object.defineProperty(InstanceStorage.prototype, 'length', { get: function () { return Object.keys(mem).length; } });

  var store = new InstanceStorage();
  var lsProxy = new Proxy(store, {
    get: function (t, p) {
      if (p in t) { var v = t[p]; return typeof v === 'function' ? v.bind(t) : v; }
      if (typeof p === 'string' && hasOwn.call(mem, p)) return mem[p];
      return undefined;
    },
    set: function (t, p, v) { if (typeof p === 'string') t.setItem(p, v); return true; },
    deleteProperty: function (t, p) { if (typeof p === 'string') t.removeItem(p); return true; },
    has: function (t, p) { return (p in t) || (typeof p === 'string' && hasOwn.call(mem, p)); },
    ownKeys: function () { return Object.keys(mem); },
    getOwnPropertyDescriptor: function (t, p) {
      if (typeof p === 'string' && hasOwn.call(mem, p)) return { value: mem[p], writable: true, enumerable: true, configurable: true };
      return undefined;
    }
  });
  try {
    Object.defineProperty(window, 'localStorage', { configurable: true, enumerable: true, get: function () { return lsProxy; } });
  } catch (e) { console.warn('[MusicApps] could not isolate localStorage', e); }

  /* ------------------------------------------------------------------ MIDI */
  var HOST_IN_ID = 'musicapps-host-in', HOST_OUT_ID = 'musicapps-host-out';

  function definePortProps(p, id, name, type) {
    p.id = id; p.name = name; p.manufacturer = 'MusicApps VST3'; p.version = '1.0';
    p.type = type; p.state = 'connected'; p.connection = 'open'; p.onstatechange = null;
    p.open = function () { return Promise.resolve(p); };
    p.close = function () { return Promise.resolve(p); };
  }

  var hostIn = new EventTarget();
  definePortProps(hostIn, HOST_IN_ID, 'Host MIDI In (Studio One)', 'input');
  var inHandler = null;
  Object.defineProperty(hostIn, 'onmidimessage', {
    get: function () { return inHandler; },
    set: function (f) { inHandler = typeof f === 'function' ? f : null; }
  });

  function deliverIn(item) {
    var t = item[0], bytes = new Uint8Array(item.length - 1);
    for (var i = 1; i < item.length; i++) bytes[i - 1] = item[i] & 255;
    var ev = new Event('midimessage');
    var ts = t - ORIGIN;
    Object.defineProperty(ev, 'data', { value: bytes });
    Object.defineProperty(ev, 'timeStamp', { value: ts });
    Object.defineProperty(ev, 'receivedTime', { value: ts });
    try { hostIn.dispatchEvent(ev); } catch (e) { console.error(e); }
    if (inHandler) { try { inHandler.call(hostIn, ev); } catch (e) { console.error(e); } }
  }

  var outQ = [], flushQueued = false;
  function flushOut() {
    flushQueued = false;
    if (!outQ.length) return;
    var batch = outQ; outQ = [];
    emit('ma_midi', { m: batch });
  }
  var hostOut = new EventTarget();
  definePortProps(hostOut, HOST_OUT_ID, 'Host MIDI Out (Studio One)', 'output');
  hostOut.send = function (data, timestamp) {
    var n = data ? data.length : 0;
    if (!n) return;
    var st = data[0] & 255;
    if (st === 0xF0) throw new DOMException('System exclusive is not enabled on the host port.', 'InvalidAccessError');
    var t = (typeof timestamp === 'number' && timestamp > 0) ? ORIGIN + timestamp : nowEpoch();
    var item = [t];
    for (var i = 0; i < n; i++) {
      var b = data[i] | 0;
      if (i > 0 && b >= 0x80 && b !== 0xF7) {        /* several messages packed in one send */
        outQ.push(item); item = [t];
      }
      item.push(b & 255);
    }
    outQ.push(item);
    if (!flushQueued) { flushQueued = true; queueMicrotask(flushOut); }
  };
  hostOut.clear = function () { outQ = []; emit('ma_clear', {}); };

  if (B) {
    B.addEventListener('ma_midi_in', function (o) {
      var m = o && o.m;
      if (!m) return;
      for (var i = 0; i < m.length; i++) deliverIn(m[i]);
    });
  }

  var origRMA = navigator.requestMIDIAccess ? navigator.requestMIDIAccess.bind(navigator) : null;
  var accessPromise = null;

  function buildAccess() {
    var hw = null;
    var hwP = (CFG.hwMidi && origRMA)
      ? Promise.race([
          origRMA({ sysex: false }).catch(function () { return null; }),
          new Promise(function (r) { setTimeout(function () { r(null); }, 2500); })
        ])
      : Promise.resolve(null);

    return hwP.then(function (real) {
      hw = real;
      var access = new EventTarget();
      var onSC = null;
      Object.defineProperty(access, 'onstatechange', { get: function () { return onSC; }, set: function (f) { onSC = typeof f === 'function' ? f : null; } });
      access.sysexEnabled = false;
      function mapOf(hostPort, realMap) {
        var m = new Map();
        m.set(hostPort.id, hostPort);
        if (realMap) realMap.forEach(function (p, id) { if (!m.has(id)) m.set(id, p); });
        return m;
      }
      Object.defineProperty(access, 'inputs', { get: function () { return mapOf(hostIn, hw && hw.inputs); } });
      Object.defineProperty(access, 'outputs', { get: function () { return mapOf(hostOut, hw && hw.outputs); } });
      if (hw) {
        hw.onstatechange = function (e) {
          try { access.dispatchEvent(new e.constructor(e.type, e)); } catch (x) {}
          if (onSC) { try { onSC.call(access, e); } catch (x) { console.error(x); } }
        };
      }
      return access;
    });
  }

  try {
    Object.defineProperty(navigator, 'requestMIDIAccess', {
      configurable: true, writable: true,
      value: function () { if (!accessPromise) accessPromise = buildAccess(); return accessPromise; }
    });
  } catch (e) { console.warn('[MusicApps] could not install MIDI shim', e); }

  if (navigator.permissions && navigator.permissions.query) {
    var origQuery = navigator.permissions.query.bind(navigator.permissions);
    try {
      navigator.permissions.query = function (d) {
        if (d && d.name === 'midi' && !d.sysex) {
          var st = new EventTarget(); st.state = 'granted'; st.name = 'midi'; st.onchange = null;
          return Promise.resolve(st);
        }
        return origQuery(d);
      };
    } catch (e) {}
  }

  /* ------------------------------------------------------------------ native calls */
  var nfNext = 1000000, nfWait = {};
  if (B) {
    B.addEventListener('__juce__complete', function (o) {
      if (!o || !hasOwn.call(nfWait, o.promiseId)) return;
      var res = nfWait[o.promiseId]; delete nfWait[o.promiseId]; res(o.result);
    });
  }
  function callNative(name) {
    var params = Array.prototype.slice.call(arguments, 1);
    if (!B) return Promise.resolve(null);
    return new Promise(function (resolve) {
      var id = nfNext++; nfWait[id] = resolve;
      emit('__juce__invoke', { name: name, params: params, resultId: id });
    });
  }

  /* ------------------------------------------------------------------ toast */
  var toastEl = null, toastTimer = 0;
  function toast(msg, ms) {
    try {
      if (!toastEl) {
        toastEl = document.createElement('div');
        toastEl.setAttribute('data-musicapps', 'toast');
        toastEl.style.cssText = 'position:fixed;left:50%;bottom:14px;transform:translateX(-50%);z-index:2147483647;' +
          'background:rgba(20,22,26,.94);color:#f2f2f2;font:13px/1.35 system-ui,Segoe UI,sans-serif;padding:8px 14px;' +
          'border-radius:8px;box-shadow:0 4px 18px rgba(0,0,0,.45);pointer-events:none;max-width:80vw;transition:opacity .2s';
        (document.body || document.documentElement).appendChild(toastEl);
      }
      toastEl.textContent = msg; toastEl.style.opacity = '1';
      clearTimeout(toastTimer);
      toastTimer = setTimeout(function () { if (toastEl) toastEl.style.opacity = '0'; }, ms || 2600);
    } catch (e) {}
  }

  /* ------------------------------------------------------------------ files to disk (Renders bar) */
  function toU8(x) {
    if (x instanceof Uint8Array) return Promise.resolve(x);
    if (x instanceof ArrayBuffer) return Promise.resolve(new Uint8Array(x));
    if (ArrayBuffer.isView(x)) return Promise.resolve(new Uint8Array(x.buffer, x.byteOffset, x.byteLength));
    if (x && typeof x.arrayBuffer === 'function') return x.arrayBuffer().then(function (b) { return new Uint8Array(b); });
    if (typeof x === 'string') return Promise.resolve(new TextEncoder().encode(x));
    return Promise.reject(new Error('unsupported data'));
  }
  function b64(u8) {
    var s = '';
    for (var i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000));
    return btoa(s);
  }
  /** Saves bytes as a file in this app's Renders folder and lists it in the plugin's Renders bar.
      group: optional folder/batch name. Resolves {path} or {error}. */
  function saveFile(name, data, group) {
    if (!B) return Promise.resolve({ error: 'no host' });
    return toU8(data).then(function (u8) {
      return callNative('ma_fileBegin', String(name || 'render.wav'), String(group || '')).then(function (id) {
        if (id == null || id < 0) return { error: 'could not create file' };
        var CH = 1 << 19, off = 0;
        function next() {
          if (off >= u8.length) return callNative('ma_fileEnd', id);
          var part = u8.subarray(off, off + CH); off += CH;
          return callNative('ma_fileChunk', id, b64(part)).then(function (ok) {
            if (!ok) return callNative('ma_fileEnd', -id).then(function () { return { error: 'write failed' }; });
            return next();
          });
        }
        return next();
      });
    }).catch(function (e) { return { error: String(e && e.message || e) }; });
  }
  function dragFiles(paths) { return callNative('ma_dragFiles', paths || []); }

  // 1) Downloads (exports, kits, stems): <a download href="blob:..."> -> Renders bar instead of the Downloads folder.
  function captureDownload(a) {
    var name = a.getAttribute('download') || 'download', href = a.href;
    toast('Rendering "' + name + '"…', 8000);
    fetch(href).then(function (r) { return r.blob(); })
      .then(function (b) { return saveFile(name, b, ''); })
      .then(function (r) {
        if (r && r.path) toast('Saved "' + name + '" — drag it from the Renders bar onto a Studio One track');
        else toast('Could not save "' + name + '": ' + (r && r.error || 'unknown error'), 5000);
      })
      .catch(function (e) { toast('Could not save "' + name + '": ' + e, 5000); });
  }
  function isBlobDownload(a) {
    return a && a.tagName === 'A' && a.hasAttribute('download') && /^(blob|data):/i.test(a.href || '');
  }
  if (B) {
    var origClick = HTMLAnchorElement.prototype.click;
    HTMLAnchorElement.prototype.click = function () {
      if (isBlobDownload(this)) { captureDownload(this); return; }
      return origClick.apply(this, arguments);
    };
    document.addEventListener('click', function (e) {
      var a = e.target && e.target.closest ? e.target.closest('a[download]') : null;
      if (isBlobDownload(a)) { e.preventDefault(); captureDownload(a); }
    }, true);
  }

  // 2) Drag out: the app's own DownloadURL drag data is rendered to a file and dragged natively.
  var lastDownloadUrl = null;
  try {
    var origSetData = DataTransfer.prototype.setData;
    DataTransfer.prototype.setData = function (type, val) {
      if (String(type).toLowerCase() === 'downloadurl') lastDownloadUrl = String(val);
      return origSetData.apply(this, arguments);
    };
  } catch (e) {}
  function parseDownloadUrl(v) {
    var m = /^([^:]*):([^:]*):(.*)$/.exec(v || '');
    return m ? { name: m[2], url: m[3] } : null;
  }
  function renderAndDrag(info, buttonHeld) {
    return fetch(info.url).then(function (r) { return r.blob(); })
      .then(function (b) { return saveFile(info.name, b, 'Drags'); })
      .then(function (r) {
        if (!r || !r.path) { toast('Could not render "' + info.name + '"', 4000); return; }
        if (buttonHeld()) dragFiles([r.path]);
        else toast('"' + info.name + '" is in the Renders bar — drag it onto a track');
      });
  }

  // ChopShop pads: a small handle on each pad drags the slice to Studio One; plain pad drag still reorders pads.
  if (B && CFG.dragHandles) {
    var mouseHeld = false;
    window.addEventListener('mouseup', function () { mouseHeld = false; }, true);
    window.addEventListener('blur', function () { mouseHeld = false; });
    var style = document.createElement('style');
    style.setAttribute('data-musicapps', 'drag');
    style.textContent = '.musicapps-drag{position:absolute;right:3px;bottom:3px;width:18px;height:18px;border-radius:4px;' +
      'display:flex;align-items:center;justify-content:center;font:12px/1 system-ui;cursor:grab;z-index:5;' +
      'background:rgba(0,0,0,.35);color:#fff;opacity:.55}.musicapps-drag:hover{opacity:1}';
    whenRoot(function () { (document.head || document.documentElement).appendChild(style); });
    var addHandles = function () {
      if (!document.body) return;
      var pads = document.querySelectorAll(CFG.dragHandles);
      for (var i = 0; i < pads.length; i++) {
        var p = pads[i];
        if (p.querySelector('.musicapps-drag')) continue;
        if (getComputedStyle(p).position === 'static') p.style.position = 'relative';
        var h = document.createElement('div');
        h.className = 'musicapps-drag'; h.title = 'Drag this slice onto a Studio One track'; h.textContent = '⇲';
        h.setAttribute('draggable', 'false');
        p.appendChild(h);
      }
    };
    document.addEventListener('mousedown', function (e) {
      var h = e.target && e.target.closest ? e.target.closest('.musicapps-drag') : null;
      if (!h) return;
      e.preventDefault(); e.stopPropagation();
      mouseHeld = true;
      var pad = h.parentElement;
      // Ask the app for its slice exactly as a normal drag would, through a synthetic dragstart.
      lastDownloadUrl = null;
      var dt = new DataTransfer();
      try { pad.dispatchEvent(new DragEvent('dragstart', { bubbles: true, cancelable: true, dataTransfer: dt })); } catch (x) {}
      try { pad.dispatchEvent(new DragEvent('dragend', { bubbles: true, cancelable: true, dataTransfer: dt })); } catch (x) {}
      var info = parseDownloadUrl(lastDownloadUrl);
      if (!info) { toast('Load audio and chop it first'); return; }
      renderAndDrag(info, function () { return mouseHeld; });
    }, true);
    whenRoot(function () { new MutationObserver(addHandles).observe(document.documentElement, { childList: true, subtree: true }); });
    window.addEventListener('DOMContentLoaded', addHandles);
  }

  // Crate Lab: provide the desktop-app bridge it already supports (saveFile / chooseFolder).
  if (B && CFG.crateLabApi && !window.crateLab) {
    var batch = 0;
    window.crateLab = {
      saveFile: function (name, bytes, dir) {
        return saveFile(name, bytes, dir || '').then(function (r) {
          if (r && r.path) toast('Saved "' + name + '" to the Renders bar');
          return !!(r && r.path);
        });
      },
      chooseFolder: function () {
        var d = new Date(), pad2 = function (n) { return (n < 10 ? '0' : '') + n; };
        return Promise.resolve('Crate Lab ' + pad2(d.getHours()) + '-' + pad2(d.getMinutes()) + '-' + pad2(d.getSeconds()) + (batch++ ? ' ' + batch : ''));
      }
    };
  }

  /* ------------------------------------------------------------------ skins */
  var skinStyle = null;
  function applySkin(skin) {
    try {
      var map = CFG.skinMap || {};
      var css = '';
      if (skin && skin.id && skin.id !== 'original') {
        for (var v in map) {
          if (!hasOwn.call(map, v)) continue;
          var val = skin[map[v]];
          if (val) css += v + ':' + val + ' !important;';
        }
      }
      if (!skinStyle) {
        skinStyle = document.createElement('style');
        skinStyle.setAttribute('data-musicapps', 'skin');
      }
      skinStyle.textContent = css ? 'html:root{' + css + '}' : '';
      var parent = document.head || document.documentElement;
      if (!parent) return;
      if (skinStyle.parentNode !== parent || parent.lastElementChild !== skinStyle) parent.appendChild(skinStyle);
      document.documentElement.setAttribute('data-musicapps-skin', (skin && skin.id) || 'original');
    } catch (e) {}
  }
  whenRoot(function () { applySkin(CFG.skin); });
  window.addEventListener('DOMContentLoaded', function () { applySkin(CFG.skin); });
  if (B) B.addEventListener('ma_skin', function (s) { CFG.skin = s; applySkin(s); });

  /* ------------------------------------------------------------------ host info */
  var transport = { playing: false, bpm: 120, ppq: 0, time: 0 };
  var tListeners = [];
  if (B) {
    B.addEventListener('ma_transport', function (o) {
      if (!o) return;
      transport = { playing: !!o.playing, bpm: +o.bpm || 120, ppq: +o.ppq || 0, time: (+o.t || nowEpoch()) - ORIGIN };
      for (var i = 0; i < tListeners.length; i++) { try { tListeners[i](transport); } catch (e) {} }
    });
  }
  window.MusicAppsHost = Object.freeze({
    version: '1.1.0',
    appId: CFG.appId || '',
    host: 'VST3',
    getTransport: function () { return transport; },
    onTransport: function (fn) { if (typeof fn === 'function') tListeners.push(fn); },
    saveFile: saveFile,            // (name, bytes|Blob, group) -> Promise<{path}|{error}>
    dragFiles: dragFiles,          // ([paths]) start a native drag (mouse button must be down)
    getSkin: function () { return CFG.skin || { id: 'original' }; },
    onSkin: function (fn) { if (typeof fn === 'function' && B) B.addEventListener('ma_skin', fn); },
    toast: toast
  });

  window.addEventListener('DOMContentLoaded', function () { emit('ma_ready', { appId: CFG.appId || '' }); });
})();
