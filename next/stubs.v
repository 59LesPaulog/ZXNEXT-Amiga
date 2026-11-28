// AmigaNext: Toccata sound card left out (no room, no Zorro use on an A500).
// The board is never enabled (toccata_ena = 0), so it only needs to return
// idle values.
//
// GPL-3.0

module toccata #(
	parameter CLK_FREQUENCY = 28359380
)(
	input         clk,
	input         rst,
	input         hsync,
	input  [15:0] data_in,
	output [15:0] data_out,
	input  [15:1] addr,
	input         rd,
	input         hwr,
	input         lwr,
	input         sel,
	output        toc_int,
	output [15:0] out_left,
	output [15:0] out_right
);
assign data_out  = 16'd0;
assign toc_int   = 1'b0;
assign out_left  = 16'd0;
assign out_right = 16'd0;
endmodule
