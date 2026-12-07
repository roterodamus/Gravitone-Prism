/* SPDX-License-Identifier: GPL-3.0-only */
    .section .text.prism_primitive_loops,"ax",@progbits
    .p2align 1
    .global prism_primitive_counted
    .global prism_primitive_repeat

/* r0 points at words, r1 is the nonzero count and r2 is the initial sum. */
prism_primitive_counted:
.Lcounted:
    r3 = [r0++=4]
    r2 += r3
    if (--r1 != 0) goto .Lcounted
    r0 = r2
    rts

prism_primitive_repeat:
    /* A short hardware repeat is nested in an ordinary outer loop.
       Keep the exact same count, address and input order as the reference. */
    sp += -4
    [sp] = r4
    r1 >>= 2
.Lrepeat:
    r4 = 4
    rep r4 {
        r3 = [r0++=4]
        r2 += r3
    }
    if (--r1 != 0) goto .Lrepeat
    r0 = r2
    r4 = [sp]
    sp += 4
    rts
