#include <stdio.h>
#include <stdint.h>
#include <string.h>

// Test whether PPC64 instructions preserve sNaN bit patterns.
// sNaN float32: sign=0, exp=0xFF, quiet=0, payload!=0
// Example sNaN: 0x7FA00000 (sign=0, exp=FF, quiet=0, payload=0x200000)
// qNaN float32: 0x7FE00000 (sign=0, exp=FF, quiet=1, payload=0x200000)

int main() {
  // sNaN bit pattern in float32
  uint32_t snan_bits = 0x7FA00000;
  // qNaN bit pattern in float32
  uint32_t qnan_bits = 0x7FE00000;

  printf("=== PPC64 sNaN Preservation Test ===\n\n");
  printf("Input sNaN (float32 bits): 0x%08X\n", snan_bits);
  printf("Expected qNaN if quieted:  0x%08X\n\n", qnan_bits);

  // Test 1: lfs (Load Float Single) - known to quiet sNaN
  {
    float f;
    memcpy(&f, &snan_bits, 4);  // raw copy, no conversion
    double d;
    // Use inline asm to do lfs from memory
    __asm__ volatile("lfs %0, 0(%1)" : "=f"(d) : "r"(&f));
    // Now extract the double bits, convert back to float bits via stfs
    float result;
    __asm__ volatile("stfs %1, 0(%0)" : : "r"(&result), "f"(d) : "memory");
    uint32_t result_bits;
    memcpy(&result_bits, &result, 4);
    printf("Test 1: lfs + stfs round-trip\n");
    printf("  Result bits: 0x%08X  %s\n\n", result_bits,
           result_bits == snan_bits ? "PRESERVED" : "MODIFIED");
  }

  // Test 2: lwz + mtvsrws + xscvspdpn (NaN-preserving load?)
  {
    float f;
    memcpy(&f, &snan_bits, 4);
    uint64_t gpr_val;
    double d;
    // Load as integer, then move to FPR via mtvsrws + xscvspdpn
    __asm__ volatile(
        "lwz %0, 0(%2)\n\t"
        "mtvsrws %1, %0\n\t"
        "xscvspdpn %1, %1"
        : "=r"(gpr_val), "=f"(d)
        : "r"(&f));
    // Now store back via stfs to see what we get
    float result_stfs;
    __asm__ volatile("stfs %1, 0(%0)" : : "r"(&result_stfs), "f"(d) : "memory");
    uint32_t result_stfs_bits;
    memcpy(&result_stfs_bits, &result_stfs, 4);

    // Also store via xscvdpspn + mfvsrd + stw (NaN-preserving store?)
    uint32_t result_vsx_bits;
    __asm__ volatile(
        "xscvdpspn 0, %1\n\t"
        "mfvsrd %0, 0\n\t"
        "srdi %0, %0, 32"
        : "=r"(result_vsx_bits)
        : "f"(d)
        : "vs0");

    printf("Test 2: lwz + mtvsrws + xscvspdpn (load path)\n");
    printf("  Via stfs store: 0x%08X  %s\n", result_stfs_bits,
           result_stfs_bits == snan_bits ? "PRESERVED" : "MODIFIED");
    printf("  Via xscvdpspn+mfvsrd store: 0x%08X  %s\n\n", result_vsx_bits,
           result_vsx_bits == snan_bits ? "PRESERVED" : "MODIFIED");
  }

  // Test 3: Full NaN-preserving round-trip (lwz + mtvsrws + xscvspdpn +
  // xscvdpspn + mfvsrd + stw)
  {
    float f;
    memcpy(&f, &snan_bits, 4);
    uint32_t result_bits;
    __asm__ volatile(
        "lwz 3, 0(%1)\n\t"    // load 32-bit as integer
        "mtvsrws 0, 3\n\t"    // GPR -> VSR (splat word)
        "xscvspdpn 0, 0\n\t"  // single bits -> double format (non-signaling)
        // FPR now holds the value in double format
        // Convert back:
        "xscvdpspn 0, 0\n\t"  // double format -> single bits (non-signaling)
        "mfvsrd 3, 0\n\t"     // VSR -> GPR
        "srdi 3, 3, 32\n\t"   // shift right 32 to get float bits
        "stw 3, 0(%0)"        // store as integer
        :
        : "r"(&result_bits), "r"(&f)
        : "r3", "vs0", "memory");
    printf(
        "Test 3: Full NaN-preserving round-trip (integer load/store + VSX "
        "convert)\n");
    printf("  Result bits: 0x%08X  %s\n\n", result_bits,
           result_bits == snan_bits ? "PRESERVED" : "MODIFIED");
  }

  // Test 4: Additional sNaN patterns
  {
    uint32_t test_patterns[] = {
        0x7F800001,  // smallest positive sNaN
        0x7FBFFFFF,  // largest positive sNaN
        0xFF800001,  // smallest negative sNaN
        0xFFBFFFFF,  // largest negative sNaN
        0x7FC00000,  // canonical positive qNaN
        0xFFC00000,  // canonical negative qNaN
        0x7FC00001,  // qNaN with payload
    };
    int n = sizeof(test_patterns) / sizeof(test_patterns[0]);

    printf("Test 4: Multiple NaN patterns through full VSX round-trip\n");
    for (int i = 0; i < n; i++) {
      uint32_t input = test_patterns[i];
      float f;
      memcpy(&f, &input, 4);
      uint32_t result;
      __asm__ volatile(
          "lwz 3, 0(%1)\n\t"
          "mtvsrws 0, 3\n\t"
          "xscvspdpn 0, 0\n\t"
          "xscvdpspn 0, 0\n\t"
          "mfvsrd 3, 0\n\t"
          "srdi 3, 3, 32\n\t"
          "stw 3, 0(%0)"
          :
          : "r"(&result), "r"(&f)
          : "r3", "vs0", "memory");
      int is_snan = ((input & 0x7F800000) == 0x7F800000) &&
                    ((input & 0x00400000) == 0) && ((input & 0x003FFFFF) != 0);
      printf("  0x%08X -> 0x%08X  %s  (%s)\n", input, result,
             result == input ? "PRESERVED" : "MODIFIED",
             is_snan ? "sNaN" : "qNaN");
    }
    printf("\n");
  }

  // Test 5: Does xscvspdpn alone quiet sNaN? (without stfs)
  {
    printf("Test 5: Does xscvspdpn quiet sNaN? (check double bits)\n");
    float f;
    memcpy(&f, &snan_bits, 4);
    uint64_t double_bits;
    __asm__ volatile(
        "lwz 3, 0(%1)\n\t"
        "mtvsrws 0, 3\n\t"
        "xscvspdpn 0, 0\n\t"
        "mfvsrd %0, 0"
        : "=r"(double_bits)
        : "r"(&f)
        : "r3", "vs0");
    // float32 sNaN 0x7FA00000:
    //   sign=0, exp=0xFF, frac=0x200000
    // As double: sign=0, exp=0x7FF, frac should be 0x4000000000000 (sNaN)
    //   or 0xC000000000000 if quieted (qNaN)
    // sNaN double: quiet bit (bit 51) = 0
    // qNaN double: quiet bit (bit 51) = 1
    int is_snan_double =
        ((double_bits & 0x7FF0000000000000ULL) == 0x7FF0000000000000ULL) &&
        ((double_bits & 0x0008000000000000ULL) == 0);
    int is_qnan_double =
        ((double_bits & 0x7FF0000000000000ULL) == 0x7FF0000000000000ULL) &&
        ((double_bits & 0x0008000000000000ULL) != 0);
    printf("  Double bits: 0x%016lX  (%s)\n\n", double_bits,
           is_snan_double   ? "sNaN in double"
           : is_qnan_double ? "qNaN in double"
                            : "other");
  }

  return 0;
}
