.text
.globl main
# tests that the two instructions fetched after a taken branch or a jump are flushed
# each result is added to s1; a0 = s1 at the end
main:
    addi    t0, zero, 1         # t0 = 1
    addi    s1, zero, 0         # s1 = 0, the running sum

    # 1. a taken branch: the two instructions after it are flushed
    bne     t0, zero, target    # taken: t0 is not 0
    addi    s1, s1, 1           # skipped
    addi    s1, s1, 2           # skipped
target:
    addi    s1, s1, 3           # s1 = 3

    # 2. jal: the two instructions after it are flushed, then run after the return
    jal     ra, add_300         # s1 = 303 in add_300
    addi    s1, s1, 10          # s1 = 313
    addi    s1, s1, 20          # s1 = 333

    # 3. j: the two instructions after it are flushed
    j       done                # jump over add_300
    addi    s1, s1, 100         # skipped
    addi    s1, s1, 200         # skipped

    # 4. ret: the two instructions after it are flushed
add_300:
    addi    s1, s1, 300         # s1 += 300
    ret                         # back to the instruction after jal
    addi    s1, s1, 1000        # skipped
    addi    s1, s1, 2000        # skipped

done:
    addi    a0, s1, 0           # a0 = s1, expected 333
finish:
    bne     a0, zero, finish    # stay here
