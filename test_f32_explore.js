// Explore wasmExtractCode output structure
var bytes = wasmTextToBinary(`(module
  (import "env" "f32id" (func $f32id (param f32) (result f32)))
  (func (export "test_f32") (param f32) (result f32)
    local.get 0
    call $f32id
  )
)`);

var mod = new WebAssembly.Module(bytes);
var code = wasmExtractCode(mod, "baseline");
print("Top-level keys: " + JSON.stringify(Object.keys(code)));
print("Code buffer length: " + code.code.byteLength);

for (var i = 0; i < code.segments.length; i++) {
  var seg = code.segments[i];
  print("\nSegment " + i + ": " + JSON.stringify(Object.keys(seg)));
  for (var key in seg) {
    print("  " + key + " = " + seg[key]);
  }
  print("  JSON: " + JSON.stringify(seg));
}
