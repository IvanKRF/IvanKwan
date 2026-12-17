module control_unit (
    input logic [6:0] opcode, // instr[6:0]
    input logic [2:0] funct3, // instr[14:12]
    input logic funct7_5, // instr[30]

    output logic RegWrite, // 1 enables register write
    output logic [1:0] ResultSrc, // 00 = ALU result, 01 = data from mem (lw), 10 = PC + 4 (jal/jalr)
    output logic MemWrite, // 1 = write to data memory (sw)
    output logic [3:0] ALUctrl, // select ALU operations
    output logic ALUsrcA, // ALU input A: 0 = rs1, 1 = PC
    output logic ALUsrcB, // ALU input B: 0 = rs2, 1 = imm
    output logic [2:0] ImmSrc, // 000 = I-type, 001 = S-type, 010 = B-type, 011 = U-type, 100 = J-type
    output logic Branch, // 1 = Branch Instruction
    output logic Jump, // 1 = jal or jalr
    output logic Jalr // 1 = jalr
);

    logic [1:0] ALUOp; // 00 = add, 01 = sub, 10 = funct3, 11 pass B

    always_comb begin
        //Before the case
        RegWrite = '0;
        ResultSrc = '0;
        MemWrite = '0;
        ALUOp = '0;
        ALUsrcA = '0;
        ALUsrcB = '0;
        ImmSrc = '0;
        Branch = '0;
        Jump = '0;
        Jalr = '0;

        case(opcode)
            7'b0110011: begin // R-type
                RegWrite = 1'b1;
                ALUOp = 2'b10;
            end
            7'b0010011: begin //I-ALU
                RegWrite = 1'b1;
                ALUsrcB = 1'b1;
                ALUOp = 2'b10;
            end
            7'b0000011: begin // lw
                RegWrite = 1'b1;
                ALUsrcB = 1'b1;
                ResultSrc = 2'b01;
            end
            7'b0100011: begin //sw
                ImmSrc = 3'b001;
                ALUsrcB = 1'b1;
                MemWrite = 1'b1;
            end
            7'b1100011: begin // branch
                ImmSrc = 3'b010;
                Branch = 1'b1;
                ALUOp = 2'b01;
            end
            7'b1101111: begin // jal
                RegWrite = 1'b1;
                ImmSrc = 3'b100;
                ResultSrc = 2'b10;
                Jump = 1'b1;
            end
            7'b1100111: begin // jalr
                RegWrite = 1'b1;
                ALUsrcB = 1'b1;
                ResultSrc = 2'b10;
                Jump = 1'b1;
                Jalr = 1'b1;
            end
            7'b0110111: begin // lui
                RegWrite = 1'b1;
                ImmSrc = 3'b011;
                ALUsrcB = 1'b1;
                ALUOp = 2'b11;
            end
            7'b0010111: begin // auipc
                RegWrite = 1'b1;
                ImmSrc = 3'b011;
                ALUsrcA = 1'b1;
                ALUsrcB = 1'b1;
            end
            default:;
        endcase
    end

    logic bit3;
    assign bit3 = funct7_5 && (opcode == 7'b0110011 || funct3 == 3'b101);

    always_comb begin // ALU decoder
        ALUctrl = '0;
        case(ALUOp)
            2'b00: ALUctrl = 4'b0000;
            2'b01: ALUctrl = 4'b1000;
            2'b10: ALUctrl = {bit3, funct3};
            2'b11: ALUctrl = 4'b1111;
        endcase
    end



endmodule
