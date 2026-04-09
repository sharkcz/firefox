var received = "not_called";
var inst = new WebAssembly.Instance(
  new WebAssembly.Module(wasmTextToBinary(
    '(module' +
    ' (import "" "f" (func $f (param f32) (result f32)))' +
    ' (func (export "test") (param f32) (result f32)' +
    '   (call $f (local.get 0))))')),
  {"": {f: x => { received = x; return x; }}});
var result = inst.exports.test(42.5);
print("received=" + received + " result=" + result);
