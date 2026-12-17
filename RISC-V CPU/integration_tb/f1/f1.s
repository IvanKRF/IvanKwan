.text
.globl main
main:
    addi    t1, zero, 0xff      # t1 = 255
    addi    t2, zero, 1         # lfsr = 1
    addi    a0, zero, 0         # all lights off
lights:
    add     t0, a0, a0          # t0 = a0 * 2
    addi    a0, t0, 1           # turn on next light
    addi    a1, zero, 22        # a1 = 22 → about 1 s
    jal     ra, delay           # call delay
    bne     a0, t1, lights      # if not all lights on, go to lights
    srli    t3, t2, 2           # t3 = lfsr >> 2
    andi    t3, t3, 1           # t3 = bit 2
    srli    t4, t2, 6           # t4 = lfsr >> 6
    andi    t4, t4, 1           # t4 = bit 6
    xor     t3, t3, t4          # t3 = bit 2 ^ bit 6
    add     t2, t2, t2          # lfsr = lfsr * 2
    andi    t2, t2, 0x7f        # keep 7 bits
    add     t2, t2, t3          # bit 0 ← new bit
    addi    a1, t2, 0           # a1 = lfsr → random delay
    jal     ra, delay           # call delay
    addi    a0, zero, 0         # all lights off
    addi    a1, zero, 66        # a1 = 66 → about 3 s
    jal     ra, delay           # call delay
    j       lights              # start again
delay:
    addi    a1, a1, -1          # a1 = a1 - 1
    bne     a1, zero, delay     # if a1 != 0, go to delay
    ret                         # return to caller
