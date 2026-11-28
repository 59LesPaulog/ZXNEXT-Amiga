// AmigaNext Verilator testbench top: the core plus a 1M x 16 async SRAM.
// Clocks, the SD card, UART and video capture live in main.cpp.

module tb
(
	input         clk_sys,
	input         clk_114,
	input         reset,

	output        sd_cs_n,
	output        sd_sclk,
	output        sd_mosi,
	input         sd_miso,

	output        uart_tx,

	output [23:0] osd_rgb,
	output        osd_de,
	output        osd_hs,
	output        osd_vs,

	input  [19:0] peek_addr,
	output [15:0] peek_data
);

wire [19:0] sram_a;
wire [15:0] sram_dout, sram_din;
wire        sram_dout_en, sram_ce_n, sram_oe_n, sram_we_n, sram_ub_n, sram_lb_n;

reg [15:0] mem [0:1048575] /*verilator public*/;

assign sram_din  = (~sram_ce_n & ~sram_oe_n) ? mem[sram_a] : 16'hFFFF;
assign peek_data = mem[peek_addr];

// write on the rising edge of WE (data and address are held past it)
reg we_d = 1;
always @(posedge clk_114) begin
	we_d <= sram_we_n;
	if (~we_d & sram_we_n & ~sram_ce_n & sram_dout_en) begin
		if (~sram_ub_n) mem[sram_a][15:8] <= sram_dout[15:8];
		if (~sram_lb_n) mem[sram_a][ 7:0] <= sram_dout[ 7:0];
	end
end

amiganext_core core
(
	.clk_sys     (clk_sys),
	.clk_114     (clk_114),
	.reset       (reset),
	.sram_a      (sram_a),
	.sram_dout   (sram_dout),
	.sram_dout_en(sram_dout_en),
	.sram_din    (sram_din),
	.sram_ce_n   (sram_ce_n),
	.sram_oe_n   (sram_oe_n),
	.sram_we_n   (sram_we_n),
	.sram_ub_n   (sram_ub_n),
	.sram_lb_n   (sram_lb_n),
	.sd_cs_n     (sd_cs_n),
	.sd_sclk     (sd_sclk),
	.sd_mosi     (sd_mosi),
	.sd_miso     (sd_miso),
	.ps2_clk_in  (2'b11),
	.ps2_dat_in  (2'b11),
	.ps2_clk_low (),
	.ps2_dat_low (),
	.keyb_row_n  (),
	.keyb_col_n  (7'h7F),
	.joy_pins    (6'h3F),
	.joy_sel     (),
	.buttons_n   (3'b111),
	.uart_tx     (uart_tx),
	.osd_rgb     (osd_rgb),
	.osd_de      (osd_de),
	.osd_hs      (osd_hs),
	.osd_vs      (osd_vs),
	.vga_r       (),
	.vga_g       (),
	.vga_b       (),
	.vga_hs      (),
	.vga_vs      (),
	.audio_l     (),
	.audio_r     (),
	.misc        ()
);

endmodule
