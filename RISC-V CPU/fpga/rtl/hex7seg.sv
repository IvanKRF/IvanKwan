//  4-bit value -> 7-segment pattern for the DE10-Lite displays
//   segments are active LOW (0 = on), decimal point always off
//   bit order: {dp, g, f, e, d, c, b, a}

module hex7seg (
    input  logic [3:0] digit,   // value to show, 0-F
    output logic [7:0] seg      // segment pattern for one HEXn display
);

    always_comb
        case (digit)
            4'h0: seg = 8'b1100_0000;
            4'h1: seg = 8'b1111_1001;
            4'h2: seg = 8'b1010_0100;
            4'h3: seg = 8'b1011_0000;
            4'h4: seg = 8'b1001_1001;
            4'h5: seg = 8'b1001_0010;
            4'h6: seg = 8'b1000_0010;
            4'h7: seg = 8'b1111_1000;
            4'h8: seg = 8'b1000_0000;
            4'h9: seg = 8'b1001_0000;
            4'hA: seg = 8'b1000_1000;
            4'hB: seg = 8'b1000_0011;
            4'hC: seg = 8'b1100_0110;
            4'hD: seg = 8'b1010_0001;
            4'hE: seg = 8'b1000_0110;
            default: seg = 8'b1000_1110;    // F
        endcase

endmodule
