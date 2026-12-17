module top #(
    parameter int unsigned DATA_WIDTH   = 32,
    parameter int unsigned BTB_BITS     = 8,            // branch target buffer has 2^BTB_BITS
    parameter PROG_FILE          = "program.hex" // filename of assembly code    
) (
    input   logic clk,
    input   logic rst,
    input   logic trigger,
    output  logic MispredictE, // for debug

    output  logic [DATA_WIDTH-1:0] a0
);

    // Fetch
    logic [31:0] PCF; // current PC
    logic [31:0] PCPlus4F;
    logic [31:0] InstrF; // instruction from instruction memory

    // Decode
    logic [31:0] InstrD, PCD, PCPlus4D; // from F/D register

    // control signals from decode_stage
    logic RegWriteD;
    logic [1:0] ResultSrcD;
    logic MemWriteD;
    logic JumpD, BranchD, JalrD;
    logic [3:0] ALUControlD;
    logic ALUSrcAD, ALUSrcBD;

    // data from decode_stage
    logic [31:0] RD1D, RD2D, ImmExtD;
    logic [4:0] Rs1D, Rs2D, RdD;
    logic [2:0] funct3D;

    // Execute
    // control from D/E register
    logic RegWriteE;
    logic [1:0] ResultSrcE;
    logic MemWriteE;
    logic JumpE, BranchE, JalrE;
    logic [3:0] ALUControlE;
    logic ALUSrcAE, ALUSrcBE;

    // data from D/E register
    logic [31:0] RD1E, RD2E, PCE, ImmExtE, PCPlus4E;
    logic [4:0] Rs1E, Rs2E, RdE;
    logic [2:0] funct3E;

    logic [31:0] SrcAE; // after forwarding mux A
    logic [31:0] WriteDataE; // after forwarding mux B (also the store data)
    logic [31:0] ALUResultE;
    logic [31:0] PCTargetE; // branch/jump target, to Fetch
    logic [1:0] PCSrcE; // 00 = PC+4, otherwise taken, to Fetch and hazard unit

    // Memory
    logic RegWriteM;
    logic [1:0] ResultSrcM;
    logic MemWriteM;
    logic [31:0] ALUResultM, WriteDataM, PCPlus4M;
    logic [4:0] RdM;
    logic [2:0] funct3M; // byte/half/word for data memory
    logic [31:0] ReadDataM;


    // cache <-> main memory
    localparam int ADDR_WIDTH   = 17;
    localparam int OFFSET_BITS  = 4;        // 16 byte blocks
    localparam int SET_BITS     = 3;        // 8 sets x 2 ways
    localparam int BLOCK_BITS   = 8 * (1 << OFFSET_BITS);

    logic                   MemRead;        // 1 for load
    logic                   cache_hit;
    logic [ADDR_WIDTH-1:0]  mem_raddr, mem_waddr;
    logic [BLOCK_BITS-1:0]  mem_rdata, mem_wdata;
    logic                   mem_we;

    logic [DATA_WIDTH - 1: 0] result;

    assign MemRead = (ResultSrcM == 2'b01);      // loads select ReadData in the result


    // Writeback 
    logic RegWriteW;
    logic [1:0] ResultSrcW;
    logic [31:0] ALUResultW, ReadDataW, PCPlus4W;
    logic [4:0] RdW;
    logic [31:0] ResultW;

    // Hazard unit signals
    logic StallF, StallD, FlushD, FlushE;
    logic [1:0] ForwardAE, ForwardBE; // 00 = register file, 01 = ResultW, 10 = ALUResultM


    // Branch Predictor Signals
    // logic MispredictE;
    logic [31:0] PCActualE;
    // predicted next pc flows from Fetch to Execute, where we check it against the actual next pc
    logic [31:0] PredPCNextF, PredPCNextD, PredPCNextE;

    // Fetch
    fetch_stage fetch (
        .clk(clk),
        .rst(rst),
        .StallF(StallF),
        .MispredictE(MispredictE),
        .PCF(PCF),
        .PCPlus4F(PCPlus4F),
        .PredPCNextF(PredPCNextF),
        .PCActualE(PCActualE)
    );

    instruction_memory #(.PROG_FILE(PROG_FILE)) instr_mem (
        .clk(clk),
        .pc(PCF),
        .instr(InstrF)
    );

    // F/D register
    // order must match on d and q: {Instr, PC, PCPlus4, PredPCNext}
    pipeline_reg #(.WIDTH(128)) reg_FD (
        .clk(clk),
        .rst(rst),
        .en(~StallD), // stall = hold
        .clr(FlushD), // flush = load 0s (NOP)
        .d({InstrF, PCF, PCPlus4F, PredPCNextF}),
        .q({InstrD, PCD, PCPlus4D, PredPCNextD})
    );

    // Decode
    decode_stage decode (
        .clk(clk),
        .rst(rst),
        .InstrD(InstrD),
        .RegWriteW(RegWriteW),
        .RdW(RdW),
        .ResultW(ResultW),
        .RegWriteD(RegWriteD),
        .ResultSrcD(ResultSrcD),
        .MemWriteD(MemWriteD),
        .JumpD(JumpD),
        .BranchD(BranchD),
        .JalrD(JalrD),
        .ALUControlD(ALUControlD),
        .ALUSrcAD(ALUSrcAD),
        .ALUSrcBD(ALUSrcBD),
        .RD1D(RD1D),
        .RD2D(RD2D),
        .ImmExtD(ImmExtD),
        .Rs1D(Rs1D),
        .Rs2D(Rs2D),
        .RdD(RdD),
        .funct3D(funct3D),
        .a0(a0)
    );

    // D/E register
    // control: 1 + 2 + 1 + 1 + 1 + 1 + 4 + 1 + 1 = 13 bits
    // data: 6 x 32 + 3 x 5 + 3 = 210 bits
    pipeline_reg #(.WIDTH(223)) reg_DE (
        .clk(clk),
        .rst(rst),
        .en(1'b1), // never stalls
        .clr(FlushE),
        .d({RegWriteD, ResultSrcD, MemWriteD, JumpD, BranchD, JalrD, ALUControlD, ALUSrcAD, ALUSrcBD,
            RD1D, RD2D, PCD, ImmExtD, PCPlus4D, PredPCNextD, Rs1D, Rs2D, RdD, funct3D}),
        .q({RegWriteE, ResultSrcE, MemWriteE, JumpE, BranchE, JalrE, ALUControlE, ALUSrcAE, ALUSrcBE,
            RD1E, RD2E, PCE, ImmExtE, PCPlus4E, PredPCNextE, Rs1E, Rs2E, RdE, funct3E})
    );

    // Execute
    // forwarding muxes: 00 = RD1E/RD2E, 01 = ResultW, 10 = ALUResultM (11 unused)
    mux_4 forward_A (
        .in0(RD1E),
        .in1(ResultW),
        .in2(ALUResultM),
        .in3('0),
        .sel(ForwardAE),
        .out(SrcAE)
    );

    mux_4 forward_B (
        .in0(RD2E),
        .in1(ResultW),
        .in2(ALUResultM),
        .in3('0),
        .sel(ForwardBE),
        .out(WriteDataE)
    );

    execute_stage execute (
        .SrcAE(SrcAE),
        .WriteDataE(WriteDataE),
        .PCE(PCE),
        .PCPlus4E(PCPlus4E),
        .PredPCNextE(PredPCNextE),
        .PCActualE(PCActualE),
        .ImmExtE(ImmExtE),
        .ALUControlE(ALUControlE),
        .ALUSrcAE(ALUSrcAE),
        .ALUSrcBE(ALUSrcBE),
        .BranchE(BranchE),
        .JumpE(JumpE),
        .JalrE(JalrE),
        .funct3E(funct3E),
        .ALUResultE(ALUResultE),
        .PCSrcE(PCSrcE),
        .PCTargetE(PCTargetE),
        .MispredictE(MispredictE)
    );

    // E/M register
    // control: 1 + 2 + 1 = 4 bits, data: 3 x 32 + 5 + 3 = 104 bits
    pipeline_reg #(.WIDTH(108)) reg_EM (
        .clk(clk),
        .rst(rst),
        .en(1'b1),
        .clr(1'b0),
        .d({RegWriteE, ResultSrcE, MemWriteE, ALUResultE, WriteDataE, PCPlus4E, RdE, funct3E}),
        .q({RegWriteM, ResultSrcM, MemWriteM, ALUResultM, WriteDataM, PCPlus4M, RdM, funct3M})
    );

    // Memory
    
    sa2_cache #(
        .ADDR_WIDTH(ADDR_WIDTH),
        .OFFSET_BITS(OFFSET_BITS),
        .SET_BITS(SET_BITS)
    ) cache (
        .clk(clk),
        .addr(ALUResultM[ADDR_WIDTH-1:0]),
        .WriteData(WriteDataM),
        .MemWrite(MemWriteM),
        .MemRead(MemRead),
        .funct3(funct3M),
        .ReadData(ReadDataM),
        .hit(cache_hit),
        // memory side
        .mem_rdata(mem_rdata),
        .mem_raddr(mem_raddr),
        .mem_we(mem_we),
        .mem_wdata(mem_wdata),
        .mem_waddr(mem_waddr)    
    );

    main_memory #(
        .ADDR_WIDTH(ADDR_WIDTH),
        .BLOCK_BYTES(1 << OFFSET_BITS)
    ) mainmem (
        .clk(clk),
        .raddr(mem_raddr),
        .rdata(mem_rdata),
        .we(mem_we),
        .waddr(mem_waddr),
        .wdata(mem_wdata)
    );


    // M/W register
    // control: 1 + 2 = 3 bits, data: 3 x 32 + 5 = 101 bits
    pipeline_reg #(.WIDTH(104)) reg_MW (
        .clk(clk),
        .rst(rst),
        .en(1'b1),
        .clr(1'b0),
        .d({RegWriteM, ResultSrcM, ALUResultM, ReadDataM, PCPlus4M, RdM}),
        .q({RegWriteW, ResultSrcW, ALUResultW, ReadDataW, PCPlus4W, RdW})
    );

    // Writeback
    writeback_stage writeback (
        .ALUResultW(ALUResultW),
        .ReadDataW(ReadDataW),
        .PCPlus4W(PCPlus4W),
        .ResultSrcW(ResultSrcW),
        .ResultW(ResultW)
    );

    // hazard unit
    hazard_unit hazard_u (
        .Rs1D(Rs1D),
        .Rs2D(Rs2D),
        .Rs1E(Rs1E),
        .Rs2E(Rs2E),
        .RdE(RdE),
        .RdM(RdM),
        .RdW(RdW),
        .RegWriteM(RegWriteM),
        .RegWriteW(RegWriteW),
        .MispredictE(MispredictE),
        .ResultSrcE_0(ResultSrcE[0]),
        .ForwardAE(ForwardAE),
        .ForwardBE(ForwardBE),
        .StallD(StallD),
        .StallF(StallF),
        .FlushD(FlushD), 
        .FlushE(FlushE)
    );

    // branch predictor
    branch_predictor #(.N(BTB_BITS)) predictor (
        .clk(clk),
        .rst(rst),
        .PCF(PCF),
        .PCE(PCE),
        .BranchE(BranchE),
        .JumpE(JumpE),
        .JalrE(JalrE),
        .PCTargetE(PCTargetE),
        .PCSrcE(PCSrcE),
        .PredPCNextF(PredPCNextF)
    );



endmodule
