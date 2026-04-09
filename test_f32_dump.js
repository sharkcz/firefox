// Dump wasm code as binary file for objdump disassembly
var bytes = wasmTextToBinary(`(module
  (import "env" "f32id" (func $f32id (param f32) (result f32)))
  (func (export "test_f32") (param f32) (result f32)
    local.get 0
    call $f32id
  )
)`);

var mod = new WebAssembly.Module(bytes);
var code = wasmExtractCode(mod, "baseline");
var arr = new Uint8Array(code.code);

// Dump each segment to a separate binary file
for (var i = 0; i < code.segments.length; i++) {
  var seg = code.segments[i];
  var kindNames = ["Function", "InterpEntry", "JitEntry"];
  var kindName = kindNames[seg.kind] || "kind" + seg.kind;
  var fname = "/tmp/wasm_seg_" + i + "_" + kindName + ".bin";
  
  print("Segment " + i + ": " + kindName + " [" + seg.begin + ".." + seg.end + "]" +
        (seg.funcIndex !== undefined ? " funcIndex=" + seg.funcIndex : "") +
        (seg.funcBodyBegin !== undefined ? " body=[" + seg.funcBodyBegin + ".." + seg.funcBodyEnd + "]" : ""));
  
  // Write binary slice to file
  var slice = arr.slice(seg.begin, seg.end);
  var file = os.file.writeTypedArrayToFile(fname, slice);
  print("  -> " + fname + " (" + slice.length + " bytes)");
}

// Also dump the full code
os.file.writeTypedArrayToFile("/tmp/wasm_full_code.bin", arr.slice(0, 2432));
print("\nFull code: /tmp/wasm_full_code.bin");
print("\nUse: objdump -b binary -m powerpc:common64 -D -EL /tmp/wasm_seg_0_Function.bin");
