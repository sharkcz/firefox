// Narrowing the f32 import return bug
// Key finding: f32 imports with NO ARGS work fine
// f32 imports WITH ARGS return 0

// Test A: f32 import with f32 param, JS returns constant (ignores arg)
var mA = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $fn
    )
)`);
var iA = new WebAssembly.Instance(new WebAssembly.Module(mA), { m: { fn: x => 99.5 } }).exports;
print("f32 import with f32 param, returns constant: " + iA.test(42.5));

// Test B: f32 import with i32 param, JS returns constant
var mB = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param i32) (result f32)))
    (func (export "test") (param i32) (result f32)
        local.get 0
        call $fn
    )
)`);
var iB = new WebAssembly.Instance(new WebAssembly.Module(mB), { m: { fn: x => 99.5 } }).exports;
print("f32 import with i32 param, returns constant: " + iB.test(42));

// Test C: f32 import with f32 param, JS identity
var mC = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $fn
    )
)`);
var iC = new WebAssembly.Instance(new WebAssembly.Module(mC), { m: { fn: x => x } }).exports;
print("f32 import with f32 param, identity: " + iC.test(42.5));

// Test D: f64 import with f64 param, JS identity (sanity check)
var mD = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f64) (result f64)))
    (func (export "test") (param f64) (result f64)
        local.get 0
        call $fn
    )
)`);
var iD = new WebAssembly.Instance(new WebAssembly.Module(mD), { m: { fn: x => x } }).exports;
print("f64 import with f64 param, identity: " + iD.test(42.5));

// Test E: f32 import with TWO f32 params, JS returns first
var mE = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32 f32) (result f32)))
    (func (export "test") (param f32 f32) (result f32)
        local.get 0
        local.get 1
        call $fn
    )
)`);
var iE = new WebAssembly.Instance(new WebAssembly.Module(mE), { m: { fn: (a, b) => a } }).exports;
print("f32 import 2 params, returns first: " + iE.test(42.5, 99.5));

// Test F: f32 import with f32 param, JS returns arg * 2
var mF = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $fn
    )
)`);
var iF = new WebAssembly.Instance(new WebAssembly.Module(mF), { m: { fn: x => x * 2 } }).exports;
print("f32 import with f32 param, returns x*2: " + iF.test(21.25));

// Test G: NO-PARAM f32 import (this works from earlier test)
var mG = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (result f32)))
    (func (export "test") (result f32)
        call $fn
    )
)`);
var iG = new WebAssembly.Instance(new WebAssembly.Module(mG), { m: { fn: () => 42.5 } }).exports;
print("f32 import no params, returns constant: " + iG.test());

// Test H: f32 result from raw memory store/load to check bits
var mH = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (memory (export "mem") 1)
    (func (export "test") (param f32) (result i32)
        i32.const 0
        local.get 0
        call $fn
        f32.store
        i32.const 0
        i32.load
    )
)`);
var iH = new WebAssembly.Instance(new WebAssembly.Module(mH), { m: { fn: x => x } }).exports;
var rawBits = (iH.test(42.5) >>> 0).toString(16);
print("raw f32 bits from identity import(42.5): 0x" + rawBits);
print("  (expected 0x422a0000 for 42.5f, 0x00000000 for 0.0f)");

// Also store what JS receives
var received = "not-called";
var mI = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $fn
    )
)`);
var iI = new WebAssembly.Instance(new WebAssembly.Module(mI), { m: { fn: x => { received = x; return x; } } }).exports;
print("f32 import identity result: " + iI.test(42.5));
print("  JS received: " + received + " (typeof: " + typeof received + ")");
