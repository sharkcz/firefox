// Probe whether PPC64LE Linux kernel honors VRSAVE for context-switch
// VR preservation, and whether unmaintained VRSAVE can cause VR corruption.
//
// Hypothesis: lc.wasm Ion miscompile (PLAN.md Truly open #5) might be
// caused by Mozilla's JIT not setting VRSAVE while using VR registers,
// leading to lost VR contents across context switches.
//
// This probe sets VRSAVE to 0 (claiming no VRs are in use), then writes
// known sentinel values to several VRs and sleeps in a tight loop while
// other threads compete for CPU. If the kernel uses VRSAVE for save/
// restore decisions, the VRs would lose data when the thread is rescheduled.
//
// Build:
//   gcc -mcpu=power9 -O0 -pthread probe_vrsave_p9.c -o probe_vrsave_p9
// Run:
//   ./probe_vrsave_p9
//
// Lifetime: transient. Delete when the lc.wasm Ion miscompile is fixed.

#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>
#include <sched.h>
#include <string.h>

typedef union {
  uint32_t u[4];
  uint64_t q[2];
} v128_t;

static volatile int g_keep_running = 1;

// Background spinner — keeps a CPU busy doing SIMD work, increasing the
// chance the main thread gets context-switched.
static void *spinner(void *arg) {
  v128_t v;
  v.q[0] = (uint64_t)pthread_self();
  v.q[1] = ~v.q[0];
  while (g_keep_running) {
    asm volatile(
        "lxvx     34, 0, %0\n\t"
        "vmuluwm  2, 2, 2\n\t"
        "vadduwm  2, 2, 2\n\t"
        "stxvx    34, 0, %0\n\t"
        :: "r"(&v) : "memory", "v2");
  }
  return NULL;
}

static unsigned long read_vrsave(void) {
  unsigned long v;
  asm volatile("mfspr %0, 256" : "=r"(v));
  return v;
}

static void write_vrsave(unsigned long v) {
  asm volatile("mtspr 256, %0" :: "r"(v));
}

static void load_vrs_with_sentinels(v128_t *snap) {
  // Write distinctive bit patterns to v1, v3, v5, v6, v8 (the same VRs
  // lc.wasm uses for X/Y/Z/intermediates). Use raw VSX numbers (vs33-vs40).
  snap[0].q[0] = 0x1111111111111111ULL; snap[0].q[1] = 0x1111111111111111ULL;
  snap[1].q[0] = 0x3333333333333333ULL; snap[1].q[1] = 0x3333333333333333ULL;
  snap[2].q[0] = 0x5555555555555555ULL; snap[2].q[1] = 0x5555555555555555ULL;
  snap[3].q[0] = 0x6666666666666666ULL; snap[3].q[1] = 0x6666666666666666ULL;
  snap[4].q[0] = 0x8888888888888888ULL; snap[4].q[1] = 0x8888888888888888ULL;
  asm volatile(
      "lxvx 33, 0, %0\n\t"   // v1 = sentinel 0x11..
      "lxvx 35, 0, %1\n\t"   // v3
      "lxvx 37, 0, %2\n\t"   // v5
      "lxvx 38, 0, %3\n\t"   // v6
      "lxvx 40, 0, %4\n\t"   // v8
      :: "r"(&snap[0]), "r"(&snap[1]), "r"(&snap[2]),
         "r"(&snap[3]), "r"(&snap[4])
      : "memory", "v1", "v3", "v5", "v6", "v8");
}

static void read_vrs(v128_t *out) {
  asm volatile(
      "stxvx 33, 0, %0\n\t"
      "stxvx 35, 0, %1\n\t"
      "stxvx 37, 0, %2\n\t"
      "stxvx 38, 0, %3\n\t"
      "stxvx 40, 0, %4\n\t"
      :: "r"(&out[0]), "r"(&out[1]), "r"(&out[2]),
         "r"(&out[3]), "r"(&out[4])
      : "memory");
}

static int verify(const v128_t *expect, const v128_t *got) {
  int ok = 1;
  const char *labels[] = {"v1", "v3", "v5", "v6", "v8"};
  for (int i = 0; i < 5; i++) {
    if (memcmp(&expect[i], &got[i], sizeof(v128_t)) != 0) {
      ok = 0;
      printf("  %s mismatch: expected {0x%016lx, 0x%016lx} got {0x%016lx, 0x%016lx}\n",
             labels[i], expect[i].q[0], expect[i].q[1],
             got[i].q[0], got[i].q[1]);
    }
  }
  return ok;
}

int main(void) {
  v128_t expect[5], got[5];

  printf("VRSAVE probe — testing PPC64LE VR preservation across context switch\n");
  printf("====================================================================\n\n");

  // Phase 1: VRSAVE-aware test
  printf("Initial VRSAVE = 0x%lx\n", read_vrsave());

  // Spawn 4 background spinners to compete for CPU.
  pthread_t threads[4];
  for (int i = 0; i < 4; i++) pthread_create(&threads[i], NULL, spinner, NULL);

  // Phase A: leave VRSAVE alone, write sentinels, force context switch via sleep.
  printf("\n--- Phase A: VRSAVE = default ---\n");
  load_vrs_with_sentinels(expect);
  printf("VRSAVE during test = 0x%lx\n", read_vrsave());
  for (int i = 0; i < 50; i++) {
    sched_yield();  // hint scheduler to pick another thread
    usleep(1000);   // 1 ms — likely several context switches
  }
  read_vrs(got);
  printf("[%s] VR preservation across sleep+yield with default VRSAVE\n",
         verify(expect, got) ? "PASS" : "FAIL");

  // Phase B: clear VRSAVE to 0 (claiming no VRs in use), write sentinels.
  printf("\n--- Phase B: VRSAVE = 0 (claim no VRs in use) ---\n");
  write_vrsave(0);
  load_vrs_with_sentinels(expect);
  printf("VRSAVE during test = 0x%lx\n", read_vrsave());
  for (int i = 0; i < 50; i++) {
    sched_yield();
    usleep(1000);
  }
  read_vrs(got);
  printf("[%s] VR preservation across sleep+yield with VRSAVE=0\n",
         verify(expect, got) ? "PASS" : "FAIL");

  g_keep_running = 0;
  for (int i = 0; i < 4; i++) pthread_join(threads[i], NULL);

  printf("\nIf BOTH phases PASS, kernel saves all VRs unconditionally — VRSAVE\n");
  printf("is not the bug. If Phase B FAILS, VRSAVE-unaware code (like Mozilla\n");
  printf("Ion's wasm codegen) loses VR data across context switches.\n");
  return 0;
}
