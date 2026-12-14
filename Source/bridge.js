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
    var json;
    try { json = JSON.stringify(mem); } catch (e) { return; }
    try { sessionStorage.setItem(SKEY, json); } catch (e) {}
    emit('ma_state', { json: json, gen: CFG.gen | 0 });
  }
  function dirty() { if (!saveTimer) saveTimer = setTimeout(persistNow, 400); }
  window.addEventListener('pagehide', function () { if (saveTimer) { clearTimeout(saveTimer); persistNow(); } });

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
    version: '1.0.0',
    appId: CFG.appId || '',
    host: 'VST3',
    getTransport: function () { return transport; },
    onTransport: function (fn) { if (typeof fn === 'function') tListeners.push(fn); }
  });

  window.addEventListener('DOMContentLoaded', function () { emit('ma_ready', { appId: CFG.appId || '' }); });
})();
