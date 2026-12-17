// Decode stage: control unit, register file read, immediate extend
// Register file WRITE port is driven from Writeback (RdW, RegWriteW, ResultW)
module decode_stage (
    input logic clk, // register file writes on the falling edge
    input logic rst, // reset for register file
    input logic [31:0] InstrD, // from F to D register

    // from Writeback: register file write port
    input logic RegWriteW,
    input logic [4:0] RdW,
    input logic [31:0] ResultW,

    // control signals, to D to E register
    output logic RegWriteD,
    output logic [1:0] ResultSrcD, // 00 = ALU result, 01 = memory data, 10 = PC + 4
    output logic MemWriteD,
    output logic JumpD,
    output logic BranchD,
    output logic JalrD,
    output logic [3:0] ALUControlD,
    output logic ALUSrcAD, // 0 = rs1, 1 = PC (auipc)
    output logic ALUSrcBD, // 0 = rs2, 1 = imm

    // data, to D to E register
    output logic [31:0] RD1D, RD2D, // register file read data
    output logic [31:0] ImmExtD, // extended immediate
    output logic [4:0] Rs1D, Rs2D, // also to hazard unit
    output logic [4:0] RdD,
    output logic [2:0] funct3D, // branch condition (E), load/store size (M)

    output logic [31:0] a0 // register x10, for the testbench / Vbuddy
);

    logic [2:0] ImmSrcD; // control unit -> sign extend only, not pipelined

    // register fields are in the same place in every RISC-V format
    assign Rs1D = InstrD[19:15];
    assign Rs2D = InstrD[24:20];
    assign RdD = InstrD[11:7];
    assign funct3D = InstrD[14:12];

    control_unit ctrl_unit_D (
        .opcode(InstrD[6:0]),
        .funct3(InstrD[14:12]),
        .funct7_5(InstrD[30]),
        .RegWrite(RegWriteD),
        .ResultSrc(ResultSrcD),
        .MemWrite(MemWriteD),
        .ALUctrl(ALUControlD),
        .ALUsrcA(ALUSrcAD),
        .ALUsrcB(ALUSrcBD),
        .ImmSrc(ImmSrcD),
        .Branch(BranchD),
        .Jump(JumpD),
        .Jalr(JalrD)
    );

    register_file rf_D (
        .clk(clk),
        .rst(rst),
        .ad1(Rs1D), // read ports: this instruction (D)
        .ad2(Rs2D),
        .ad3(RdW), // write port: the instruction in Writeback (W), not D
        .we3(RegWriteW),
        .wd3(ResultW),
        .rd1(RD1D),
        .rd2(RD2D),
        .a0(a0)
    );

    sign_extend sign_ext_D (
        .instr(InstrD),
        .imm_src(ImmSrcD),
        .imm_op(ImmExtD)
    );

endmodule
