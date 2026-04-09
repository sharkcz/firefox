// Diagnostic test for f32 import return bug
// Tests various scenarios to narrow down where the zero comes from

// Test 1: f32 import that returns a constant (not the arg)
var m1 = wasmTextToBinary(`(module
    (import "m" "ret99" (func $ret99 (result f32)))
    (func (export "test") (result f32)
        call $ret99
    )
)`);
var i1 = new WebAssembly.Instance(new WebAssembly.Module(m1), { m: { ret99: () => 99.5 } }).exports;
print("f32 import returning constant 99.5: " + i1.test());

// Test 2: f64 import that returns a constant (sanity check)
var m2 = wasmTextToBinary(`(module
    (import "m" "ret99" (func $ret99 (result f64)))
    (func (export "test") (result f64)
        call $ret99
    )
)`);
var i2 = new WebAssembly.Instance(new WebAssembly.Module(m2), { m: { ret99: () => 99.5 } }).exports;
print("f64 import returning constant 99.5: " + i2.test());

// Test 3: f32 import returning integer (42) - int32 path in convertValueToFloatingPoint
var m3 = wasmTextToBinary(`(module
    (import "m" "ret42" (func $ret42 (result f32)))
    (func (export "test") (result f32)
        call $ret42
    )
)`);
var i3 = new WebAssembly.Instance(new WebAssembly.Module(m3), { m: { ret42: () => 42 } }).exports;
print("f32 import returning integer 42: " + i3.test());

// Test 4: f32 import returning null (null path)
var m4 = wasmTextToBinary(`(module
    (import "m" "retnull" (func $retnull (result f32)))
    (func (export "test") (result f32)
        call $retnull
    )
)`);
var i4 = new WebAssembly.Instance(new WebAssembly.Module(m4), { m: { retnull: () => null } }).exports;
print("f32 import returning null: " + i4.test());

// Test 5: f32 import returning undefined (undefined path -> NaN)
var m5 = wasmTextToBinary(`(module
    (import "m" "retundef" (func $retundef (result f32)))
    (func (export "test") (result f32)
        call $retundef
    )
)`);
var i5 = new WebAssembly.Instance(new WebAssembly.Module(m5), { m: { retundef: () => undefined } }).exports;
print("f32 import returning undefined (expect NaN): " + i5.test());

// Test 6: f32 import returning boolean true (bool path)
var m6 = wasmTextToBinary(`(module
    (import "m" "rettrue" (func $rettrue (result f32)))
    (func (export "test") (result f32)
        call $rettrue
    )
)`);
var i6 = new WebAssembly.Instance(new WebAssembly.Module(m6), { m: { rettrue: () => true } }).exports;
print("f32 import returning true (expect 1): " + i6.test());

// Test 7: i32 import returning 42 (sanity check for non-float)
var m7 = wasmTextToBinary(`(module
    (import "m" "ret42" (func $ret42 (result i32)))
    (func (export "test") (result i32)
        call $ret42
    )
)`);
var i7 = new WebAssembly.Instance(new WebAssembly.Module(m7), { m: { ret42: () => 42 } }).exports;
print("i32 import returning 42: " + i7.test());

// Test 8: wasm f32 result from f64 conversion inside wasm (no import)
var m8 = wasmTextToBinary(`(module
    (func (export "test") (result f32)
        f64.const 42.5
        f32.demote_f64
    )
)`);
var i8 = new WebAssembly.Instance(new WebAssembly.Module(m8)).exports;
print("pure wasm f64->f32 demote 42.5: " + i8.test());

// Test 9: Store f32 result to memory and read it back as i32 to see raw bits
var m9 = wasmTextToBinary(`(module
    (import "m" "id" (func $id (param f32) (result f32)))
    (memory (export "mem") 1)
    (func (export "test") (param f32) (result i32)
        local.get 0
        call $id
        ;; store f32 result to memory
        i32.const 0
        local.get 0
        call $id
        f32.store
        ;; load back as i32
        i32.const 0
        i32.load
    )
)`);
var i9 = new WebAssembly.Instance(new WebAssembly.Module(m9), { m: { id: x => x } }).exports;
var rawBits = i9.test(42.5);
print("raw f32 bits of import id(42.5): 0x" + (rawBits >>> 0).toString(16));
print("  (expected 0x422a0000 for 42.5f)");

// Test 10: Same but for f64
var m10 = wasmTextToBinary(`(module
    (import "m" "id" (func $id (param f64) (result f64)))
    (memory (export "mem") 1)
    (func (export "test") (param f64) (result i32)
        ;; store f64 result to memory, return lower 32 bits
        i32.const 0
        local.get 0
        call $id
        f64.store
        i32.const 0
        i32.load
    )
    (func (export "testHi") (param f64) (result i32)
        ;; store f64 result to memory, return upper 32 bits
        i32.const 0
        local.get 0
        call $id
        f64.store
        i32.const 4
        i32.load
    )
)`);
var i10 = new WebAssembly.Instance(new WebAssembly.Module(m10), { m: { id: x => x } }).exports;
var lo = (i10.test(42.5) >>> 0).toString(16).padStart(8, '0');
var hi = (i10.testHi(42.5) >>> 0).toString(16).padStart(8, '0');
print("raw f64 bits of import id(42.5): 0x" + hi + lo);
print("  (expected 0x4045400000000000 for 42.5)");
