// AmigaNext small I/O blocks for the Spectrum Next board.
//
// GPL-3.0

// First-order sigma-delta DAC for the Next's analogue audio outputs.
module sigma_delta
(
	input         clk,
	input  [15:0] din,      // signed
	output reg    dout
);
reg [16:0] acc = 0;
always @(posedge clk) begin
	acc  <= {1'b0, acc[15:0]} + {1'b0, ~din[15], din[14:0]};
	dout <= acc[16];
end
endmodule


// Next joystick ports.  Both 9-pin ports share one set of input pins; the
// FPGA selects the port with joysel.  Pins are active low (Atari wiring):
// 1 up, 2 down, 3 left, 4 right, 6 fire 1, 9 fire 2.
// Output format matches Minimig's _joy inputs once inverted:
// joy = {fire2, fire1, up, down, left, right}, active high.
module next_joystick
(
	input            clk,
	input            p1, p2, p3, p4, p6, p9,
	output reg       sel = 0,
	output reg [5:0] joy_l = 0,
	output reg [5:0] joy_r = 0
);
reg [4:0] cnt = 0;
always @(posedge clk) begin
	cnt <= cnt + 5'd1;
	if (cnt == 5'd15) begin
		// sample half way through each select period
		if (sel) joy_r <= ~{p9, p6, p1, p2, p3, p4};
		else     joy_l <= ~{p9, p6, p1, p2, p3, p4};
	end
	if (cnt == 5'd31) sel <= ~sel;
end
endmodule


// Next membrane keyboard scanner.  8 rows driven low one at a time,
// 7 columns read back (active low).  The 5 standard Spectrum columns plus
// the 2 extra Next columns for the extended keys.  Result is a 56-bit
// matrix, 1 = pressed, bit (row*7 + col).
module next_keyb
(
	input             clk,         // clk_sys
	output reg  [7:0] row_n = 8'hFE,
	input       [6:0] col_n,
	output reg [55:0] matrix = 0
);
reg [13:0] div = 0;          // ~0.58 ms per row
reg  [2:0] row = 0;
reg [55:0] work = 0;
always @(posedge clk) begin
	div <= div + 14'd1;
	if (&div) begin
		work[row*7 +: 7] <= ~col_n;
		if (row == 3'd7) matrix <= {~col_n, work[48:0]};
		row   <= row + 3'd1;
		row_n <= ~(8'd1 << (row + 3'd1));
	end
end
endmodule


// PS/2 receiver: delivers raw scan code bytes.
module ps2_rx
(
	input            clk,
	input            ps2_clk,
	input            ps2_dat,
	output reg [7:0] data = 0,
	output reg       strobe = 0
);
reg [2:0] cs = 3'b111;
reg [1:0] ds = 2'b11;
reg [10:0] sr = 0;
reg [3:0] n = 0;
reg [15:0] timeout = 0;
always @(posedge clk) begin
	cs <= {cs[1:0], ps2_clk};
	ds <= {ds[0], ps2_dat};
	strobe <= 0;
	if (cs[2:1] == 2'b10) begin           // falling edge of ps2 clock
		timeout <= 0;
		sr <= {ds[1], sr[10:1]};
		if (n == 4'd10) begin
			// 11th bit: start = sr[1], data = sr[9:2], parity = sr[10], stop = this bit
			n      <= 0;
			data   <= sr[9:2];
			strobe <= ~sr[1] & ds[1] & (^{sr[10], sr[9:2]});   // odd parity
		end
		else n <= n + 4'd1;
	end
	else if (~&timeout) timeout <= timeout + 16'd1;
	else n <= 0;                            // resync after ~2 ms idle
end
endmodule
