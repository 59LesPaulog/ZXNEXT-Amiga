// AmigaNext SRAM controller for the Next's 1M x 16 asynchronous SRAM (2 MB).
//
// Replaces MiSTer's SDRAM controller for the Minimig chip bus.  It runs at
// clk_114 (4 x clk_sys) with the same 16-state frame per 7 MHz bus cycle,
// restarted on every rising edge of c1, and returns read data at state 9,
// exactly when sdram_ctrl.v does, so the chipset sees identical timing.
//
// Memory map (Minimig 23-bit word bus address -> 2 MB SRAM):
//   chip  RAM  $000000-$0FFFFF (1 MB)    -> SRAM $000000-$0FFFFF
//   slow  RAM  $C00000-$C7FFFF (512 KB)  -> SRAM $100000-$17FFFF
//   Kickstart  $F80000-$FFFFFF (512 KB)  -> SRAM $180000-$1FFFFF
// The bank mapper places slow RAM at bus $4xxxxx and Kickstart at $7xxxxx.
// Configure the core for at most 1 MB chip + 0.5 MB slow (firmware does).
//
// GPL-3.0

module sram_ctrl
(
	input             clk,        // clk_114
	input             c1,         // from clk_sys domain (aligned, registered)

	// Minimig chip bus (clk_sys domain, stable for a whole 7 MHz cycle)
	input      [22:1] chip_addr,
	input             chip_u_n,   // upper byte select, active low
	input             chip_l_n,   // lower byte select, active low
	input             chip_we_n,  // write, active low
	input             chip_oe_n,  // read,  active low
	input      [15:0] chip_wdata,
	output reg [15:0] chip_rdata,

	// SRAM pins
	output reg [19:0] sram_a,
	output     [15:0] sram_dout,
	output            sram_dout_en,
	input      [15:0] sram_din,
	output reg        sram_ce_n,
	output reg        sram_oe_n,
	output reg        sram_we_n,
	output reg        sram_ub_n,
	output reg        sram_lb_n
);

// bus address -> SRAM word address
function [19:0] map_addr(input [22:1] a);
	case (a[22:19])
		4'b0000, 4'b0001: map_addr = {1'b0, a[19:1]};        // chip RAM 0-1 MB
		4'b1000:          map_addr = {2'b10, a[18:1]};       // slow RAM
		4'b1111:          map_addr = {2'b11, a[18:1]};       // Kickstart
		default:          map_addr = {1'b0, a[19:1]};        // alias into chip
	endcase
endfunction

reg  [3:0] state = 0;
reg        c1_d  = 0;
reg        drive = 0;
reg [15:0] wdata;
(* IOB = "TRUE" *) reg [15:0] rdata_iob;

assign sram_dout    = wdata;
assign sram_dout_en = drive;

initial begin
	sram_ce_n = 1; sram_oe_n = 1; sram_we_n = 1; sram_ub_n = 1; sram_lb_n = 1;
end

always @(posedge clk) begin
	c1_d <= c1;
	state <= (~c1_d & c1) ? 4'd0 : state + 4'd1;

	rdata_iob <= sram_din;

	case (state)
		0: begin
			// latch the request, put the address on the pins
			sram_a    <= map_addr(chip_addr);
			wdata     <= chip_wdata;
			sram_ub_n <= chip_u_n;
			sram_lb_n <= chip_l_n;
			if (~chip_oe_n) begin
				sram_ce_n <= 0;
				sram_oe_n <= 0;
			end
			else if (~chip_we_n) begin
				sram_ce_n <= 0;
				drive     <= 1;
			end
		end
		1: if (drive) sram_we_n <= 0;                       // address settled
		5: begin
			sram_we_n <= 1;                                   // 35 ns write pulse
			if (~sram_oe_n) chip_rdata <= rdata_iob;          // ~44 ns access
		end
		6: begin
			sram_oe_n <= 1;
			sram_ce_n <= 1;
			sram_ub_n <= 1;
			sram_lb_n <= 1;
		end
		7: drive <= 0;                                       // data held past WE
	endcase
end

endmodule
