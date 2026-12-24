{HX_CIS_I2C_Action_W, 0x0100, 0x02},
{HX_CIS_I2C_Action_W, 0x0340, 0x05},  //  // Frame length=1500
{HX_CIS_I2C_Action_W, 0x0341, 0xDC},  //
{HX_CIS_I2C_Action_W, 0x0342, 0x05},  // // Line length(HB) 05CC=1484
{HX_CIS_I2C_Action_W, 0x0343, 0xCC},  // // Line length(LB),
{HX_CIS_I2C_Action_W, 0x0344, 0x00},  // // x start h
{HX_CIS_I2C_Action_W, 0x0345, 0x00},  // // x start l
{HX_CIS_I2C_Action_W, 0x0348, 0x05},  // // x end h
{HX_CIS_I2C_Action_W, 0x0349, 0x0F},  // // x end l
{HX_CIS_I2C_Action_W, 0x0346, 0x00},  // // y start h
{HX_CIS_I2C_Action_W, 0x0347, 0x00},  // // y start l
{HX_CIS_I2C_Action_W, 0x034A, 0x02},  // // y end h
{HX_CIS_I2C_Action_W, 0x034B, 0xDF},  // // y end l
{HX_CIS_I2C_Action_W, 0x5015, 0xB3},  //
{HX_CIS_I2C_Action_W, 0x0350, 0x53},  //
{HX_CIS_I2C_Action_W, 0x034C, 0x05},  // // Y_OUTPUT_SIZE_H 1296
{HX_CIS_I2C_Action_W, 0x034D, 0x10},  // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x034E, 0x02},  // // Y_OUTPUT_SIZE_H 736
{HX_CIS_I2C_Action_W, 0x034F, 0xE0},  // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x0390, 0x00},  // // [0]: Vbin, [1]:Hbin
{HX_CIS_I2C_Action_W, 0x0383, 0x01},  // // x odd increment -> was 01
{HX_CIS_I2C_Action_W, 0x0387, 0x01},  // // y odd increment -> was 01, [4]: Vbin2x2
{HX_CIS_I2C_Action_W, 0x5010, 0x20},  // //BLC
{HX_CIS_I2C_Action_W, 0x4132, 0x20},  // //BLC
{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
{HX_CIS_I2C_Action_W, 0x0000, 0x00},