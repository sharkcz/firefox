// Dump wasm code bytes as hex for external disassembly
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

// Verify the bug still exists
print("f32 identity via import: " + inst.exports.test_f32(42.5));

// Extract code
var code = wasmExtractCode(mod, "baseline");
print("Code segment count: " + code.segments.length);
for (var i = 0; i < code.segments.length; i++) {
  var seg = code.segments[i];
  print("Segment " + i + ": kind=" + seg.kind + ", funcIndex=" + seg.funcIndex + ", offset=" + seg.offset + ", length=" + seg.length);
}

// Try to get the code ArrayBuffer
print("\nCode keys: " + Object.keys(code));
if (code.code) {
  var arr = new Uint8Array(code.code);
  print("Total code size: " + arr.length);
  
  // Dump all segments as binary
  for (var i = 0; i < code.segments.length; i++) {
    var seg = code.segments[i];
    var start = seg.offset;
    var end = start + seg.length;
    print("\n--- Segment " + i + " (" + seg.kind + " funcIndex=" + seg.funcIndex + ") offset=" + start + " length=" + seg.length + " ---");
    
    // Dump as hex, 4 bytes per instruction (PPC64)
    var hex = "";
    for (var j = start; j < end; j += 4) {
      var instr = "";
      for (var k = 0; k < 4 && j+k < end; k++) {
        instr += ("0" + arr[j+k].toString(16)).slice(-2);
      }
      hex += instr + "\n";
    }
    print(hex);
  }
}
