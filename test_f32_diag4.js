// Test that disables Ion to isolate baseline behavior
// and uses IONFLAGS to print codegen

var m = wasmTextToBinary(`(module
    (import "m" "fn" (func $fn (param f32) (result f32)))
    (func (export "test") (param f32) (result f32)
        local.get 0
        call $fn
    )
)`);

var count = 0;
var received = [];
var inst = new WebAssembly.Instance(new WebAssembly.Module(m), {
    m: { fn: x => { received.push(x); return x + 1; } }
}).exports;

// Call multiple times to see if behavior changes after tiering
for (var i = 0; i < 5; i++) {
    var r = inst.test(42.5);
    print("call " + i + ": input=42.5, JS_received=" + received[i] + ", result=" + r);
}

// Also try with --no-ion and --no-baseline flags are not available from JS
// So just observe behavior
