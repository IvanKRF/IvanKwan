module fetch_stage #(
    parameter logic [31:0] BASE_ADDR = 32'hBFC0_0000
) (
    input logic clk,
    input logic rst,
    input logic StallF, // from hazard unit: 1 = hold the PC

    input logic [31:0] PredPCNextF, // predicted PC from branch predictor
    input logic [31:0] PCActualE,   // actual pc obtained from execute, to correct pc if needed
    input logic MispredictE,        // misprediction signal

    output logic [31:0] PCF, // the current PC, to instruction memory and the F -> D register
    output logic [31:0] PCPlus4F // PC + 4
    

);
    logic [31:0] PCNextF; // PCF' in the schematic


    assign PCPlus4F = PCF + 32'd4;
    // assign next pc as prediction, unless recovering from mispredict
    // JALR treated as always mispredict
    assign PCNextF = (MispredictE) ? PCActualE : PredPCNextF; 


    always_ff @(posedge clk, posedge rst) 
        if (rst)
            PCF <= BASE_ADDR;
        else if (!StallF) 
            PCF <= PCNextF;
    

endmodule
