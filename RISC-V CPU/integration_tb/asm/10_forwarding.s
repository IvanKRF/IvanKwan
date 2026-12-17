.text
.globl main
# tests forwarding in the pipeline
# each result is added to s1; a0 = s1 at the end
main:
    li      s0, 0x10000         # s0 = base of data memory
    addi    s1, zero, 0         # s1 = 0, the running sum

    # 1. used by the next instruction: from the Memory stage
    addi    t0, zero, 5         # t0 = 5
    addi    t1, t0, 16          # t1 = 21    t0 from Memory
    add     s1, s1, t1          # s1 = 21    t1 from Memory

    # 2. both operands forwarded, one from Memory, one from Writeback
    addi    t2, zero, 7         # t2 = 7
    addi    t3, zero, 64        # t3 = 64
    add     t4, t2, t3          # t4 = 71    t2 from Writeback, t3 from Memory
    add     t0, t4, t3          # t0 = 135   t4 from Memory, t3 from Writeback
    add     s1, s1, t4          # s1 = 92
    add     s1, s1, t0          # s1 = 227

    # 3. three apart: written at the falling edge, read in the same cycle
    addi    t1, zero, 300       # t1 = 300
    addi    t2, zero, 0         # t2 = 0
    addi    t2, zero, 0         # t2 = 0
    add     t2, t1, zero        # t2 = 300   t1 read from the register file
    add     s1, s1, t2          # s1 = 527

    # 4. the same register written twice: use the newer value
    addi    t3, zero, 1         # t3 = 1
    addi    t3, zero, 2         # t3 = 2
    add     t4, t3, zero        # t4 = 2     t3 from Memory, not Writeback
    addi    t0, zero, 8         # t0 = 8
    addi    t0, zero, 16        # t0 = 16
    add     t1, zero, t0        # t1 = 16    t0 from Memory, not Writeback
    add     s1, s1, t4          # s1 = 529
    add     s1, s1, t1          # s1 = 545

    # 5. x0 is never forwarded
    addi    zero, t1, 5         # writes x0: no effect, x0 stays 0
    addi    a1, zero, 32        # a1 = 32    x0 is 0, not 21
    add     t2, a1, zero        # t2 = 32    x0 is 0, not 21
    add     s1, s1, t2          # s1 = 577

    # 6. sw writes no register, so it is never forwarded
    #    bits 11:7 of "sw t1, 28(s0)" hold 28, the number of t3
    sw      t1, 28(s0)          # mem[0x1001c] = 16
    add     t4, t3, zero        # t4 = 2     t3 is 2, not 0x1001c
    add     t0, zero, t3        # t0 = 2     t3 is 2, not 0x1001c
    add     s1, s1, t4          # s1 = 579
    add     s1, s1, t0          # s1 = 581

    # 7. the value sw stores is forwarded too
    addi    t1, zero, 85        # t1 = 85
    sw      t1, 0(s0)           # mem[0x10000] = 85    t1 from Memory
    lw      t2, 0(s0)           # t2 = 85
    addi    t3, zero, 0         # t3 = 0, keeps lw and its user two apart
    add     s1, s1, t2          # s1 = 666    t2 from Writeback

    # 8. a branch compares forwarded values
    addi    t0, zero, 9         # t0 = 9
    addi    t1, zero, 9         # t1 = 9
    beq     t0, t1, equal       # taken: t0 from Writeback, t1 from Memory
    addi    s1, s1, 1000        # skipped
equal:
    addi    s1, s1, 1           # s1 = 667

    addi    a0, s1, 0           # a0 = s1, expected 667
finish:
    bne     a0, zero, finish    # stay here