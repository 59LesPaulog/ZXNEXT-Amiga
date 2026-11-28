// AmigaNext - Amiga 500 (Minimig, from MiSTer) for the ZX Spectrum Next
// Top level for the Issue 4 board family (KS2 XC7A15T / KS3 XC7A35T, CSG324).
//
//   68000 (fx68k) at 7.09 MHz, OCS/ECS chipset
//   1 MB chip RAM + 512 KB slow RAM + 512 KB Kickstart in the 2 MB SRAM
//   floppy DF0/DF1 from .adf files on the SD card
//   HDMI with 48 kHz audio (31 kHz video), VGA, analogue audio
//   PS/2 keyboard and mouse, Next membrane keyboard, two joysticks
//
// GPL-3.0

module amiganext_top
(
	input         clock_50_i,

	// SRAM
	output [19:0] ram_addr_o,
	inout  [15:0] ram_data_io,
	output        ram_cs_n_o,
	output        ram_oe_n_o,
	output        ram_we_n_o,
	output        ram_ub_n_o,
	output        ram_lb_n_o,

	// SD card
	output        sd_cs0_n_o,
	output        sd_cs1_n_o,
	output        sd_sclk_o,
	output        sd_mosi_o,
	input         sd_miso_i,

	// PS/2
	inout         ps2_clk_io,
	inout         ps2_data_io,
	inout         ps2_pin2_io,      // second channel (mouse) data
	inout         ps2_pin6_io,      // second channel (mouse) clock

	// membrane keyboard
	output  [7:0] keyb_row_o,
	input   [6:0] keyb_col_i,

	// buttons
	input         btn_reset_n_i,
	input         btn_divmmc_n_i,
	input         btn_multiface_n_i,

	// joysticks
	input         joyp1_i,
	input         joyp2_i,
	input         joyp3_i,
	input         joyp4_i,
	input         joyp6_i,
	input         joyp9_i,
	output        joyp7_o,
	output        joysel_o,

	// video
	output  [2:0] rgb_r_o,
	output  [2:0] rgb_g_o,
	output  [2:0] rgb_b_o,
	output        hsync_o,
	output        vsync_o,
	output  [3:0] hdmi_p_o,
	output  [3:0] hdmi_n_o,

	// audio
	output        audioext_l_o,
	output        audioext_r_o,
	output        audioint_o,

	// unused board signals held in a safe state
	output        esp_tx_o,
	output        esp_cts_n_o,
	output        bus_int_n_o,
	output        flash_cs_n_o
);

assign sd_cs1_n_o   = 1'b1;
assign audioint_o   = 1'b0;
assign esp_tx_o     = 1'b1;
assign esp_cts_n_o  = 1'b1;
assign bus_int_n_o  = 1'b1;
assign flash_cs_n_o = 1'b1;

// ------------------------------------------------------------------ clocks
wire clk_sys, clk_114, clk_tmds, locked;

clocks clocks
(
	.clk_50  (clock_50_i),
	.clk_sys (clk_sys),
	.clk_114 (clk_114),
	.clk_tmds(clk_tmds),
	.locked  (locked)
);

reg [7:0] por = 8'hFF;
always @(posedge clk_sys) por <= locked ? {por[6:0], 1'b0} : 8'hFF;
wire reset = por[7];

// ------------------------------------------------------------------ core
wire [15:0] sram_dout;
wire        sram_dout_en;
wire  [1:0] ps2_clk_low, ps2_dat_low;
wire [23:0] osd_rgb;
wire        osd_de, osd_hs, osd_vs;
wire  [7:0] misc;
wire [15:0] pcm_l, pcm_r;
wire        pcm_ce;

assign ram_data_io = sram_dout_en ? sram_dout : 16'hZZZZ;
assign ps2_clk_io  = ps2_clk_low[0] ? 1'b0 : 1'bz;
assign ps2_data_io = ps2_dat_low[0] ? 1'b0 : 1'bz;
assign ps2_pin6_io = ps2_clk_low[1] ? 1'b0 : 1'bz;
assign ps2_pin2_io = ps2_dat_low[1] ? 1'b0 : 1'bz;

amiganext_core core
(
	.clk_sys     (clk_sys),
	.clk_114     (clk_114),
	.reset       (reset),
	.sram_a      (ram_addr_o),
	.sram_dout   (sram_dout),
	.sram_dout_en(sram_dout_en),
	.sram_din    (ram_data_io),
	.sram_ce_n   (ram_cs_n_o),
	.sram_oe_n   (ram_oe_n_o),
	.sram_we_n   (ram_we_n_o),
	.sram_ub_n   (ram_ub_n_o),
	.sram_lb_n   (ram_lb_n_o),
	.sd_cs_n     (sd_cs0_n_o),
	.sd_sclk     (sd_sclk_o),
	.sd_mosi     (sd_mosi_o),
	.sd_miso     (sd_miso_i),
	.ps2_clk_in  ({ps2_pin6_io, ps2_clk_io}),
	.ps2_dat_in  ({ps2_pin2_io, ps2_data_io}),
	.ps2_clk_low (ps2_clk_low),
	.ps2_dat_low (ps2_dat_low),
	.keyb_row_n  (keyb_row_o),
	.keyb_col_n  (keyb_col_i),
	.joy_pins    ({joyp9_i, joyp6_i, joyp4_i, joyp3_i, joyp2_i, joyp1_i}),
	.joy_sel     (joysel_o),
	.buttons_n   ({btn_reset_n_i, btn_multiface_n_i, btn_divmmc_n_i}),
	.uart_tx     (joyp7_o),
	.osd_rgb     (osd_rgb),
	.osd_de      (osd_de),
	.osd_hs      (osd_hs),
	.osd_vs      (osd_vs),
	.vga_r       (rgb_r_o),
	.vga_g       (rgb_g_o),
	.vga_b       (rgb_b_o),
	.vga_hs      (hsync_o),
	.vga_vs      (vsync_o),
	.audio_l     (audioext_l_o),
	.audio_r     (audioext_r_o),
	.pcm_l       (pcm_l),
	.pcm_r       (pcm_r),
	.pcm_ce      (pcm_ce),
	.misc        (misc)
);

// ------------------------------------------------------------------ HDMI (video + audio)
hdmi_out hdmi
(
	.clk     (clk_sys),
	.clk5x   (clk_tmds),
	.rst     (reset),
	.r       (osd_rgb[23:16]),
	.g       (osd_rgb[15:8]),
	.b       (osd_rgb[7:0]),
	.de      (osd_de),
	.hs      (osd_hs),
	.vs      (osd_vs),
	.audio_ce(pcm_ce),
	.audio_l (pcm_l),
	.audio_r (pcm_r),
	.dvi_mode(misc[2]),
	.tmds_p  (hdmi_p_o),
	.tmds_n  (hdmi_n_o)
);

// ------------------------------------------------------------------ reboot to the Next core
// Firmware sets misc[7] (long press of the Next reset button); ICAPE2 IPROG
// reloads the FPGA from flash address 0, the Next's boot core.
reg  [3:0] ip_step = 0;
reg [31:0] icap_d;
reg        icap_cs_n = 1;

always @(posedge clk_sys) begin
	icap_cs_n <= 1;
	if (misc[7] && ip_step != 4'd9) begin
		ip_step   <= ip_step + 4'd1;
		icap_cs_n <= (ip_step > 4'd7);
		case (ip_step)
			0: icap_d <= 32'hFFFFFFFF;   // dummy
			1: icap_d <= 32'hAA995566;   // sync
			2: icap_d <= 32'h20000000;   // nop
			3: icap_d <= 32'h30020001;   // write WBSTAR
			4: icap_d <= 32'h00000000;   // address 0
			5: icap_d <= 32'h30008001;   // write CMD
			6: icap_d <= 32'h0000000F;   // IPROG
			7: icap_d <= 32'h20000000;   // nop
			default: ;
		endcase
	end
end

// ICAPE2 expects each byte bit-reversed
function [31:0] bitswap(input [31:0] v);
	integer i;
	for (i = 0; i < 8; i = i + 1) begin
		bitswap[ 0+i] = v[ 7-i];
		bitswap[ 8+i] = v[15-i];
		bitswap[16+i] = v[23-i];
		bitswap[24+i] = v[31-i];
	end
endfunction

ICAPE2 #(.ICAP_WIDTH("X32")) icap
(
	.CLK  (clk_sys),
	.CSIB (icap_cs_n),
	.RDWRB(1'b0),
	.I    (bitswap(icap_d)),
	.O    ()
);

endmodule
