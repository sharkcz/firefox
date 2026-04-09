var m = new WebAssembly.Module(wasmTextToBinary(`(module (memory 1 1) (func (export "test") (memory.fill (i32.const 0xFF00) (i32.const 0x55) (i32.const 257))))`));
var i = new WebAssembly.Instance(m);
try { i.exports.test(); print("NO TRAP"); } catch(e) { print("TRAP: " + e.message); }
