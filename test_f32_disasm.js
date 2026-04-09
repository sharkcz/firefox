// Disassemble wasm f32 import to find where f1 gets clobbered
var importObj = { env: { f32id: x => x } };

var bytes = wasmTextToBinary(`(module
  (import "env" "f32id" (func $f32id (param f32) (result f32)))
  (func (export "test_f32") (param f32) (result f32)
    local.get 0
    call $f32id
  )
  (func (export "test_f64") (param f64) (result f64)
    local.get 0
  )
)`);

var mod = new WebAssembly.Module(bytes);
var inst = new WebAssembly.Instance(mod, importObj);

// First verify the bug
print("=== BUG VERIFICATION ===");
print("f32 identity via import: " + inst.exports.test_f32(42.5));
print("f64 identity (no import): " + inst.exports.test_f64(42.5));

// Disassemble the function body (baseline tier)
print("\n=== FUNCTION DISASSEMBLY (baseline) ===");
var funcDis = wasmDis(inst, {asString: true, tier: "baseline", kinds: "Function"});
print(funcDis);

// Disassemble the import exit stubs
print("\n=== IMPORT JIT EXIT STUBS ===");
var exitDis = wasmDis(inst, {asString: true, tier: "baseline", kinds: "ImportJitExit"});
print(exitDis);

// Disassemble import interp exit stubs
print("\n=== IMPORT INTERP EXIT STUBS ===");
var interpDis = wasmDis(inst, {asString: true, tier: "baseline", kinds: "ImportInterpExit"});
print(interpDis);

// Disassemble entry stubs
print("\n=== JIT ENTRY STUBS ===");
var jitEntryDis = wasmDis(inst, {asString: true, tier: "baseline", kinds: "JitEntry"});
print(jitEntryDis);

// Disassemble interp entry stubs
print("\n=== INTERP ENTRY STUBS ===");
var interpEntryDis = wasmDis(inst, {asString: true, tier: "baseline", kinds: "InterpEntry"});
print(interpEntryDis);
