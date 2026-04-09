// Minimal test: what bits does a f32 sNaN constant actually produce?
var ins = wasmEvalText(`
(module
  (func (export "get_snan_bits") (result i32)
    (f32.const nan:0x200000)
    i32.reinterpret_f32
  )
  (func (export "get_qnan_bits") (result i32)
    (f32.const nan:0x600000)
    i32.reinterpret_f32
  )
  (func (export "get_snan64_bits_lo") (result i32)
    (f64.const nan:0x4000000000000)
    i64.reinterpret_f64
    i32.wrap_i64
  )
  (func (export "get_snan64_bits_hi") (result i32)
    (f64.const nan:0x4000000000000)
    i64.reinterpret_f64
    (i64.const 32)
    i64.shr_u
    i32.wrap_i64
  )
)
`);

var snan_bits = ins.exports.get_snan_bits();
var qnan_bits = ins.exports.get_qnan_bits();

print("f32 sNaN bits: 0x" + (snan_bits >>> 0).toString(16).padStart(8, "0"));
print("f32 qNaN bits: 0x" + (qnan_bits >>> 0).toString(16).padStart(8, "0"));
print("Expected sNaN: 0x7fa00000");
print("Expected qNaN: 0x7fe00000");
print("sNaN match: " + (snan_bits === 0x7fa00000));
print("qNaN match: " + (qnan_bits === 0x7fe00000));

var lo = ins.exports.get_snan64_bits_lo();
var hi = ins.exports.get_snan64_bits_hi();
print("f64 sNaN bits: 0x" + (hi >>> 0).toString(16).padStart(8, "0") + (lo >>> 0).toString(16).padStart(8, "0"));
print("Expected f64 sNaN: 0x7ff4000000000000");
