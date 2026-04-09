import gdb

gdb.execute("set pagination off")
gdb.execute("set confirm off")

gdb.execute('run --no-ion --no-baseline --blinterp-warmup-threshold=0 -e "print(1+1)"')

print("=== Registers ===")
for r in ["r0", "r1", "r31", "pc", "lr", "ctr"]:
    val = int(gdb.parse_and_eval("$" + r))
    print(f"  {r} = {val:#018x}")

# FP chain
fp = int(gdb.parse_and_eval("$r31"))
frames = []
cur = fp
for i in range(8):
    if cur == 0:
        break
    try:
        saved_fp = int(gdb.parse_and_eval(f"*(unsigned long*){cur:#x}"))
        saved_ra = int(gdb.parse_and_eval(f"*(unsigned long*)({cur:#x}+8)"))
        frames.append((cur, saved_fp, saved_ra))
        print(
            f"  Frame {i}: FP={cur:#018x} savedFP={saved_fp:#018x} savedRA={saved_ra:#018x}"
        )
        cur = saved_fp
    except:
        break

# Disassemble around frame 0's RA (the blinterp code)
if frames:
    ra0 = frames[0][2]
    if 0x1000 < ra0 < 0x7FFFFFFFFFFF:
        print(f"\n=== Blinterp code around RA {ra0:#x}: prologue ===")
        # Go back to the blinterp entry point - should be about 0xa00 bytes before RA
        # Let's try going back ~200 instructions
        gdb.execute(f"x/40i {ra0 - 160:#x}")
        print(f"\n=== Code at RA and epilogue ===")
        gdb.execute(f"x/40i {ra0:#x}")

# Also disassemble the epilogue (search for mr sp,r31 pattern near the end)
# The epilogue should be after the dispatch loop. Let's look for it.
if frames:
    ra0 = frames[0][2]
    if 0x1000 < ra0 < 0x7FFFFFFFFFFF:
        # The epilogue label (return_) would be after the last opcode handler
        # Let's just search a wide area for "mr r1,r31" followed by "ld r31"
        print(f"\n=== Looking for epilogue (SP=FP pattern) ===")
        # Check instructions near the beginning of blinterp (before dispatch loop)
        # Actually let's look at the stack layout
        sp = int(gdb.parse_and_eval("$r1"))
        print(f"\n=== Stack around FP+0 ===")
        for off in range(-16, 32, 8):
            addr = fp + off
            val = int(gdb.parse_and_eval(f"*(unsigned long*){addr:#x}"))
            label = ""
            if addr == fp:
                label = " <-- FP (savedFP)"
            if addr == fp + 8:
                label = " <-- FP+8 (savedRA)"
            if addr == fp - 8:
                label = " <-- FP-8 (BaselineFrame[0])"
            print(f"  {addr:#018x}: {val:#018x}{label}")

        # Check what's at frame 1
        if len(frames) > 1:
            f1_fp, f1_savedFP, f1_savedRA = frames[1]
            print(f"\n=== Frame 1 area (FP={f1_fp:#x}) ===")
            for off in range(-16, 32, 8):
                addr = f1_fp + off
                val = int(gdb.parse_and_eval(f"*(unsigned long*){addr:#x}"))
                label = ""
                if addr == f1_fp:
                    label = " <-- FP"
                if addr == f1_fp + 8:
                    label = " <-- savedRA (GARBAGE?)"
                print(f"  {addr:#018x}: {val:#018x}{label}")

gdb.execute("quit")
