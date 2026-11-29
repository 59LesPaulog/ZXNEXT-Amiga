// AmigaNext Verilator testbench top: the core plus a 2M x 16 async SRAM (KS3).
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

	input  [20:0] peek_addr,
	output [15:0] peek_data,
	output reg [31:0] chk48_cnt = 0,   // AGA 4-word chip reads checked
	output reg [31:0] chk48_err = 0,   // ... and mismatches

	// HDMI: test audio from C++ when aud_test = 1, TMDS words out
	input         aud_test,
	input  [15:0] aud_l_in,
	input  [15:0] aud_r_in,
	output        pcm_ce,
	output  [9:0] tmds0,
	output  [9:0] tmds1,
	output  [9:0] tmds2
);

wire [20:0] sram_a;
wire [15:0] sram_dout, sram_din;
wire        sram_dout_en, sram_ce_n, sram_oe_n, sram_we_n, sram_ub_n, sram_lb_n;

reg [15:0] mem [0:2097151] /*verilator public*/;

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

// check the 4-word chip reads (chip48) against the SRAM contents
reg [20:0] b48;
reg        rd48 = 0;
always @(posedge clk_114) begin
	if (core.sram.state == 4'd1) begin rd48 <= core.sram.chip_rd; b48 <= sram_a; end
	if (core.sram.state == 4'd14 && rd48) begin
		chk48_cnt <= chk48_cnt + 1;
		if (core.sram.w0 != mem[b48] ||
		    core.sram.w1 != mem[{b48[20:2], b48[1:0] + 2'd1}] ||
		    core.sram.w2 != mem[{b48[20:2], b48[1:0] + 2'd2}] ||
		    core.sram.w3 != mem[{b48[20:2], b48[1:0] + 2'd3}])
			chk48_err <= chk48_err + 1;
	end
end

`ifdef TB_CPUTRACE
reg as_d = 1, rst_d = 0, win = 0; integer ntr = 0, nwin = 0;
always @(posedge clk_sys) begin
	as_d <= core.cpu_as_n;
	if (as_d & ~core.cpu_as_n && ntr < 40) begin
		ntr <= ntr + 1;
		$display("[cpu] %06X %s", {core.cpu_addr, 1'b0}, core.cpu_rw ? "rd" : "wr");
	end
	if (~as_d & core.cpu_as_n && ntr < 40) $display("[cpu]   data in %04X out %04X", core.chip_dout, core.cpu_dout);
	if (~as_d & core.cpu_as_n && ({core.cpu_addr,1'b0} >= 24'h0201F0 && {core.cpu_addr,1'b0} < 24'h020200 || {core.cpu_addr,1'b0} < 24'h020008 && {core.cpu_addr,1'b0} >= 24'h020000 || {core.cpu_addr[23:8],8'h00} == 24'hDA2000))
		$display("[cpu] %06X %s in %04X out %04X tg %04X d1 %08X", {core.cpu_addr, 1'b0}, core.cpu_rw ? "rd" : "wr", core.chip_dout, core.cpu_dout
`ifdef AMIGA_AGA
		, core.cpu.chipdout_i, core.cpu.cpu.regfile[1]
`else
		, 16'd0, 32'd0
`endif
		);
`ifdef AMIGA_AGA
	if (core.cpu.cpu.regfile[1] == 32'd3 && {core.cpu_addr,1'b0} == 24'hDA2000) win <= 1;
	if (win && nwin < 60) begin
		if (~as_d & core.cpu_as_n) begin nwin <= nwin + 1; $display("[win] chip %06X rw %d d1 %08X ipl %d", {core.cpu_addr,1'b0}, core.cpu_rw, core.cpu.cpu.regfile[1], core.chip_ipl_n); end
		if (core.cpu.ramready) begin nwin <= nwin + 1; $display("[win] ram  %06X we %d data %04X d1 %08X", {core.cpu.ram_addr,1'b0}, core.cpu.ram_we, core.cpu.ramdat, core.cpu.cpu.regfile[1]); end
	end
`endif
	rst_d <= core.cpu_rst_n;
	if (rst_d != core.cpu_rst_n) $display("[cpu] reset_n -> %d (as %d)", core.cpu_rst_n, core.cpu_as_n);
end
`endif

`ifdef TB_PCSAMPLE
reg [21:0] pcs = 0;
always @(posedge clk_sys) begin
	pcs <= pcs + 1;
	if (pcs == 0) $display("[pc] %06X as %d rw %d ipl %d intena %04X intreq %04X", {core.cpu_addr,1'b0}, core.cpu_as_n, core.cpu_rw, core.chip_ipl_n,
		core.minimig.PAULA1.pi1.intena, core.minimig.PAULA1.pi1.intreq);
end
`endif

`ifdef TB_BPL
reg [21:0] bs = 0; integer nbpl = 0, nwr = 0;
always @(posedge clk_sys) begin
	bs <= bs + 1;
	if (core.minimig.AGNUS1.dma_bpl) nbpl <= nbpl + 1;
	if (core.minimig.DENISE1.reg_address_in[8:1] == 8'h88 && core.minimig.DENISE1.clk7_en) begin
		nwr <= nwr + 1;
		if (nwr >= 10000 && nwr < 10016) $display("[bpl] BPL1DAT %04X ramdata_in %04X last rd addr %06X rd %d st %0d oe_n %d addr %06X",
			core.minimig.DENISE1.data_in, core.ramdata_in, {b48,1'b0}, rd48, core.sram.state, core._ram_oe, {core.ram_address,1'b0});
	end
	if (bs == 0) begin
		$display("[bpl] dmacon %04X agnus.bplcon0 %02X bpl dma cycles %0d  denise.bplcon0 %04X l_bpu %0d  bpl1dat writes %0d  mem[20000] %04X",
			core.minimig.AGNUS1.dmacon, core.minimig.AGNUS1.bpd1.bplcon0, nbpl,
			core.minimig.DENISE1.bplcon0, core.minimig.DENISE1.l_bpu, nwr, mem[21'h10000]);
		nbpl <= 0; nwr <= 0;
		$display("[cop] lc1 %06X state %0d ir1 %04X ir2 %04X addr %06X bpl1pt %06X", {core.minimig.AGNUS1.cp1.cop1lch, core.minimig.AGNUS1.cp1.cop1lcl, 1'b0},
			core.minimig.AGNUS1.cp1.copper_state, {core.minimig.AGNUS1.cp1.ir1,1'b0}, core.minimig.AGNUS1.cp1.ir2, {core.minimig.AGNUS1.cp1.address_out,1'b0},
			{core.minimig.AGNUS1.bpd1.bplpth[0], core.minimig.AGNUS1.bpd1.bplptl[0], 1'b0});
	end
end
`endif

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
	.pcm_l       (pcm_l),
	.pcm_r       (pcm_r),
	.pcm_ce      (pcm_ce),
	.misc        (misc)
);

wire [15:0] pcm_l, pcm_r;
wire  [7:0] misc;

hdmi_tx #(.VIDEO_RATE(28.375E6), .AUDIO_RATE(48000)) hdmi
(
	.clk     (clk_sys),
	.reset   (reset),
	.rgb     (osd_rgb),
	.de      (osd_de),
	.hs      (osd_hs),
	.vs      (osd_vs),
	.audio_ce(pcm_ce),
	.audio_l (aud_test ? aud_l_in : pcm_l),
	.audio_r (aud_test ? aud_r_in : pcm_r),
	.dvi_mode(misc[2]),
	.tmds0   (tmds0),
	.tmds1   (tmds1),
	.tmds2   (tmds2)
);

endmodule
