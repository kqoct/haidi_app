{HX_CIS_I2C_Action_W, 0x0100, 0x02},
{HX_CIS_I2C_Action_W, 0x0340, 0x00}, // // Frame length & row time (184+6+2=192)
{HX_CIS_I2C_Action_W, 0x0341, 0xC0}, // //
{HX_CIS_I2C_Action_W, 0x0342, 0x06}, // // Line length(HB), Total row time (min=?)
{HX_CIS_I2C_Action_W, 0x0343, 0x50}, // // Line length(LB),
{HX_CIS_I2C_Action_W, 0x0344, 0x00}, // // x start h
{HX_CIS_I2C_Action_W, 0x0345, 0x00}, // // x start l
{HX_CIS_I2C_Action_W, 0x0348, 0x05}, // // x end h (1295-2 for Sub/Bin)
{HX_CIS_I2C_Action_W, 0x0349, 0x0D}, // // x end l 
{HX_CIS_I2C_Action_W, 0x0346, 0x00}, // // y start h 
{HX_CIS_I2C_Action_W, 0x0347, 0x00}, // // y start l
{HX_CIS_I2C_Action_W, 0x034A, 0x02}, // // y end h 
{HX_CIS_I2C_Action_W, 0x034B, 0xDD}, // // y end l (735-2=733)
{HX_CIS_I2C_Action_W, 0x5015, 0xB3}, // // [3] output dark row
{HX_CIS_I2C_Action_W, 0x0350, 0x53}, // // [1] digital crop [0] digital_win_en -> was 00; [4]:Digital Gain Enable
{HX_CIS_I2C_Action_W, 0x034C, 0x02}, // // Y_OUTPUT_SIZE_H 648
{HX_CIS_I2C_Action_W, 0x034D, 0x88}, // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x034E, 0x01}, // // Y_OUTPUT_SIZE_H 368
{HX_CIS_I2C_Action_W, 0x034F, 0x70}, // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x0390, 0x03}, // // [0]: Vbin, [1]:Hbin
{HX_CIS_I2C_Action_W, 0x0383, 0x00}, // // x odd increment -> was 01
{HX_CIS_I2C_Action_W, 0x0387, 0x10}, // // y odd increment -> was 01, [4]: Vbin2x2
{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
{HX_CIS_I2C_Action_W, 0x0000, 0x00},
