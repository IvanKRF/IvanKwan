module sign_extend (
    /* verilator lint_off UNUSED */
    input logic [31:0] instr, // instruction from memory
    /* verilator lint_on UNUSED */
    input logic [2:0]  imm_src, // 000 = I-type, 001 = S-type, 010 = B-type, 011 = U-type, 100 = J-type
    output logic [31:0] imm_op // Decoded immediate offset
);

    logic [11:0] i_imm;
    logic [11:0] s_imm;
    logic [12:0] b_imm;
    logic [19:0] u_imm;
    logic [20:0] j_imm;

    assign i_imm = instr[31:20];
    assign s_imm = {instr[31:25], instr[11:7]};
    assign b_imm = {instr[31], instr[7], instr[30:25], instr[11:8], 1'b0};
    assign u_imm = instr[31:12];
    assign j_imm = {instr[31], instr[19:12], instr[20], instr[30:21], 1'b0};

    always_comb 
        case (imm_src)
            3'b000: imm_op = {{20{i_imm[11]}}, i_imm};
            3'b001: imm_op = {{20{s_imm[11]}}, s_imm};
            3'b010: imm_op = {{19{b_imm[12]}}, b_imm};
            3'b011: imm_op = {u_imm, {12{1'b0}}};
            3'b100: imm_op = {{11{j_imm[20]}}, j_imm};
            default: imm_op = 32'b0;
        endcase
    

endmodule
