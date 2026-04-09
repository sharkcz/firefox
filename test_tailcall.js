// Test 1: Same-module return_call (should work)
var ins1 = wasmEvalText(`(module
    (func $fac-acc (export "fac-acc") (param i64 i64) (result i64)
        (if (result i64) (i64.eqz (local.get 0))
        (then (local.get 1))
        (else
            (return_call $fac-acc
                (i64.sub (local.get 0) (i64.const 1))
                (i64.mul (local.get 0) (local.get 1))
            )
        )
        )
    )
)`);
print("Test 1 (same-module return_call): " + ins1.exports["fac-acc"](4n, 1n));
// Expected: 24n

// Test 2: Cross-module return_call (import)
var ins0 = wasmEvalText(`(module
    (func $fac-acc (export "fac-acc") (param i64 i64) (result i64)
      (if (result i64) (i64.eqz (local.get 0))
        (then (local.get 1))
        (else
          (return_call $fac-acc
            (i64.sub (local.get 0) (i64.const 1))
            (i64.mul (local.get 0) (local.get 1))
          )
        )
      )
    )
)`);

var ins2 = wasmEvalText(`(module
    (import "" "fac-acc" (func $fac-acc (param i64 i64) (result i64)))
    (func (export "fac") (param i64) (result i64)
      local.get 0
      i64.const 1
      return_call $fac-acc
    )
    (func (export "main") (result i64)
      i64.const 4
      call 1
    )
)`, {"": {"fac-acc": ins0.exports["fac-acc"],}});
print("Test 2 (cross-module return_call import): " + ins2.exports.main());
// Expected: 24n

// Test 3: return_call_indirect
var table = new WebAssembly.Table({initial:1, maximum:1, element:"funcref"});
var ins3a = wasmEvalText(`(module
    (func $f (export "f") (param i32) (result i32)
      (i32.add (local.get 0) (i32.const 100))
    )
)`);
table.set(0, ins3a.exports.f);

var ins3b = wasmEvalText(`(module
    (table (import "" "table") 1 1 funcref)
    (type $t (func (param i32) (result i32)))
    (func (export "call_indirect") (param i32) (result i32)
      (return_call_indirect (type $t) (local.get 0) (i32.const 0))
    )
)`, {"": {table}});
print("Test 3 (return_call_indirect): " + ins3b.exports.call_indirect(42));
// Expected: 142
