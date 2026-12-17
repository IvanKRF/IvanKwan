.text
.globl main
# tests auipc, and jalr with a return address and an offset
# s0 starts at 0xBFC01000, each step adds a different power of 2
main:
    auipc   s0, 1               # s0 = pc + 0x1000  (=0xBFC01000)
    auipc   t3, 0               # t3 = pc           (=0xBFC00004)
    jalr    ra, 16(t3)          # call add_two
    addi    s0, s0, 1           # s0 = s0 + 1
    j       part2               # goto part2
add_two:
    addi    s0, s0, 2           # s0 = s0 + 2
    ret                         # return to caller
part2:
    auipc   ra, 0               # ra = pc           (=0xBFC0001C)
    jalr    ra, 16(ra)          # call add_eight
    addi    s0, s0, 4           # s0 = s0 + 4
    j       finish              # goto finish
add_eight:
    addi    s0, s0, 8           # s0 = s0 + 8
    ret                         # return to caller

finish:     # expected result is 0xBFC0100F
    addi    a0, s0, 0           # a0 = s0
_wait:
    bne     a0, zero, _wait     # loop forever
