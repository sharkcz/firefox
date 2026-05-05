// ==UserScript==
// @name         LC1 Ion miscompile debugger
// @match        https://grantkot.com/lc1/*
// @run-at       document-start
// @grant        none
// ==/UserScript==
(function () {
  'use strict';

  function lcTrunc(f) {
    if (!isFinite(f) || isNaN(f)) return (f < 0 || isNaN(f)) ? 0 : 255;
    return Math.trunc(Math.max(0, Math.min(255, f))) | 0;
  }
  const hex = v => '0x' + (v >>> 0).toString(16).padStart(8, '0');

  function dumpState(mem, simPtr, label) {
    const u32 = new Uint32Array(mem.buffer);
    const f32 = new Float32Array(mem.buffer);
    const si = simPtr >>> 2;
    const BASE = u32[si + 15];
    const fw = [f32[si+16], f32[si+17], f32[si+18], f32[si+19], f32[si+20], f32[si+21]];
    const xF = [fw[0], fw[1], fw[2], fw[3]];
    const yF = [fw[1], fw[2], fw[3], fw[4]];
    const zF = [fw[2], fw[3], fw[4], fw[5]];
    const xI = xF.map(lcTrunc), yI = yF.map(lcTrunc), zI = zF.map(lcTrunc);
    const lin  = xI.map((x, i) => (x * 18 + yI[i] + zI[i] * 324) >>> 0);
    const addr = lin.map(l => (BASE + (((l | 0) << 4) >>> 0) + 304) >>> 0);
    const msz  = mem.buffer.byteLength;
    const oob  = addr.reduce((a, v, i) => { if (v >= msz) a.push(i); return a; }, []);

    const color = oob.length ? 'red' : lin.some(l => l > 5831) ? 'orange' : 'green';
    console.group('%c[lc-debug] ' + label, 'color:' + color + ';font-weight:bold');
    console.log('  sim:', hex(simPtr), '  BASE:', hex(BASE), '  mem:', hex(msz));
    console.log('  raw f32 @sim+64..84:', fw.map(f => f.toFixed(3)).join(', '));
    console.log('  X:', xF.map(f => f.toFixed(3)).join(', '), '→ i32:', xI.join(', '));
    console.log('  Y:', yF.map(f => f.toFixed(3)).join(', '), '→ i32:', yI.join(', '));
    console.log('  Z:', zF.map(f => f.toFixed(3)).join(', '), '→ i32:', zI.join(', '));
    console.log('  linear (X*18+Y+Z*324):', lin.join(', '), '  (valid 18³ range: 0–5831)');
    console.log('  v128.load+304 addrs:', addr.map(hex).join(', '));
    if (oob.length)
      console.error('  OOB lanes:', oob.join(', '),
        '  overflow:', (addr[oob[0]] - msz) >>> 0, 'bytes past mem end');
    else if (lin.some(l => l > 5831))
      console.warn('  Coord > 5831 (outside 18³ grid) — wrong value, no mem trap expected');
    else
      console.log('  All in-bounds — Ion likely corrupts an intermediate v128, not the sim inputs');
    console.log('  Replay:\n' +
      '    viewF32[(SIM_OFF+64)>>2]=' + fw[0] + ';' +
      ' viewF32[(SIM_OFF+68)>>2]=' + fw[1] + ';' +
      ' viewF32[(SIM_OFF+72)>>2]=' + fw[2] + ';\n' +
      '    /* +76:' + fw[3] + ' +80:' + fw[4] + ' +84:' + fw[5] + ' */' +
      '    view32[(SIM_OFF+60)>>2]=0x' + BASE.toString(16) + ';');
    console.groupEnd();
    return { simPtr, BASE, fw, xI, yI, zI, lin, addr, msz, oob };
  }

  for (const m of ['instantiateStreaming', 'instantiate']) {
    const orig = WebAssembly[m];
    WebAssembly[m] = async function (...args) {
      const r = await orig.apply(this, args);
      const inst = r.instance || r;
      const realExp = inst && inst.exports;
      if (!realExp || typeof realExp.stepSimulator !== 'function') return r;

      // WebAssembly exports are non-writable/non-configurable by spec — direct
      // assignment throws. Instead, proxy the exports object so Emscripten reads
      // our wrapper when it accesses instance.exports.stepSimulator.
      // lc.wasm uses a shared memory that is IMPORTED (Emscripten pthread model),
      // not exported. Fish it out of the import object (args[1]).
      let wasmMem = realExp.memory;
      if (!wasmMem) {
        const importObj = args[1];
        if (importObj) {
          for (const ns of Object.values(importObj)) {
            if (ns && ns.memory instanceof WebAssembly.Memory) { wasmMem = ns.memory; break; }
          }
        }
      }

      const origStep = realExp.stepSimulator;
      let callN = 0, trapN = 0;

      function wrappedStep(simPtr) {
        callN++;
        window.__lcLastSimPtr = simPtr;
        if (window.__lcProbeMode && callN % (window.__lcProbeInterval || 500) === 0)
          dumpState(wasmMem, simPtr, 'probe #' + callN);
        try {
          return origStep(simPtr);
        } catch (e) {
          trapN++;
          window.__lcLastTrap = dumpState(wasmMem, simPtr, 'TRAP #' + trapN + ' — ' + e.message);
          if (trapN >= 5) console.warn('[lc-debug] 5 traps, capture stopped');
          throw e;
        }
      }

      // Proxy invariant: for non-writable/non-configurable properties the get trap
      // must return the exact target value — we can't lie. Instead, copy all wasm
      // exports to a new plain object (whose properties are writable by default),
      // then replace stepSimulator on the copy.
      const fakeExp = Object.assign(Object.create(null), realExp);
      fakeExp.stepSimulator = wrappedStep;

      window.__lcMem  = wasmMem;
      window.__lcDump = p => dumpState(wasmMem, p, 'manual');
      console.log('[lc-debug] captured + patched via WebAssembly.' + m);
      console.log('  • Trap caught    → inspect window.__lcLastTrap');
      console.log('  • Page hangs     → window.__lcProbeMode=true; window.__lcProbeInterval=200;');
      console.log('  • Manual dump    → window.__lcDump(simPtr)');

      const fakeInst = { exports: fakeExp };
      return r.instance ? { module: r.module, instance: fakeInst } : { exports: fakeExp };
    };
  }

  // Worker OOB errors propagate to the main thread as error/unhandledrejection events.
  // stepSimulator saves the last simPtr it dispatched, so we can snapshot memory
  // at that pointer even though the actual crash happened inside a pthread.
  function onWorkerOOB(msg) {
    if (!msg || !msg.includes('index out of bounds')) return;
    const mem = window.__lcMem;
    const simPtr = window.__lcLastSimPtr;
    if (!mem) { console.warn('[lc-debug] worker OOB but no memory captured yet'); return; }
    if (simPtr == null) { console.warn('[lc-debug] worker OOB but stepSimulator never called'); return; }
    console.warn('[lc-debug] worker OOB detected — dumping sim state from last stepSimulator call');
    window.__lcLastWorkerOOB = dumpState(mem, simPtr, 'worker OOB (simPtr=' + hex(simPtr) + ')');
  }

  window.addEventListener('error', e => onWorkerOOB(e.message), true);
  window.addEventListener('unhandledrejection', e => {
    const msg = e.reason && (e.reason.message || String(e.reason));
    onWorkerOOB(msg);
  }, true);

  console.log('[lc-debug] WebAssembly hooks active');
})();
