// yosys cannot parse fx68k's unpacked structs; lint against a black box
(* blackbox *) module fx68k(input clk, input HALTn, input extReset, input pwrUp, input enPhi1, input enPhi2,
	output eRWn, output ASn, output LDSn, output UDSn, output E, output VMAn,
	output FC0, output FC1, output FC2, output BGn, output oRESETn, output oHALTEDn,
	input DTACKn, input VPAn, input BERRn, input BRn, input BGACKn, input IPL0n, input IPL1n, input IPL2n,
	input [15:0] iEdb, output [15:0] oEdb, output [23:1] eab);
endmodule
