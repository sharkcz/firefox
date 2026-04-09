// Minimal Float64Array toLocaleString crash reproducer
const rab = new ArrayBuffer(4 * 8, {maxByteLength: 8 * 8});
const ta = new Float64Array(rab, 0, 4);
ta[0] = 0; ta[1] = 2; ta[2] = 4; ta[3] = 6;

for (let iter = 0; iter < 200; iter++) {
  var s = Array.prototype.toLocaleString.call(ta);
  if (s !== "0,2,4,6") {
    print("WRONG at iter " + iter + ": " + s);
    quit(1);
  }
}
print("PASS");
