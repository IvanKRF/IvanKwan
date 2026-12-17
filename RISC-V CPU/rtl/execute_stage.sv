module execute_stage (
    input logic [31:0] SrcAE, // from forwarding muxA
    input logic [31:0] WriteDataE, // from forwarding muxB
    input logic [31:0] PCE, // PC for this instruction
    input logic [31:0] PCPlus4E,  // PC for this instruction + 4 
    input logic [31:0] PredPCNextE, // predicted next PC from branch predictor
    input logic [31:0] ImmExtE, // extended immediate
    input logic [3:0] ALUControlE, // ALU operation
    input logic ALUSrcAE,
    input logic ALUSrcBE,
    input logic BranchE, JumpE, JalrE, // from D to E register
    input logic [2:0] funct3E, // branch condition
    output logic [31:0] ALUResultE, // E to M register
    output logic [31:0] PCTargetE, // target pc of branch 
    output logic [31:0] PCActualE, // actual next pc, used if branch prediction was wrong
    output logic [1:0] PCSrcE, // to Fetch and hazard unit: 00 = PC+4, 01 = PC+imm, 10 = jalr
    output logic MispredictE   // check if branch prediction was correct

);

    logic [31:0] ALUInAE; // ALU input A after ALUSrcA mux
    logic [31:0] SrcBE; // ALU input B, after ALUSrcB mux
    logic ZeroE, LTE, LTUE; // ALU flags to branch unit
    logic [31:0] TargetBaseE; // PCE or SrcAE for jalr

    assign ALUInAE = ALUSrcAE ? PCE : SrcAE;
    assign SrcBE = ALUSrcBE ? ImmExtE : WriteDataE;

    alu alu_E (
        .ctrl(ALUControlE),
        .a(ALUInAE),
        .b(SrcBE),
        .out(ALUResultE),
        .zero(ZeroE),
        .lt(LTE),
        .ltu(LTUE)
    );

    branch_unit branch_unit_E (
        .Branch(BranchE),
        .Jump(JumpE),
        .Jalr(JalrE),
        .funct3(funct3E),
        .zero(ZeroE),
        .lt(LTE),
        .ltu(LTUE),
        .PCSrc(PCSrcE)
    );

    assign TargetBaseE = JalrE ? SrcAE : PCE;
    assign PCTargetE = (TargetBaseE + ImmExtE) & ~32'd1;


    assign PCActualE = (PCSrcE == 2'b00) ? PCPlus4E : PCTargetE; // determine correct PC based on output of branch unit
    assign MispredictE = ((BranchE | JumpE) && (PredPCNextE != PCActualE));    // check prediction if current instruction is branch or jump

endmodule
