// Dump ALL wasm code kinds for disassembly
var importObj = { env: { f32id: x => x } };

var bytes = wasmTextToBinary(`(module
  (import "env" "f32id" (func $f32id (param f32) (result f32)))
  (func (export "test_f32") (param f32) (result f32)
    local.get 0
    call $f32id
  )
)`);

var mod = new WebAssembly.Module(bytes);
var inst = new WebAssembly.Instance(mod, importObj);

// Extract with "all" kinds
var code = wasmExtractCode(mod, "baseline");
print("Default segments: " + code.segments.length);
for (var i = 0; i < code.segments.length; i++) {
  var seg = code.segments[i];
  print("  Segment " + i + ": kind=" + seg.kind + " [" + seg.begin + ".." + seg.end + "]" + 
        (seg.funcIndex !== undefined ? " funcIndex=" + seg.funcIndex : ""));
}

// Dump the FULL code as one binary for objdump
var arr = new Uint8Array(code.code);
var maxEnd = 0;
for (var i = 0; i < code.segments.length; i++) {
  if (code.segments[i].end > maxEnd) maxEnd = code.segments[i].end;
}
os.file.writeTypedArrayToFile("/tmp/wasm_full.bin", arr.slice(0, maxEnd));
print("\nFull code (" + maxEnd + " bytes) -> /tmp/wasm_full.bin");

// Also try the "all" option via module directly
print("\nAttempting wasmDis with all kinds (even without disassembler, for segment info)...");
try {
  var allDis = wasmDis(mod, {asString: true, tier: "baseline", kinds: "all"});
  print(allDis);
} catch(e) {
  print("wasmDis error: " + e);
}
