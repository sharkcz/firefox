;; Minimal repro candidate for the lc.wasm Ion miscompile (PLAN.md "Truly
;; open #5"). Mimics the pattern at bytecode_off=142725 / 118966:
;;
;;   v128 idxVec = (X*18 + Y) + (Z*324)        ;; i32x4
;;   i32  scalar = idxVec.lane[0] << 4         ;; (cell idx * 16 bytes)
;;   v128 v0     = mem[base + scalar + 304]    ;; v128.load 4 304
;;
;; with an upstream i8x16.shuffle that the runtime VR dump suggests is
;; clobbering the "Z" v128 register (= v5 on PPC64) with a shuffle-control
;; constant before the i32x4.mul.
;;
;; Drop with the rest of the [lc1-*] code when the bug is fixed.

(module
  (memory (export "mem") 16)

  (func $compute (export "compute")
        (param $x i32) (param $y i32) (param $z i32) (param $base i32)
        (result i32)
    (local $vx v128) (local $vy v128) (local $vz v128) (local $idxv v128)
    (local $shuffle_dummy v128)

    ;; Splat scalar X/Y/Z to i32x4 lanes.
    (local.set $vx (i32x4.splat (local.get $x)))
    (local.set $vy (i32x4.splat (local.get $y)))
    (local.set $vz (i32x4.splat (local.get $z)))

    ;; Upstream shuffle that writes a vperm-control byte pattern into a
    ;; live v128 slot. Use exactly the shuffle pattern observed at the
    ;; trap (vr5 = {0x10111213, 0x0c0d0e0f, 0x08090a0b, 0x04050607}) and
    ;; the same control bytes (vr0 = {0x08090a0b, 0x00010203, ...}).
    (local.set $shuffle_dummy
      (i8x16.shuffle 0x0b 0x0a 0x09 0x08
                     0x03 0x02 0x01 0x00
                     0x1b 0x1a 0x19 0x18
                     0x13 0x12 0x11 0x10
        (v128.const i32x4 0x03020100 0x07060504 0x0b0a0908 0x0f0e0d0c)
        (v128.const i32x4 0x13121110 0x17161514 0x1b1a1918 0x1f1e1d1c)))

    ;; X*18 + Y + Z*324 — same shape as the failing wasm.
    (local.set $idxv
      (i32x4.add
        (i32x4.add
          (i32x4.mul (local.get $vx)
                     (v128.const i32x4 18 18 18 18))
          (local.get $vy))
        (i32x4.mul (local.get $vz)
                   (v128.const i32x4 324 324 324 324))))

    ;; Force the dummy to be live past the multiply (so the regalloc
    ;; doesn't dead-code it). XOR into a side channel.
    (local.set $shuffle_dummy
      (v128.xor (local.get $shuffle_dummy) (local.get $idxv)))

    ;; Return lane 0 of idxv (= scalar linear index).
    (i32x4.extract_lane 0 (local.get $idxv))
  )
)
