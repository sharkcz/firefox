// Minimal resizable-buffer toLocaleString reproducer
var rab = new ArrayBuffer(16, {maxByteLength: 32});
var ta = new Int32Array(rab, 0, 4);
ta[0] = 0; ta[1] = 2; ta[2] = 4; ta[3] = 6;

for (var i = 0; i < 200; i++) {
  var s = Array.prototype.toLocaleString.call(ta);
}
print("PASS: " + s);
