// Driver for lc1_micro.wasm. Run with:
//   ./obj-sm-dbgopt/dist/bin/js --wasm-compiler=optimizing lc1_micro.js
//
// Drop with the rest of the [lc1-*] code when the bug is fixed.

const bytes = os.file.readFile('/tmp/lc1_micro.wasm', 'binary');
const mod = new WebAssembly.Module(bytes);
const inst = new WebAssembly.Instance(mod);
const compute = inst.exports.compute;

let fails = 0;
const MAX_FAILS = 10;

// Sweep X, Y, Z over small ranges (consistent with an 18^3 grid).
for (let z = 0; z < 18 && fails < MAX_FAILS; z++) {
  for (let y = 0; y < 18 && fails < MAX_FAILS; y++) {
    for (let x = 0; x < 18 && fails < MAX_FAILS; x++) {
      const base = 0;  // unused for this micro
      const got = compute(x, y, z, base);
      const want = (x * 18 + y + z * 324) | 0;
      if (got !== want) {
        if (fails < MAX_FAILS) {
          print(`FAIL  x=${x} y=${y} z=${z}  got=${got} want=${want}  diff=${got - want}`);
        }
        fails++;
      }
    }
  }
}
print(`Done. ${fails} failures.`);
