// Test with BigInt typed arrays
function subClass(type) {
  try {
    return new Function('return class My' + type + ' extends ' + type + ' {}')();
  } catch (e) {}
}

const MyUint8Array = subClass('Uint8Array');
const MyFloat32Array = subClass('Float32Array');
const MyBigInt64Array = subClass('BigInt64Array');

const builtinCtors = [
  Uint8Array, Int8Array, Uint16Array, Int16Array,
  Uint32Array, Int32Array, Float32Array, Float64Array,
  Uint8ClampedArray, BigUint64Array, BigInt64Array,
];

const ctors = builtinCtors.concat(MyUint8Array, MyFloat32Array);
if (MyBigInt64Array) ctors.push(MyBigInt64Array);

function MayNeedBigInt(ta, n) {
  if (ta instanceof BigInt64Array || ta instanceof BigUint64Array)
    return BigInt(n);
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
  if (!ctor) continue;
  print("Testing " + ctor.name + "...");
  const rab = CreateResizableArrayBuffer(4 * ctor.BYTES_PER_ELEMENT, 8 * ctor.BYTES_PER_ELEMENT);
  const fixedLength = new ctor(rab, 0, 4);
  const taWrite = new ctor(rab);
  for (let i = 0; i < 4; ++i) {
    taWrite[i] = MayNeedBigInt(taWrite, 2 * i);
  }

  var s1 = Array.prototype.toLocaleString.call(fixedLength);
  print("  result: " + s1);

  rab.resize(3 * ctor.BYTES_PER_ELEMENT);
  var s2 = Array.prototype.toLocaleString.call(fixedLength);
  print("  after shrink: '" + s2 + "'");

  rab.resize(6 * ctor.BYTES_PER_ELEMENT);
  for (let i = 0; i < 6; ++i) {
    taWrite[i] = MayNeedBigInt(taWrite, 2 * i);
  }
  var s3 = Array.prototype.toLocaleString.call(fixedLength);
  print("  after grow: " + s3);

  print("  PASS " + ctor.name);
}
print("ALL PASS");
