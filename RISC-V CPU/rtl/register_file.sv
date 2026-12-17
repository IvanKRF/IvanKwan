module register_file #(
    parameter int unsigned ADDR_WIDTH = 5,
    parameter int unsigned DATA_WIDTH = 32,
    parameter int unsigned REG_NUM = 32
) (
    input logic                     clk,             // clk
    input logic                     we3,             // write enable
    input logic                     rst,             // reset
    input logic [ADDR_WIDTH - 1: 0]    ad1, ad2, ad3,   // register address
    input logic [DATA_WIDTH - 1: 0]    wd3,              // write data
    output logic [DATA_WIDTH - 1: 0]   rd1, rd2,        // read data 
    output logic [DATA_WIDTH - 1: 0]   a0              // a0 register val

);


    // three ported register file
    // read two ports combinationally
    // write third port on rising edge of clock
    // register 0 hardwired to 0
    // register array

    logic [DATA_WIDTH - 1: 0] reg_file [REG_NUM - 1:0];

    // write on negative clock edge, following pipelined cpu
    always_ff @ (negedge clk) 
        if (rst) begin
            for (int i = 0; i < 2 ** ADDR_WIDTH; i++) begin
                reg_file[i] <= '0;
            end
        end
        // write to register address 3
        // ignore if reg address 0
        else if (we3 && ad3 != 0) reg_file[ad3] <= wd3;      

    // read register values. special case for reg 0
    assign rd1 = (ad1 != 0)  ? reg_file[ad1] : 0;
    assign rd2 = (ad2 != 0)  ? reg_file[ad2] : 0;

    // in riscv convention a0 corresponds to x10
    assign a0 = reg_file[10];
    
endmodule

