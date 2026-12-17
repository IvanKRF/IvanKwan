.text
.globl main
# tests lb, lh, lhu, lw, sh and sw
# each loaded value is added to s1; a0 = s1 at the end
main:
    li      s0, 0x10000         # s0 = base of data memory
    addi    s1, zero, 0         # s1 = 0, the running sum

    addi    t0, zero, 0x81      # put bytes 0x81, 0x92, 0x23, 0xf4
    sb      t0, 0(s0)           #   at 0x10000 to 0x10003
    addi    t0, zero, 0x92
    sb      t0, 1(s0)
    addi    t0, zero, 0x23
    sb      t0, 2(s0)
    addi    t0, zero, 0xf4
    sb      t0, 3(s0)

    lb      t1, 1(s0)           # t1 = 0xffffff92
    add     s1, s1, t1
    lh      t1, 2(s0)           # t1 = 0xfffff423
    add     s1, s1, t1
    lhu     t1, 0(s0)           # t1 = 0x00009281
    add     s1, s1, t1
    lw      t1, 0(s0)           # t1 = 0xf4239281
    add     s1, s1, t1

    addi    t0, zero, 0x11      # put bytes 0x11, 0x22, 0x33, 0x44
    sb      t0, 4(s0)           # at 0x10004 to 0x10007
    sb      t0, 8(s0)           # and again at 0x10008 to 0x1000b
    addi    t0, zero, 0x22
    sb      t0, 5(s0)
    sb      t0, 9(s0)
    addi    t0, zero, 0x33
    sb      t0, 6(s0)
    sb      t0, 10(s0)
    addi    t0, zero, 0x44
    sb      t0, 7(s0)
    sb      t0, 11(s0)

    li      t0, 0x5566aabb      # t0 = 0x5566aabb
    sh      t0, 4(s0)           # write 0xaabb at 0x10004
    sw      t0, 8(s0)           # write 0x5566aabb at 0x10008
    lw      t1, 4(s0)           # t1 = 0x4433aabb
    add     s1, s1, t1
    lw      t1, 8(s0)           # t1 = 0x5566aabb
    add     s1, s1, t1

    addi    a0, s1, 0           # a0 = s1, expected 0x8dbe6e2d
finish:
    bne     a0, zero, finish    # stay here
