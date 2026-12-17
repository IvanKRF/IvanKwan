// DE10-Lite board wrapper for the RISC-V CPU
//   - divides the 50 MHz board clock down for the CPU
//   - KEY0 = reset (active low)
//   - shows a0 on the red LEDs and in bcd on the six 7-segment displays
// The CPU itself (rtl/top.sv) is used unchanged.

module fpga_top (
    input  logic       MAX10_CLK1_50,   // 50 MHz board clock
    input  logic [1:0] KEY,             // push buttons, active LOW
    input  logic [9:0] SW,              // slide switches (not used yet)
    output logic [9:0] LEDR,            // red LEDs
    output logic [7:0] HEX0,            // 7-segment displays, active LOW
    output logic [7:0] HEX1,            //   bit order: {dp, g, f, e, d, c, b, a}
    output logic [7:0] HEX2,
    output logic [7:0] HEX3,
    output logic [7:0] HEX4,
    output logic [7:0] HEX5
);

    // clock divider, to reduce clock speed
    // cpu_clk = 50 MHz / 2^DIV_BITS   (16 -> ~763 Hz, 25 -> ~1.5 Hz)
    localparam int DIV_BITS = 14;

    logic [DIV_BITS-1:0] div = '0;
    always_ff @(posedge MAX10_CLK1_50)
        div <= div + 1'b1;

    logic cpu_clk;
    assign cpu_clk = div[DIV_BITS-1];

    // DE10-Lite buttons read 0 when pressed, so invert them
    logic rst, trigger;

    // power-on reset: hold the CPU in reset for 15 cycles after programming
    logic [3:0] por_cnt = '0;
    always_ff @(posedge cpu_clk)
        if (por_cnt != 4'hF)
            por_cnt <= por_cnt + 1'b1;

    assign rst = ~KEY[0] | (por_cnt != 4'hF);   // replaces: assign rst = ~KEY[0];

    // cpu
    logic [31:0] a0;

    top #(.BTB_BITS(4), .PROG_FILE("program.hex")) cpu (           // 16-entry BTB on the FPGA (simulation uses 256)
        .clk        (cpu_clk),
        .rst        (rst),
        .trigger    (),                 // trigger is not used (auto-trigger, by design)
        .MispredictE(),                 // debug output, not used on the board
        .a0         (a0)
    );



    // 7 segment display output
    logic [3:0] bcd0, bcd1, bcd2, bcd3, bcd4;

    // convert a0 to bcd
    bin2bcd_16 convert_bcd(
        .x(a0[15:0]), // take bottom 16 bits of a0 reg output
        .BCD0(bcd0),
        .BCD1(bcd1),
        .BCD2(bcd2),
        .BCD3(bcd3),
        .BCD4(bcd4)
    );

    

    // display bcd on 7 segment display
    hex7seg seg0(
        .digit(bcd0),
        .seg(HEX0)
    );

    hex7seg seg1(
        .digit(bcd1),
        .seg(HEX1)
    );

    hex7seg seg2(
        .digit(bcd2),
        .seg(HEX2)
    );

    hex7seg seg3(
    .digit(bcd3),
    .seg(HEX3)
    );

    hex7seg seg4(
    .digit(bcd4),
    .seg(HEX4)
    );

    // only take lowest 16-bits, turn off hex5
    assign HEX5 = 8'hFF;

    // led output
    assign LEDR = a0[9:0];


   
endmodule
