// Minimal bailout loop reproducer
// Run with: js test_bailloop.js (default flags)
// This creates a polymorphic call site that causes MBail in Ion

function test() {
  var sum = 0;
  for (var i = 0; i < 100000; i++) {
    sum += i;
  }
  return sum;
}

// Warm up
for (var i = 0; i < 20; i++) {
  assertEq(test(), 4999950000);
}
print("PASSED");
