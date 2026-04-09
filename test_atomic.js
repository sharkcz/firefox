var mem = new WebAssembly.Memory({initial: 1, maximum: 1, shared: true});

// Test i32 full-width atomic add (works)
var mod = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i32)
       (i32.atomic.rmw.add (local.get 0) (i32.const 5))))`));
var ins = new WebAssembly.Instance(mod, {"": {memory: mem}});
var arr32 = new Int32Array(mem.buffer);
arr32[0] = 37;
var old = ins.exports.f(0);
print("i32.add old (should be 37): " + old + ", mem (should be 42): " + arr32[0]);

// Test i32.atomic.rmw8.add_u (sub-word: 8-bit)
var mod8 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i32)
       (i32.atomic.rmw8.add_u (local.get 0) (i32.const 5))))`));
var ins8 = new WebAssembly.Instance(mod8, {"": {memory: mem}});
var arr8 = new Uint8Array(mem.buffer);
arr8[0] = 37;
var old8 = ins8.exports.f(0);
print("i32.rmw8.add_u old (should be 37): " + old8 + ", mem (should be 42): " + arr8[0]);

// Test i32.atomic.rmw16.add_u (sub-word: 16-bit)
var mod16 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i32)
       (i32.atomic.rmw16.add_u (local.get 0) (i32.const 5))))`));
var ins16 = new WebAssembly.Instance(mod16, {"": {memory: mem}});
var arr16 = new Uint16Array(mem.buffer);
arr16[0] = 37;
var old16 = ins16.exports.f(0);
print("i32.rmw16.add_u old (should be 37): " + old16 + ", mem (should be 42): " + arr16[0]);

// Test i32.atomic.rmw8.xchg_u (sub-word exchange: 8-bit)
var modx8 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i32)
       (i32.atomic.rmw8.xchg_u (local.get 0) (i32.const 99))))`));
var insx8 = new WebAssembly.Instance(modx8, {"": {memory: mem}});
arr8[0] = 37;
var oldx8 = insx8.exports.f(0);
print("i32.rmw8.xchg_u old (should be 37): " + oldx8 + ", mem (should be 99): " + arr8[0]);

// Test i32.atomic.rmw8.cmpxchg_u (sub-word cmpxchg: 8-bit)
var modc8 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i32)
       (i32.atomic.rmw8.cmpxchg_u (local.get 0) (i32.const 37) (i32.const 42))))`));
var insc8 = new WebAssembly.Instance(modc8, {"": {memory: mem}});
arr8[0] = 37;
var oldc8 = insc8.exports.f(0);
print("i32.rmw8.cmpxchg_u old (should be 37): " + oldc8 + ", mem (should be 42): " + arr8[0]);

// Test i64 full-width
var mod64 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i64)
       (i64.atomic.rmw.add (local.get 0) (i64.const 5))))`));
var ins64 = new WebAssembly.Instance(mod64, {"": {memory: mem}});
var arr64 = new BigInt64Array(mem.buffer);
arr64[0] = 37n;
var old64 = ins64.exports.f(0);
print("i64.add old (should be 37): " + old64 + ", mem (should be 42): " + arr64[0]);

// Test i64.atomic.rmw8.add_u
var mod648 = new WebAssembly.Module(wasmTextToBinary(
    `(module
      (memory (import "" "memory") 1 1 shared)
      (func (export "f") (param i32) (result i64)
       (i64.atomic.rmw8.add_u (local.get 0) (i64.const 5))))`));
var ins648 = new WebAssembly.Instance(mod648, {"": {memory: mem}});
arr8[0] = 37;
var old648 = ins648.exports.f(0);
print("i64.rmw8.add_u old (should be 37): " + old648 + ", mem (should be 42): " + arr8[0]);
