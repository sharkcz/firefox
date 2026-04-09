set pagination off
set breakpoint pending on
set debuginfod enabled off

# Strategy: break on CallNativeGetter entry, check if receiver Handle
# points to a TypedArray. If not, we've caught the bad call.
# PPC64 ABI: r3=cx, r4=HandleFunction(callee), r5=HandleValue(receiver), r6=MutableHandleValue(result)
# HandleValue is a pointer to a JS::Value (8 bytes)

break CallNativeGetter
commands 1
  silent
  # Dereference the receiver Handle: r5 points to a Value on the stack
  set $recv_raw = *(unsigned long long*)$r5
  set $recv_tag = $recv_raw >> 47
  # OBJECT tag = 0x1FFFC (which is 0xFFFE << 1 ... actually let me check)
  # In NunboxTag: JSVAL_TAG_OBJECT = 0xFFFFC (on 64-bit with PUNBOX64)
  # Actually on PUNBOX64, object values have bits 47+ set to 0xFFFE
  # After unboxing, payload = raw & 0x00007fffffffffff
  set $recv_ptr = $recv_raw & 0x00007fffffffffff
  # Check if payload looks like a heap pointer (nonzero, aligned)
  if $recv_tag == 0x1fffc
    # It's an object. Read its shape (first word), then shape->class
    set $shape = *(unsigned long long*)$recv_ptr
    # Shape has base_ and immutableFlags. clasp is shape_->base_->clasp_
    # Too complex - just check if recv_ptr == callee_ptr
    set $callee_raw = *(unsigned long long*)$r4
    set $callee_ptr = $callee_raw & 0x00007fffffffffff
    if $recv_ptr == $callee_ptr
      # receiver == callee - definitely corrupt!
      printf "\n!!! CORRUPT: receiver == callee at %p !!!\n", $recv_ptr
      printf "callee Handle at %p -> 0x%lx\n", $r4, $callee_raw
      printf "receiver Handle at %p -> 0x%lx\n", $r5, $recv_raw
      printf "r1=%p r31=%p LR=%p\n", $r1, $r31, $lr
      printf "\nStack dump:\n"
      x/48gx $r1
      printf "\nDisasm of caller (LR):\n"
      x/16i $lr - 48
      printf "\nMemory around receiver Handle location:\n"
      x/16gx $r5 - 32
      bt 10
    else
      continue
    end
  else
    # Not an object - also corrupt
    printf "\n!!! CORRUPT: receiver not object, tag=0x%lx !!!\n", $recv_tag
    printf "receiver Handle at %p -> 0x%lx\n", $r5, $recv_raw
    bt 5
  end
end
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
quit
