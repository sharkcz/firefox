// Test 1: pure wasm f32 operations, no imports
let m1 = wasmTextToBinary(`(module
    (func (export "neg") (param f32) (result f32)
        local.get 0
        f32.neg
    )
    (func (export "const42") (result f32)
        f32.const 42
    )
    (func (export "identity") (param f32) (result f32)
        local.get 0
    )
)`);
let i1 = new WebAssembly.Instance(new WebAssembly.Module(m1)).exports;
print("pure wasm neg(-42) = " + i1.neg(-42));
print("pure wasm const42 = " + i1.const42());
print("pure wasm identity(3.14) = " + i1.identity(3.14));
print("pure wasm identity(NaN) = " + i1.identity(NaN));

// Test 2: wasm f32 with import
let m2 = wasmTextToBinary(`(module
    (import "m" "id" (func $id (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $id
    )
)`);
let i2 = new WebAssembly.Instance(new WebAssembly.Module(m2), { m: { id: x => x } }).exports;
print("import id(42.5) = " + i2.test(42.5));
print("import id(NaN) = " + i2.test(NaN));

// Test 3: wasm f32 with import, but return type is f64
let m3 = wasmTextToBinary(`(module
    (import "m" "id" (func $id (param f64) (result f64)))
    (func (export "test") (param f64) (result f64)
        local.get 0
        call $id
    )
)`);
let i3 = new WebAssembly.Instance(new WebAssembly.Module(m3), { m: { id: x => x } }).exports;
print("f64 import id(42.5) = " + i3.test(42.5));
print("f64 import id(NaN) = " + i3.test(NaN));
