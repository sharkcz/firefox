// Test Float64Array with more ctors to trigger JIT compilation of common paths
const ctors = [
  Uint8Array, Int8Array, Uint16Array, Int16Array,
  Uint32Array, Int32Array, Float32Array, Float64Array,
  Uint8ClampedArray
];

function MayNeedBigInt(ta, n) {
  return n;
}

function CreateResizableArrayBuffer(byteLength, maxByteLength) {
  return new ArrayBuffer(byteLength, { maxByteLength: maxByteLength });
}

function listToString(list) {
  const comma = ['',''].toLocaleString();
  return list.join(comma);
}

for (let ctor of ctors) {
  const rab = CreateResizableArrayBuffer(4 * ctor.BYTES_PER_ELEMENT, 8 * ctor.BYTES_PER_ELEMENT);
  const fixedLength = new ctor(rab, 0, 4);
  const fixedLengthWithOffset = new ctor(rab, 2 * ctor.BYTES_PER_ELEMENT, 2);
  const lengthTracking = new ctor(rab, 0);
  const lengthTrackingWithOffset = new ctor(rab, 2 * ctor.BYTES_PER_ELEMENT);
  const taWrite = new ctor(rab);

  for (let i = 0; i < 4; ++i) {
    taWrite[i] = MayNeedBigInt(taWrite, 2 * i);
  }

  var s1 = Array.prototype.toLocaleString.call(fixedLength);
  var expected1 = listToString([0,2,4,6]);
  if (s1 !== expected1) {
    print("FAIL " + ctor.name + " fixedLength: got " + s1 + " expected " + expected1);
    quit(1);
  }

  var s2 = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  var expected2 = listToString([4,6]);
  if (s2 !== expected2) {
    print("FAIL " + ctor.name + " fixedLengthWithOffset: got " + s2 + " expected " + expected2);
    quit(1);
  }

  // Shrink so that fixed length TAs go out of bounds.
  rab.resize(3 * ctor.BYTES_PER_ELEMENT);

  var s3 = Array.prototype.toLocaleString.call(fixedLength);
  var expected3 = listToString([]);
  if (s3 !== expected3) {
    print("FAIL " + ctor.name + " fixedLength after shrink: got '" + s3 + "' expected '" + expected3 + "'");
    quit(1);
  }

  print("PASS " + ctor.name);
}
print("ALL PASS");
