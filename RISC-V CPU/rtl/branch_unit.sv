// Branch decision unit
module branch_unit (
    input logic Branch,
    input logic Jump,
    input logic Jalr,
    input logic [2:0] funct3, // instr[14:12]
    input logic zero,
    input logic lt,
    input logic ltu,

    output logic [1:0] PCSrc // 00 = PC + 4, 01 = PC + imm, 10 = (rs1 + imm) & ~1
);

    logic take_branch; // 1 = branch, 0 = don't branch

    always_comb begin
        take_branch = '0;
        case(funct3)
            3'b000: take_branch = zero; // beq
            3'b001: take_branch = ~zero; // bne
            3'b100: take_branch = lt; //blt
            3'b101: take_branch = ~lt; // bge
            3'b110: take_branch = ltu; // bltu
            3'b111: take_branch = ~ltu; // bgeu
            default:;
        endcase
    end

    always_comb begin
        if (Jalr) begin
            PCSrc = 2'b10;
        end
        else if (Jump) begin
            PCSrc = 2'b01;
        end
        else if (Branch && take_branch) begin // branch that's taken
            PCSrc = 2'b01;
        end
        else begin
            PCSrc = 2'b00;
        end
    end

endmodule
