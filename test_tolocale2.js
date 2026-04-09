// Test which typed array constructor triggers toLocaleString crash
function subClass(type) {
  try {
    return new Function('return class My' + type + ' extends ' + type + ' {}')();
  } catch (e) {}
}

const MyUint8Array = subClass('Uint8Array');
const MyFloat32Array = subClass('Float32Array');
const MyBigInt64Array = subClass('BigInt64Array');

const ctors = [
  Uint8Array, Int8Array, Uint16Array, Int16Array,
  Uint32Array, Int32Array, Float32Array, Float64Array,
  Uint8ClampedArray, BigUint64Array, BigInt64Array,
  MyUint8Array, MyFloat32Array, MyBigInt64Array
];

function MayNeedBigInt(ta, n) {
  if (ta instanceof BigInt64Array || ta instanceof BigUint64Array)
    return BigInt(n);
  return n;
}

for (let ctor of ctors) {
  if (!ctor) continue;
  print("Testing " + ctor.name + "...");
  const rab = new ArrayBuffer(4 * ctor.BYTES_PER_ELEMENT, {maxByteLength: 8 * ctor.BYTES_PER_ELEMENT});
  const ta = new ctor(rab, 0, 4);
  for (let i = 0; i < 4; i++) ta[i] = MayNeedBigInt(ta, 2 * i);
  
  for (let iter = 0; iter < 200; iter++) {
    var s = Array.prototype.toLocaleString.call(ta);
  }
  print("  PASS: " + s);
}
