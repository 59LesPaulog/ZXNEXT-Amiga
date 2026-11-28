// AmigaNext DVI output (video only, no HDMI audio) for Artix-7.
// TMDS 8b/10b encoders per the DVI 1.0 spec and 10:1 OSERDESE2 pairs.
//
// GPL-3.0

module tmds_encoder
(
	input            clk,
	input      [7:0] d,
	input      [1:0] c,     // {c1, c0}
	input            de,
	output reg [9:0] q
);

function [3:0] ones8(input [7:0] v);
	ones8 = v[0]+v[1]+v[2]+v[3]+v[4]+v[5]+v[6]+v[7];
endfunction

wire [3:0] n1d = ones8(d);
wire       use_xnor = (n1d > 4) || (n1d == 4 && d[0] == 0);

wire [8:0] qm;
assign qm[0] = d[0];
genvar i;
generate for (i = 1; i < 8; i = i + 1) begin : g
	assign qm[i] = use_xnor ? ~(qm[i-1] ^ d[i]) : (qm[i-1] ^ d[i]);
end endgenerate
assign qm[8] = ~use_xnor;

wire [3:0] n1 = ones8(qm[7:0]);
wire [3:0] n0 = 4'd8 - n1;

reg signed [4:0] cnt = 0;

always @(posedge clk) begin
	if (!de) begin
		cnt <= 0;
		case (c)
			2'b00: q <= 10'b1101010100;
			2'b01: q <= 10'b0010101011;
			2'b10: q <= 10'b0101010100;
			2'b11: q <= 10'b1010101011;
		endcase
	end
	else if (cnt == 0 || n1 == n0) begin
		q   <= {~qm[8], qm[8], qm[8] ? qm[7:0] : ~qm[7:0]};
		cnt <= qm[8] ? cnt + ($signed({1'b0,n1}) - $signed({1'b0,n0}))
		             : cnt + ($signed({1'b0,n0}) - $signed({1'b0,n1}));
	end
	else if ((cnt > 0 && n1 > n0) || (cnt < 0 && n0 > n1)) begin
		q   <= {1'b1, qm[8], ~qm[7:0]};
		cnt <= cnt + $signed({3'b0, qm[8], 1'b0}) + ($signed({1'b0,n0}) - $signed({1'b0,n1}));
	end
	else begin
		q   <= {1'b0, qm[8], qm[7:0]};
		cnt <= cnt - $signed({3'b0, ~qm[8], 1'b0}) + ($signed({1'b0,n1}) - $signed({1'b0,n0}));
	end
end

endmodule


module tmds_serializer
(
	input        clk,       // pixel clock
	input        clk5x,     // 5 x pixel clock (DDR -> 10 bits per pixel)
	input        rst,
	input  [9:0] d,
	output       out_p,
	output       out_n
);

wire s1, s2, oq;

OSERDESE2 #(
	.DATA_RATE_OQ("DDR"), .DATA_RATE_TQ("SDR"), .DATA_WIDTH(10),
	.SERDES_MODE("MASTER"), .TRISTATE_WIDTH(1)
) master (
	.OQ(oq), .OFB(), .TQ(), .TFB(), .SHIFTOUT1(), .SHIFTOUT2(), .TBYTEOUT(),
	.CLK(clk5x), .CLKDIV(clk),
	.D1(d[0]), .D2(d[1]), .D3(d[2]), .D4(d[3]), .D5(d[4]), .D6(d[5]), .D7(d[6]), .D8(d[7]),
	.TCE(1'b0), .OCE(1'b1), .TBYTEIN(1'b0), .RST(rst),
	.SHIFTIN1(s1), .SHIFTIN2(s2),
	.T1(1'b0), .T2(1'b0), .T3(1'b0), .T4(1'b0)
);

OSERDESE2 #(
	.DATA_RATE_OQ("DDR"), .DATA_RATE_TQ("SDR"), .DATA_WIDTH(10),
	.SERDES_MODE("SLAVE"), .TRISTATE_WIDTH(1)
) slave (
	.OQ(), .OFB(), .TQ(), .TFB(), .SHIFTOUT1(s1), .SHIFTOUT2(s2), .TBYTEOUT(),
	.CLK(clk5x), .CLKDIV(clk),
	.D1(1'b0), .D2(1'b0), .D3(d[8]), .D4(d[9]), .D5(1'b0), .D6(1'b0), .D7(1'b0), .D8(1'b0),
	.TCE(1'b0), .OCE(1'b1), .TBYTEIN(1'b0), .RST(rst),
	.SHIFTIN1(1'b0), .SHIFTIN2(1'b0),
	.T1(1'b0), .T2(1'b0), .T3(1'b0), .T4(1'b0)
);

OBUFDS #(.IOSTANDARD("TMDS_33")) obuf (.I(oq), .O(out_p), .OB(out_n));

endmodule


module dvi_out
(
	input        clk,       // pixel clock (clk_sys)
	input        clk5x,     // clk_tmds
	input        rst,
	input  [7:0] r,
	input  [7:0] g,
	input  [7:0] b,
	input        de,
	input        hs,        // active high
	input        vs,        // active high
	output [3:0] tmds_p,    // [3] = clock
	output [3:0] tmds_n
);

wire [9:0] tr, tg, tb;

tmds_encoder enc_b (.clk(clk), .d(b), .c({vs, hs}), .de(de), .q(tb));
tmds_encoder enc_g (.clk(clk), .d(g), .c(2'b00),    .de(de), .q(tg));
tmds_encoder enc_r (.clk(clk), .d(r), .c(2'b00),    .de(de), .q(tr));

// reset the serialisers synchronously to the pixel clock
reg [3:0] rst_sr = 4'hF;
always @(posedge clk) rst_sr <= {rst_sr[2:0], rst};

tmds_serializer ser0 (.clk(clk), .clk5x(clk5x), .rst(rst_sr[3]), .d(tb),            .out_p(tmds_p[0]), .out_n(tmds_n[0]));
tmds_serializer ser1 (.clk(clk), .clk5x(clk5x), .rst(rst_sr[3]), .d(tg),            .out_p(tmds_p[1]), .out_n(tmds_n[1]));
tmds_serializer ser2 (.clk(clk), .clk5x(clk5x), .rst(rst_sr[3]), .d(tr),            .out_p(tmds_p[2]), .out_n(tmds_n[2]));
tmds_serializer serc (.clk(clk), .clk5x(clk5x), .rst(rst_sr[3]), .d(10'b0000011111), .out_p(tmds_p[3]), .out_n(tmds_n[3]));

endmodule
