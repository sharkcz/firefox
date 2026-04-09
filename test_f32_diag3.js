// Test whether wasm f32 value is correct BEFORE the import call
// Strategy: store f32 to memory first, then call import

// Test 1: Store f32 to memory then call import, compare
var m1 = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (memory (export "mem") 1)
    (func (export "test") (param f32) (result f32)
        ;; Store the arg to memory at offset 0
        i32.const 0
        local.get 0
        f32.store
        ;; Now call the import with the same arg
        local.get 0
        call $fn
        ;; Store the import result to memory at offset 4
        local.set 0    ;; save result
        i32.const 4
        local.get 0
        f32.store
        ;; Return the import result
        local.get 0
    )
    (func (export "readBits") (param i32) (result i32)
        local.get 0
        i32.load
    )
)`);

var jsReceived = "?";
var i1 = new WebAssembly.Instance(new WebAssembly.Module(m1), {
    m: { fn: x => { jsReceived = x; return 77.5; } }
}).exports;

var result = i1.test(42.5);
var argBits = (i1.readBits(0) >>> 0).toString(16);
var retBits = (i1.readBits(4) >>> 0).toString(16);
print("wasm stored arg bits: 0x" + argBits + " (expect 0x422a0000 for 42.5f)");
print("JS received: " + jsReceived);
print("wasm stored return bits: 0x" + retBits);
print("JS result: " + result);

// Test 2: Same but with f64 for comparison
var m2 = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f64) (result f64)))
    (memory (export "mem") 1)
    (func (export "test") (param f64) (result f64)
        ;; Store the arg to memory at offset 0
        i32.const 0
        local.get 0
        f64.store
        ;; Now call the import with the same arg
        local.get 0
        call $fn
        ;; Store the import result to memory at offset 16
        local.set 0
        i32.const 16
        local.get 0
        f64.store
        ;; Return the import result
        local.get 0
    )
    (func (export "readBits") (param i32) (result i32)
        local.get 0
        i32.load
    )
)`);

var jsReceived2 = "?";
var i2 = new WebAssembly.Instance(new WebAssembly.Module(m2), {
    m: { fn: x => { jsReceived2 = x; return 77.5; } }
}).exports;

var result2 = i2.test(42.5);
var argLo = (i2.readBits(0) >>> 0).toString(16).padStart(8, '0');
var argHi = (i2.readBits(4) >>> 0).toString(16).padStart(8, '0');
var retLo = (i2.readBits(16) >>> 0).toString(16).padStart(8, '0');
var retHi = (i2.readBits(20) >>> 0).toString(16).padStart(8, '0');
print("\nf64 wasm stored arg bits: 0x" + argHi + argLo + " (expect 0x4045400000000000)");
print("f64 JS received: " + jsReceived2);
print("f64 wasm stored return bits: 0x" + retHi + retLo);
print("f64 JS result: " + result2);

// Test 3: wasm f32 identity with no import (pure wasm) - sanity
var m3 = wasmTextToBinary(`(module
    (memory (export "mem") 1)
    (func (export "test") (param f32) (result f32)
        local.get 0
    )
    (func (export "storeBits") (param f32) (result i32)
        i32.const 0
        local.get 0
        f32.store
        i32.const 0
        i32.load
    )
)`);
var i3 = new WebAssembly.Instance(new WebAssembly.Module(m3)).exports;
var pureBits = (i3.storeBits(42.5) >>> 0).toString(16);
print("\npure wasm f32 bits of 42.5: 0x" + pureBits + " (expect 0x422a0000)");
print("pure wasm f32 identity: " + i3.test(42.5));
