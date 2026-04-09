// Full loop reproducer, matching what the test suite test does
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
  Uint8ClampedArray,
];
if (typeof BigUint64Array !== 'undefined') builtinCtors.push(BigUint64Array);
if (typeof BigInt64Array !== 'undefined') builtinCtors.push(BigInt64Array);

const ctors = builtinCtors.concat(MyUint8Array, MyFloat32Array);
if (MyBigInt64Array) ctors.push(MyBigInt64Array);

function MayNeedBigInt(ta, n) {
  if ((typeof BigInt64Array !== 'undefined' && ta instanceof BigInt64Array) ||
      (typeof BigUint64Array !== 'undefined' && ta instanceof BigUint64Array))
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
  const fixedLengthWithOffset = new ctor(rab, 2 * ctor.BYTES_PER_ELEMENT, 2);
  const lengthTracking = new ctor(rab, 0);
  const lengthTrackingWithOffset = new ctor(rab, 2 * ctor.BYTES_PER_ELEMENT);
  const taWrite = new ctor(rab);

  for (let i = 0; i < 4; ++i) {
    taWrite[i] = MayNeedBigInt(taWrite, 2 * i);
  }

  var s;
  s = Array.prototype.toLocaleString.call(fixedLength);
  if (s !== listToString([0,2,4,6])) { print("FAIL fixedLength: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  if (s !== listToString([4,6])) { print("FAIL fixedLengthWithOffset: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTracking);
  if (s !== listToString([0,2,4,6])) { print("FAIL lengthTracking: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTrackingWithOffset);
  if (s !== listToString([4,6])) { print("FAIL lengthTrackingWithOffset: " + s); quit(1); }

  // Shrink so that fixed length TAs go out of bounds.
  rab.resize(3 * ctor.BYTES_PER_ELEMENT);
  s = Array.prototype.toLocaleString.call(fixedLength);
  if (s !== listToString([])) { print("FAIL fixedLength shrunk: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  if (s !== listToString([])) { print("FAIL fixedLengthWithOffset shrunk: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTracking);
  if (s !== listToString([0,2,4])) { print("FAIL lengthTracking shrunk: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTrackingWithOffset);
  if (s !== listToString([4])) { print("FAIL lengthTrackingWithOffset shrunk: " + s); quit(1); }

  // Shrink so that the TAs with offset go out of bounds.
  rab.resize(1 * ctor.BYTES_PER_ELEMENT);
  s = Array.prototype.toLocaleString.call(fixedLength);
  if (s !== listToString([])) { print("FAIL fixedLength shrunk2: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  if (s !== listToString([])) { print("FAIL fixedLengthWithOffset shrunk2: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTrackingWithOffset);
  if (s !== listToString([])) { print("FAIL lengthTrackingWithOffset shrunk2: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTracking);
  if (s !== listToString([0])) { print("FAIL lengthTracking shrunk2: " + s); quit(1); }

  // Shrink to zero.
  rab.resize(0);
  s = Array.prototype.toLocaleString.call(fixedLength);
  if (s !== listToString([])) { print("FAIL fixedLength zero: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  if (s !== listToString([])) { print("FAIL fixedLengthWithOffset zero: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTrackingWithOffset);
  if (s !== listToString([])) { print("FAIL lengthTrackingWithOffset zero: '" + s + "'"); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTracking);
  if (s !== listToString([])) { print("FAIL lengthTracking zero: '" + s + "'"); quit(1); }

  // Grow back
  rab.resize(6 * ctor.BYTES_PER_ELEMENT);
  for (let i = 0; i < 6; ++i) {
    taWrite[i] = MayNeedBigInt(taWrite, 2 * i);
  }
  s = Array.prototype.toLocaleString.call(fixedLength);
  if (s !== listToString([0,2,4,6])) { print("FAIL fixedLength grown: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(fixedLengthWithOffset);
  if (s !== listToString([4,6])) { print("FAIL fixedLengthWithOffset grown: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTracking);
  if (s !== listToString([0,2,4,6,8,10])) { print("FAIL lengthTracking grown: " + s); quit(1); }
  s = Array.prototype.toLocaleString.call(lengthTrackingWithOffset);
  if (s !== listToString([4,6,8,10])) { print("FAIL lengthTrackingWithOffset grown: " + s); quit(1); }

  print("  PASS " + ctor.name);
}
print("ALL PASS");
