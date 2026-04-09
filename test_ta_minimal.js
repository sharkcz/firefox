var ta = new Int32Array(4);
for (var i = 0; i < 100; i++) {
    var len = ta.length;
    if (len !== 4) {
        print("WRONG length: " + len + " at iteration " + i);
        quit(1);
    }
}
print("PASS basic length");

// Cross-realm test
if (typeof newGlobal === "function") {
    var g = newGlobal();
    var ta2 = new g.Int32Array(8);
    for (var i = 0; i < 100; i++) {
        var len2 = ta2.length;
        if (len2 !== 8) {
            print("WRONG cross-realm length: " + len2 + " at iteration " + i);
            quit(1);
        }
    }
    print("PASS cross-realm length");
    
    // Cross-realm filter
    var ta3 = new Int32Array([1, 2, 3, 4]);
    try {
        ta3.constructor = {[Symbol.species]: function() { return []; }};
        ta3.filter(x => true);
        print("FAIL: should have thrown");
    } catch (e) {
        print("PASS filter threw: " + e);
    }
}
