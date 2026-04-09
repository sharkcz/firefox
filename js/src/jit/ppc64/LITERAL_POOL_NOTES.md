# PPC64 Literal Pool Load64 — Design Notes

## Problem
The 5-instruction load64 sequence (lis+ori+rldicr+oris+ori) has two issues:
1. Non-atomic patching (4 instruction words modified separately)
2. Systematic bit 47 corruption under unknown conditions

Literal pool approach (single atomic 64-bit data write) fixes waitAsync.js.

## Attempted: bcl/mflr approach
```
mflr r0           # save LR
bcl  20,31,.+4    # LR = PC
mflr rD           # rD = PC
mtlr r0           # restore LR
ld   rD, 16(rD)   # load from inline data
b    .+12         # skip data
.quad VALUE       # 8-byte data (atomically patchable)
```
Result: Fixed waitAsync but clobbers LR, causing 13,400+ regressions.
Even with save/restore via r0, the `bcl` changes LR momentarily, which
breaks code that reads LR between instructions (e.g., signal handlers,
async interrupts).

## Alternative approaches (not yet tried)

### A. Dedicated constant pool register
Reserve a register (e.g., r25) as constant pool base pointer. Each
JitCode block has a constant pool section. Load64 becomes:
```
ld rD, offset(r25)    # 1 instruction
```
Pros: Single instruction, fast, atomic.
Cons: Loses one allocatable register. Need constant pool infrastructure.

### B. TOC-relative (r2)
PPC64 ELFv2 uses r2 as TOC pointer. JIT code could maintain r2.
```
ld rD, offset(r2)     # 1 instruction
```
Pros: Standard ABI approach.
Cons: r2 management complexity, TOC setup on JIT entry.

### C. POWER10 pld (PC-relative)
```
pld rD, offset(0), 1  # prefixed load, PC-relative
```
Pros: Clean, 8 bytes (1 prefixed instruction), atomic data patching.
Cons: Requires POWER10+ (ISA 3.1), not available on POWER9.

### D. Stack-relative constant pool
Store constants on the stack at known offsets.
```
ld rD, offset(r1)     # load from stack
```
Cons: Stack layout changes per frame, not viable for static constants.

### E. Instance-relative (wasm only)
For wasm code, use InstanceReg (r18) as base.
```
ld rD, offset(r18)    # load from instance data
```
Pros: Works for wasm. Instance has known layout.
Cons: Only works for wasm, not JS JIT.
