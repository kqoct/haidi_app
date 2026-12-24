//*************************************************************************
// Sensor: HM1091(T2) -->1296x736 -> Binning (648x368)
// I2C ID: 0x24(7bits),0x48(WriteCMD)- 8bits
// Resolution: 648x368
// AVDD=2.8V , IOVDD=1.8V 
// Flicker:
// Frequency: MIPI 1 lane ,MCLK=24Mhz , MIPI CLK=180Mhz@30fps
// Description: MIPI TX : Contious mode (no gating)
//   This chip is MIPI-only.
// 
// Note:
// VTS :Frame length(0x0340,0x0341) = (0x02,0xEE)= 750
// HTS :Line length(0x0342,0x0343) =(0x06,0x50)=1616
// command update :
//{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
//{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
//{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
//{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
//
//*************************************************************************
		{HX_CIS_I2C_Action_W, 0x0103, 0x00},
		{HX_CIS_I2C_Action_W, 0x030A, 0x05},
		{HX_CIS_I2C_Action_W, 0x030D, 0x0C},
		{HX_CIS_I2C_Action_W, 0x030F, 0x5A},
		{HX_CIS_I2C_Action_W, 0x0307, 0x00},
		{HX_CIS_I2C_Action_W, 0x0309, 0x01},
		{HX_CIS_I2C_Action_W, 0x0387, 0x01},
		{HX_CIS_I2C_Action_W, 0x0100, 0x02},
		{HX_CIS_I2C_Action_W, 0x4265, 0x02},
		{HX_CIS_I2C_Action_W, 0x4001, 0x00},
		{HX_CIS_I2C_Action_W, 0x4002, 0x2B},
		{HX_CIS_I2C_Action_W, 0x0101, 0x00},
		{HX_CIS_I2C_Action_W, 0x4024, 0x40},
// ---------------------------------------------------------
// Resolution : BIN2x2 648x368, dark row 6
// ---------------------------------------------------------
		{HX_CIS_I2C_Action_W, 0x0340, 0x00}, // Frame length & row time (184+6+2=192)
		{HX_CIS_I2C_Action_W, 0x0341, 0xC0}, //
		{HX_CIS_I2C_Action_W, 0x0342, 0x06}, // Line length(HB), Total row time (min=?)
		{HX_CIS_I2C_Action_W, 0x0343, 0x50}, // Line length(LB),
		{HX_CIS_I2C_Action_W, 0x0344, 0x00}, // x start h
		{HX_CIS_I2C_Action_W, 0x0345, 0x00}, // x start l
		{HX_CIS_I2C_Action_W, 0x0348, 0x05}, // x end h (1295-2 for Sub/Bin)
		{HX_CIS_I2C_Action_W, 0x0349, 0x0D}, // x end l 
		{HX_CIS_I2C_Action_W, 0x0346, 0x00}, // y start h 
		{HX_CIS_I2C_Action_W, 0x0347, 0x00}, // y start l
		{HX_CIS_I2C_Action_W, 0x034A, 0x02}, // y end h 
		{HX_CIS_I2C_Action_W, 0x034B, 0xDD}, // y end l (735-2=733)
		{HX_CIS_I2C_Action_W, 0x5015, 0xB3}, // [3] output dark row
		{HX_CIS_I2C_Action_W, 0x0350, 0x53}, // [1] digital crop [0] digital_win_en -> was 00; [4]:Digital Gain Enable
		{HX_CIS_I2C_Action_W, 0x034C, 0x02}, // Y_OUTPUT_SIZE_H 648
		{HX_CIS_I2C_Action_W, 0x034D, 0x88}, // Y_OUTPUT_SIZE_L
		{HX_CIS_I2C_Action_W, 0x034E, 0x01}, // Y_OUTPUT_SIZE_H 368
		{HX_CIS_I2C_Action_W, 0x034F, 0x70}, // Y_OUTPUT_SIZE_L
		{HX_CIS_I2C_Action_W, 0x0390, 0x03}, // [0]: Vbin, [1]:Hbin
		{HX_CIS_I2C_Action_W, 0x0383, 0x00}, // x odd increment -> was 01
		{HX_CIS_I2C_Action_W, 0x0387, 0x10}, // y odd increment -> was 01, [4]: Vbin2x2
		{HX_CIS_I2C_Action_W, 0x50DD, 0x01}, // GAIN STRATEGY: 0=SMIA, 1=HII
		{HX_CIS_I2C_Action_W, 0x50CB, 0x21},
		{HX_CIS_I2C_Action_W, 0x5004, 0x40},
		{HX_CIS_I2C_Action_W, 0x5005, 0x28},
		{HX_CIS_I2C_Action_W, 0x5006, 0x40},
		{HX_CIS_I2C_Action_W, 0x5007, 0x28},
		{HX_CIS_I2C_Action_W, 0x5011, 0x00},
		{HX_CIS_I2C_Action_W, 0x501D, 0x4C},
		{HX_CIS_I2C_Action_W, 0x5013, 0x03},
		{HX_CIS_I2C_Action_W, 0x4131, 0x01},
		{HX_CIS_I2C_Action_W, 0x5282, 0xFF},
		{HX_CIS_I2C_Action_W, 0x5283, 0x03},
		{HX_CIS_I2C_Action_W, 0x5010, 0x00},
		{HX_CIS_I2C_Action_W, 0x4132, 0x00},
		{HX_CIS_I2C_Action_W, 0x50D5, 0xE0},
		{HX_CIS_I2C_Action_W, 0x50D7, 0x12},
		{HX_CIS_I2C_Action_W, 0x50BB, 0x14},
		{HX_CIS_I2C_Action_W, 0x50B7, 0x00},
		{HX_CIS_I2C_Action_W, 0x50B8, 0x70},
		{HX_CIS_I2C_Action_W, 0x50B9, 0xFF},
		{HX_CIS_I2C_Action_W, 0x50BA, 0xFF},
		{HX_CIS_I2C_Action_W, 0x50FA, 0x02},
		{HX_CIS_I2C_Action_W, 0x50B4, 0x00},
		{HX_CIS_I2C_Action_W, 0x50A2, 0x0B},
		{HX_CIS_I2C_Action_W, 0x50AC, 0x24},
		{HX_CIS_I2C_Action_W, 0x50AD, 0x07},
		{HX_CIS_I2C_Action_W, 0x50AE, 0x20},
		{HX_CIS_I2C_Action_W, 0x50AF, 0x40},
		{HX_CIS_I2C_Action_W, 0x50AB, 0x07},
		{HX_CIS_I2C_Action_W, 0x50AA, 0x22},
		{HX_CIS_I2C_Action_W, 0x50A6, 0x00},
		{HX_CIS_I2C_Action_W, 0x50A7, 0x00},
		{HX_CIS_I2C_Action_W, 0x5099, 0x11},
		{HX_CIS_I2C_Action_W, 0x509B, 0x03},
		{HX_CIS_I2C_Action_W, 0x50B3, 0x04},
		{HX_CIS_I2C_Action_W, 0x50A0, 0x30},
		{HX_CIS_I2C_Action_W, 0x5098, 0x00},
		{HX_CIS_I2C_Action_W, 0x5209, 0x0C},
		{HX_CIS_I2C_Action_W, 0x5216, 0x02},
		{HX_CIS_I2C_Action_W, 0x521E, 0x01},
		{HX_CIS_I2C_Action_W, 0x50E8, 0x00},
		{HX_CIS_I2C_Action_W, 0x5200, 0x60},
		{HX_CIS_I2C_Action_W, 0x5201, 0x80},
		{HX_CIS_I2C_Action_W, 0x5202, 0x00},
		{HX_CIS_I2C_Action_W, 0x5203, 0x01},
		{HX_CIS_I2C_Action_W, 0x5208, 0x0B},
		{HX_CIS_I2C_Action_W, 0x520C, 0x15},
		{HX_CIS_I2C_Action_W, 0x520D, 0x40},
		{HX_CIS_I2C_Action_W, 0x5215, 0x04},
		{HX_CIS_I2C_Action_W, 0x50EA, 0x74},
		{HX_CIS_I2C_Action_W, 0x5214, 0x28},
		{HX_CIS_I2C_Action_W, 0x5217, 0x01},
		{HX_CIS_I2C_Action_W, 0x5218, 0x07},
		{HX_CIS_I2C_Action_W, 0x0310, 0x00},
		{HX_CIS_I2C_Action_W, 0x4B31, 0x06},
		{HX_CIS_I2C_Action_W, 0x4B3B, 0x02},
		{HX_CIS_I2C_Action_W, 0x4B44, 0x0C},
		{HX_CIS_I2C_Action_W, 0x4B45, 0x01},
		{HX_CIS_I2C_Action_W, 0x4B47, 0x00},
		{HX_CIS_I2C_Action_W, 0x5100, 0x03},
		{HX_CIS_I2C_Action_W, 0x5101, 0x13},
		{HX_CIS_I2C_Action_W, 0x5102, 0x23},
		{HX_CIS_I2C_Action_W, 0x5103, 0x33},
		{HX_CIS_I2C_Action_W, 0x5104, 0x43},
		{HX_CIS_I2C_Action_W, 0x5105, 0x42},
		{HX_CIS_I2C_Action_W, 0x5106, 0x40},
		{HX_CIS_I2C_Action_W, 0x5118, 0x00},
		{HX_CIS_I2C_Action_W, 0x5119, 0x00},
		{HX_CIS_I2C_Action_W, 0x511A, 0x00},
		{HX_CIS_I2C_Action_W, 0x511B, 0x00},
		{HX_CIS_I2C_Action_W, 0x511C, 0x00},
		{HX_CIS_I2C_Action_W, 0x511D, 0x00},
		{HX_CIS_I2C_Action_W, 0x511E, 0x00},
		{HX_CIS_I2C_Action_W, 0x5130, 0x13},
		{HX_CIS_I2C_Action_W, 0x5131, 0x23},
		{HX_CIS_I2C_Action_W, 0x5132, 0x33},
		{HX_CIS_I2C_Action_W, 0x5133, 0x43},
		{HX_CIS_I2C_Action_W, 0x5134, 0x42},
		{HX_CIS_I2C_Action_W, 0x5135, 0x40},
		{HX_CIS_I2C_Action_W, 0x5136, 0x40},
		{HX_CIS_I2C_Action_W, 0x5148, 0x01},
		{HX_CIS_I2C_Action_W, 0x5149, 0x01},
		{HX_CIS_I2C_Action_W, 0x514A, 0x01},
		{HX_CIS_I2C_Action_W, 0x514B, 0x01},
		{HX_CIS_I2C_Action_W, 0x514C, 0x01},
		{HX_CIS_I2C_Action_W, 0x514D, 0x01},
		{HX_CIS_I2C_Action_W, 0x514E, 0x01},
		{HX_CIS_I2C_Action_W, 0x51C0, 0x00},
		{HX_CIS_I2C_Action_W, 0x51C6, 0x00},
		{HX_CIS_I2C_Action_W, 0x51CC, 0x00},
		{HX_CIS_I2C_Action_W, 0x51D2, 0x00},
		{HX_CIS_I2C_Action_W, 0x51D8, 0x00},
		{HX_CIS_I2C_Action_W, 0x51C1, 0x81},
		{HX_CIS_I2C_Action_W, 0x51C7, 0x81},
		{HX_CIS_I2C_Action_W, 0x51CD, 0x81},
		{HX_CIS_I2C_Action_W, 0x51D3, 0x81},
		{HX_CIS_I2C_Action_W, 0x51D9, 0x81},
		{HX_CIS_I2C_Action_W, 0x51C2, 0xEC},
		{HX_CIS_I2C_Action_W, 0x51C8, 0xEC},
		{HX_CIS_I2C_Action_W, 0x51CE, 0xEC},
		{HX_CIS_I2C_Action_W, 0x51D4, 0xEC},
		{HX_CIS_I2C_Action_W, 0x51DA, 0xEC},
		{HX_CIS_I2C_Action_W, 0x51C3, 0x00},
		{HX_CIS_I2C_Action_W, 0x51C9, 0x00},
		{HX_CIS_I2C_Action_W, 0x51CF, 0x00},
		{HX_CIS_I2C_Action_W, 0x51D5, 0x00},
		{HX_CIS_I2C_Action_W, 0x51DB, 0x00},
		{HX_CIS_I2C_Action_W, 0x51C4, 0x55},
		{HX_CIS_I2C_Action_W, 0x51CA, 0x55},
		{HX_CIS_I2C_Action_W, 0x51D0, 0x54},
		{HX_CIS_I2C_Action_W, 0x51D6, 0x53},
		{HX_CIS_I2C_Action_W, 0x51DC, 0x53},
		{HX_CIS_I2C_Action_W, 0x51C5, 0x44},
		{HX_CIS_I2C_Action_W, 0x51CB, 0x24},
		{HX_CIS_I2C_Action_W, 0x51D1, 0x24},
		{HX_CIS_I2C_Action_W, 0x51D7, 0x14},
		{HX_CIS_I2C_Action_W, 0x51DD, 0x14},
		{HX_CIS_I2C_Action_W, 0x51E0, 0x09},
		{HX_CIS_I2C_Action_W, 0x51E2, 0x04},
		{HX_CIS_I2C_Action_W, 0x51E4, 0x08},
		{HX_CIS_I2C_Action_W, 0x51E6, 0x08},
		{HX_CIS_I2C_Action_W, 0x51E1, 0x03},
		{HX_CIS_I2C_Action_W, 0x51E3, 0x03},
		{HX_CIS_I2C_Action_W, 0x51E5, 0x07},
		{HX_CIS_I2C_Action_W, 0x51E7, 0x07},
		{HX_CIS_I2C_Action_W, 0x51E8, 0x04},
		{HX_CIS_I2C_Action_W, 0x51E9, 0x46},
		{HX_CIS_I2C_Action_W, 0x51EA, 0x43},
		{HX_CIS_I2C_Action_W, 0x51EB, 0x62},
		{HX_CIS_I2C_Action_W, 0x51EC, 0x61},
		{HX_CIS_I2C_Action_W, 0x51ED, 0x00},
		{HX_CIS_I2C_Action_W, 0x51EE, 0x00},
		{HX_CIS_I2C_Action_W, 0x5206, 0x80},
		//{HX_CIS_I2C_Action_W, 0x50F2, 0x33}, //strobe on
		{HX_CIS_I2C_Action_W, 0x0340, 0x03}, //AE Frame length MSB
		{HX_CIS_I2C_Action_W, 0x0341, 0x68}, //AE Frame length MSB
		{HX_CIS_I2C_Action_W, 0x0202, 0x00}, //AE Exposure time MSB
		{HX_CIS_I2C_Action_W, 0x0203, 0x40}, //AE Exposure time LSB	
		{HX_CIS_I2C_Action_W, 0x0205, 0x00}, //AE A Gain
		{HX_CIS_I2C_Action_W, 0x020E, 0x01}, //AE D Gain MSB	
		{HX_CIS_I2C_Action_W, 0x020F, 0x00}, //AE A Gain LSB		
		{HX_CIS_I2C_Action_W, 0x3110, 0x02}, // 02:BPC-on, 00:BPC-off
		{HX_CIS_I2C_Action_W, 0x3704, 0x02}, // BPC thershold from nearby pix.
		{HX_CIS_I2C_Action_W, 0x4B20, 0x9E}, // Continuous clock w/ LS/LE
		{HX_CIS_I2C_Action_W, 0x4B18, 0x00}, // [7:0] FULL_TRIGGER_TIME
		{HX_CIS_I2C_Action_W, 0x4B3E, 0x00}, // [1] adjust clk_front_porch
		{HX_CIS_I2C_Action_W, 0x4B0E, 0x0E}, // clk_front_porch
		//{HX_CIS_I2C_Action_W, 0x4B06, 0x03}, // mipi add trail time for Teot (pass) - 20240507
		{HX_CIS_I2C_Action_W, 0x4B04, 0x03},  //add		
		{HX_CIS_I2C_Action_W, 0x4B06, 0x04},  //add 
		{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
		{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
		{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
		{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
		{HX_CIS_I2C_Action_W, 0x0000, 0x00},
