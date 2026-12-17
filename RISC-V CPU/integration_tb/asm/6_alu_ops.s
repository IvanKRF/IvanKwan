.text
.globl main
main: 
# Tests the ALU instructions not used by tests 1-5
# Each result is added into s0
# Pick operands so every result is different and non-zero
# So a wrong result changes the final a0

# operands
    li      s0, 0            # s0 = running checksum
    li      t0, 12           # t0 = small positive
    li      t1, -8           # t1 = negative   
    li      t3, 3            # t3 = shift amount 3
    li      t4, 2            # t4 = shift amount 2
    li      t5, 28           # t5 = shift amount 28

# R-type arithmetic
    sub     t2, t0, t1      # TEST: t2 = t0 - t1 = 12 - (-8) = 20
    add     s0, s0, t2      # checksum

# R-type logic
    and     t2, t0, t1      # TEST: 0x0C & 0xFFFFFFF8 = 8
    add     s0, s0, t2      # checksum
    or      t2, t0, t1      # TEST 0x0C | 0xFFFFFFF8 = -4 (0xFFFFFFFC)
    add     s0, s0, t2      # checksum
    xor     t2, t0, t1      # TEST 0X0C ^ 0xFFFFFFF8 = -12 (0xFFFFFFF4)
    add     s0, s0, t2      # checksum

# I-type logic
    andi    t2, t0, 9       # TEST: 01100 & 01001 = 01000 = 8
    add     s0, s0, t2      # checksum
    ori     t2, t0, 9       # TEST: 01100 | 01001 = 01101 = 13
    add     s0, s0, t2      # checksum
    xori    t2, t0, 9       # TEST: 01100 ^ 01001 = 00101 = 5
    add     s0, s0, t2      # checksum

# Shifts (register amount)
    sll     t2, t0, t3      # TEST: 12 << 3 = 96  
    add     s0, s0, t2      # checksum
    srl     t2, t1, t5      # TEST: 0xFFFFFFF8 >> 28 (0s) = 15 
    add     s0, s0, t2      # checksum
    sra     t2, t1, t4      # TEST: 0xFFFFFFF8 >>> 2 (sign fill) = -2
    add     s0, s0, t2      # checksum

# Shifts (immediate amount)
    slli    t2, t0, 2       # TEST: 12 << 2 = 48
    add     s0, s0, t2      # checksum
    srli    t2, t1, 29       # TEST: 0xFFFFFFF8 >> 29 (0s) = 7
    add     s0, s0, t2      # checksum
    srai    t2, t1, 3       # TEST: 0xFFFFFFF8 >>> 3 (sign fill) = -1
    add     s0, s0, t2      # checksum

# Comparisons (1 = true, 0 = false)
    slt     t2, t1, t0      # TEST: signed -8 < 12              = 1
    add     s0, s0, t2      # checksum
    sltu    t2, t0, t1      # TEST: unsigned 12 < 0xFFFFFFF8    = 1
    add     s0, s0, t2      # checksum
    slti    t2, t1, -5      # TEST: signed -8 < -5              = 1
    add     s0, s0, t2      # checksum
    sltiu   t2, t0, -1      # TEST: unsigned 12 < 0xFFFFFFFF    = 1
    add     s0, s0, t2      # checksum

# Finish
    # 20 + 8 - 4 - 12 + 8 + 13 + 5 + 96 + 15 - 2 + 48 + 7 - 1 + 1 + 1 + 1 + 1 = 205
    mv a0, s0               # a0 = checksum

finish: # expected answer is 205
    bne a0, zero, finish # loop forever 
