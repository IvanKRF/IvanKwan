// Writeback stage: picks the value written back to the register file (ResultW)
module writeback_stage (
    input logic [31:0] ALUResultW, // from M to W register: ALU result
    input logic [31:0] ReadDataW, // from M to W register: data memory read (loads)
    input logic [31:0] PCPlus4W, // from M to W register: return address (jal/jalr)
    input logic [1:0] ResultSrcW, // 00 = ALU result, 01 = memory data, 10 = PC + 4
    output logic [31:0] ResultW // to register file write port and forwarding muxes
);

    always_comb 
        case (ResultSrcW)
            2'b00: ResultW = ALUResultW; // arithematic operations
            2'b01: ResultW = ReadDataW; // lw, lbu...
            2'b10: ResultW = PCPlus4W; // jal, jalr
            default: ResultW = '0; // not used
        endcase
    

endmodule
