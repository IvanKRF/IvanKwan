.text
.globl main
# tests beq, blt, bge, bltu and bgeu
# each case doubles s0, then adds 1 if the branch is not taken
main:
    addi    s0, zero, 0         # s0 = 0
    addi    t0, zero, 12        # t0 = 12
    addi    t1, zero, -8        # t1 = -8

    add     s0, s0, s0          # s0 = s0 * 2
    beq     t1, t0, case2       # if -8 == 12, goto case2
    addi    s0, s0, 1           # s0 = s0 + 1
case2:
    add     s0, s0, s0          # s0 = s0 * 2
    beq     t0, t1, case3       # if 12 == -8, goto case3
    addi    s0, s0, 1           # s0 = s0 + 1
case3:
    add     s0, s0, s0          # s0 = s0 * 2
    beq     t0, t0, case4       # if 12 == 12, goto case4
    addi    s0, s0, 1           # s0 = s0 + 1
case4:
    add     s0, s0, s0          # s0 = s0 * 2
    blt     t1, t0, case5       # if -8 < 12, goto case5
    addi    s0, s0, 1           # s0 = s0 + 1
case5:
    add     s0, s0, s0          # s0 = s0 * 2
    blt     t0, t1, case6       # if 12 < -8, goto case6
    addi    s0, s0, 1           # s0 = s0 + 1
case6:
    add     s0, s0, s0          # s0 = s0 * 2
    blt     t0, t0, case7       # if 12 < 12, goto case7
    addi    s0, s0, 1           # s0 = s0 + 1
case7:
    add     s0, s0, s0          # s0 = s0 * 2
    bge     t1, t0, case8       # if -8 >= 12, goto case8
    addi    s0, s0, 1           # s0 = s0 + 1
case8:
    add     s0, s0, s0          # s0 = s0 * 2
    bge     t0, t1, case9       # if 12 >= -8, goto case9
    addi    s0, s0, 1           # s0 = s0 + 1
case9:
    add     s0, s0, s0          # s0 = s0 * 2
    bge     t0, t0, case10      # if 12 >= 12, goto case10
    addi    s0, s0, 1           # s0 = s0 + 1
case10:
    add     s0, s0, s0          # s0 = s0 * 2
    bltu    t1, t0, case11      # unsigned: if 0xfffffff8 < 12, goto case11
    addi    s0, s0, 1           # s0 = s0 + 1
case11:
    add     s0, s0, s0          # s0 = s0 * 2
    bltu    t0, t1, case12      # unsigned: if 12 < 0xfffffff8, goto case12
    addi    s0, s0, 1           # s0 = s0 + 1
case12:
    add     s0, s0, s0          # s0 = s0 * 2
    bltu    t0, t0, case13      # unsigned: if 12 < 12, goto case13
    addi    s0, s0, 1           # s0 = s0 + 1
case13:
    add     s0, s0, s0          # s0 = s0 * 2
    bgeu    t1, t0, case14      # unsigned: if 0xfffffff8 >= 12, goto case14
    addi    s0, s0, 1           # s0 = s0 + 1
case14:
    add     s0, s0, s0          # s0 = s0 * 2
    bgeu    t0, t1, case15      # unsigned: if 12 >= 0xfffffff8, goto case15
    addi    s0, s0, 1           # s0 = s0 + 1
case15:
    add     s0, s0, s0          # s0 = s0 * 2
    bgeu    t0, t0, case16      # unsigned: if 12 >= 12, goto case16
    addi    s0, s0, 1           # s0 = s0 + 1
case16:
    addi    a0, s0, 0           # a0 = s0, expected 0x672a
finish:
    bne     a0, zero, finish    # stay here