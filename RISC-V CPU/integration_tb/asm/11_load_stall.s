.text
.globl main
# tests the one-cycle stall after lw
# each result is added to s1; a0 = s1 at the end
main:
    li      s0, 0x10000         # s0 = base of data memory
    addi    s1, zero, 0         # s1 = 0, the running sum

    addi    t0, zero, 100       # put 100, 20 and 3
    sw      t0, 0(s0)           # at 0x10000, 0x10004 and 0x10008
    addi    t0, zero, 20
    sw      t0, 4(s0)
    addi    t0, zero, 3
    sw      t0, 8(s0)

    # 1. the next instruction uses the loaded value as rs2
    lw      t1, 0(s0)           # t1 = 100
    add     s1, s1, t1          # s1 = 100   waits one cycle for t1

    # 2. the next instruction uses the loaded value as rs1
    lw      t2, 4(s0)           # t2 = 20
    add     s1, t2, s1          # s1 = 120   waits one cycle for t2

    # 3. the next instruction stores the loaded value
    lw      t3, 8(s0)           # t3 = 3
    sw      t3, 12(s0)          # mem[0x1000c] = 3   waits one cycle for t3
    lw      t4, 12(s0)          # t4 = 3
    add     s1, s1, t4          # s1 = 123   waits one cycle for t4

    # 4. the next instruction is a branch that compares the loaded value
    lw      t0, 0(s0)           # t0 = 100
    beq     t0, t1, same        # taken: t0 and t1 are both 100
    addi    s1, s1, 1000        # skipped
same:
    addi    s1, s1, 1           # s1 = 124

    addi    a0, s1, 0           # a0 = s1, expected 124
finish:
    bne     a0, zero, finish    # stay here
