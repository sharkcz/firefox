// Test: count actual iterations vs successful adds
var sab = new SharedArrayBuffer(65536);
var i8a = new Int8Array(sab);
var i32a = new Int32Array(sab, 256);

i8a[0] = 0;
i32a[0] = 0;

function addBoth(ia8, ia32) {
    Atomics.add(ia8, 0, 1);  // 8-bit add (broken?)
    Atomics.add(ia32, 0, 1); // 32-bit add (works)
}

for (var i = 0; i < 100; i++) {
    addBoth(i8a, i32a);
}

var expected8 = ((100 % 256) << 24) >> 24;
print("8-bit: got=" + i8a[0] + " expected=" + expected8);
print("32-bit: got=" + i32a[0] + " expected=100");
