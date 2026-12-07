/*
 * Compact replacement for libgcc's signed division helper on Cortex-M0.
 *
 * The Cortex-M0 has no hardware divider. The only signed division in this
 * firmware is a single modulo in libopencm3's USB control code (needs_zlp()),
 * which makes the linker pull in libgcc's __divsi3 (about 460 bytes).
 * The unsigned division (__udivsi3) is needed anyway, so the signed variant
 * is built on top of it here, saving roughly 400 bytes of flash.
 *
 * If anything ever references __divsi3, libgcc's object will be linked as well and the build fails with a duplicate symbol error, so
 * this cannot silently go wrong.
 */

#include <stdint.h>

#if defined(__ARM_ARCH_6M__)

/* AEABI unsigned division helper from libgcc: quotient in r0, remainder in r1 */
uint64_t __aeabi_uidivmod(uint32_t numerator, uint32_t denominator);
uint64_t __aeabi_idivmod(int32_t numerator, int32_t denominator);
int32_t __aeabi_idiv(int32_t numerator, int32_t denominator);

/* Returns the quotient in r0 and the remainder in r1, as required by the AEABI. */
__attribute__((used))
uint64_t __aeabi_idivmod(int32_t numerator, int32_t denominator) {
    uint32_t n = (numerator < 0) ? -(uint32_t)numerator : (uint32_t)numerator;
    uint32_t d = (denominator < 0) ? -(uint32_t)denominator : (uint32_t)denominator;

    /* Explicit call, so the compiler cannot turn this back into a signed division */
    uint64_t result = __aeabi_uidivmod(n, d);
    uint32_t quotient = (uint32_t)result;
    uint32_t remainder = (uint32_t)(result >> 32);

    if ((numerator < 0) != (denominator < 0)) {
        quotient = -quotient;
    }
    if (numerator < 0) {
        remainder = -remainder;
    }

    return ((uint64_t)remainder << 32) | quotient;
}

/*
 * GCC may emit a reference to __aeabi_idiv even when no signed division is
 * left after optimization, which would pull in libgcc's __divsi3 again.
 */
__attribute__((used))
int32_t __aeabi_idiv(int32_t numerator, int32_t denominator) {
    return (int32_t)(uint32_t)__aeabi_idivmod(numerator, denominator);
}

#endif
