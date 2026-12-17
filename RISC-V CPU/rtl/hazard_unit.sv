module hazard_unit #(
    parameter int unsigned ADDR_WIDTH = 5
)(
    input logic [ADDR_WIDTH - 1: 0] Rs1D,             // rs1 from decode stage
    input logic [ADDR_WIDTH - 1: 0] Rs2D,             // rs2 from decode stage
    input logic [ADDR_WIDTH - 1: 0] Rs1E,             // rs1 from exec stage
    input logic [ADDR_WIDTH - 1: 0] Rs2E,             // rs2 from exec stage
    input logic [ADDR_WIDTH - 1: 0] RdE,             // rd from exec stage
    input logic [ADDR_WIDTH - 1: 0] RdM,             // rd from memory stage
    input logic [ADDR_WIDTH - 1: 0] RdW,             // rd from writeback stage
    input logic RegWriteM,                            // regwrite from memory stage
    input logic RegWriteW,                            // regwrite from writeback stage
    input logic MispredictE,                          // CHANGED FOR BRANCH PREDICTION: uses misprediction to determine flush
    input logic ResultSrcE_0,                         // 1: lw is in exec stage

    output logic [1: 0] ForwardAE,                    // mux select to determine forwarding for A
    output logic [1: 0] ForwardBE,                    // mux select to determine forwarding for B
    output logic StallD,                              // stall signal for decode stage
    output logic StallF,                              // stall signal for fetch stage
    output logic FlushD,                              // flush signal for decode stage
    output logic FlushE                             // flush signal for exec stage
    

);

    logic lwStall;

    // solving Read After Write (RAW) data hazard with forwarding
    // forward when destination register matches source register
    always_comb begin
        // A 
        if (((Rs1E == RdM) & RegWriteM) & (Rs1E != 0)) // Forward from Memory stage
            ForwardAE = 2'b10;
        else if (((Rs1E == RdW) & RegWriteW) & (Rs1E != 0)) // Forward from Writeback stage
            ForwardAE = 2'b01;
        else
            ForwardAE = 2'b00;  // No forwarding (use RF output)
        

        // B
        if (((Rs2E == RdM) & RegWriteM) & (Rs2E != 0)) // Forward from Memory stage
            ForwardBE = 2'b10;
        else if (((Rs2E == RdW) & RegWriteW) & (Rs2E != 0)) // Forward from Writeback stage
            ForwardBE = 2'b01;
        else
            ForwardBE = 2'b00;  // No forwarding (use RF output)
    end


    // solving load data hazard with stall
    always_comb begin
        lwStall = ResultSrcE_0 & ((Rs1D == RdE) | (Rs2D == RdE));
        // introduce a bubble which behaves like a nop 

        // decode and fetch pipeline registers retain existing values
        StallF = lwStall;   
        StallD = lwStall;
    end

    // solving control hazard
    // flush when branch is taken or load introduces a bubble
    always_comb begin 
        FlushD = MispredictE; 

        // single line to flush from loading or branching
        FlushE = lwStall | MispredictE; 
    end



endmodule
