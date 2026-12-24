override SCENARIO_APP_SUPPORT_LIST := $(APP_TYPE)

####################
## Sensor Option  ##
## - HM1092_MIPI ##
####################
CIS ?= HM1092_MIPI

####################
## -FATFS		  ##
## -PSRAM		  ##
## -NONE		  ##
####################
STORAEG_MODULE ?= NONE

####################
## -EVT_CAPTURE	  ##
## -EVT_MAIN ##
## -NONE		  ##
####################
HAIDI_MODULE ?= EVT_MAIN

##############################
## Transmit Protocol Option ##
## - UART					##
## - SPI_MASTER				##
## - SPI_SLAVE				##
## - UART_SPIM_HYBRID		##
## - UART_SPIS_HYBRID		##
##############################
TRANSMIT_PROTOCOL ?= UART_SPIS_HYBRID

##################################
## Algorithm Config Option      ##
## - YOLO_FASTEST               ##
## - TFLITE_MICRO_GOOGLE_PERSON ##
## - HMX_ALGO                   ##
## - PALM_VEIN                  ##
##################################
TFLITE_ALGO ?= PALM_VEIN
FLASH_AS_SRAM_ENABLE ?= 1

##################################################
## Memory / DB Capacity Profile                 ##
## NOTE: applies ONLY to ALGO_MODE = PALM_FACE.  ##
## Single-modality builds (PALM / FACE) ignore   ##
## this; their counts live in db.h               ##
## (SINGLE_FACE_USER_NUM / SINGLE_PALM_USER_NUM). ##
## Decide palm(left+right) : face slot ratio.   ##
##  - 8M     : palm 200  / face 100             ##
##  - 16M    : palm 2000 / face 1000            ##
##  - NORMAL : palm = face = NORMAL_USER_NUM    ##
##                                              ##
## NORMAL_USER_NUM default lives in db.h (1000).##
## To override, set it here or on the make cmd  ##
## line, e.g.  make NORMAL_USER_NUM=500         ##
## NOTE: the FR_ALBUM flash partition size MUST  ##
##       be large enough for the chosen profile  ##
##       (see db.h layout). Switch the flash     ##
##       descriptor / partition table together.  ##
##################################################
MEM_PROFILE ?= 8M

ifeq ($(MEM_PROFILE), 8M)
    APPL_DEFINES += -DMEM_PROFILE_8M
else ifeq ($(MEM_PROFILE), 16M)
    APPL_DEFINES += -DMEM_PROFILE_16M
else
    APPL_DEFINES += -DMEM_PROFILE_NORMAL
    ifdef NORMAL_USER_NUM
        APPL_DEFINES += -DNORMAL_USER_NUM=$(NORMAL_USER_NUM)
    endif
endif

##################################################
## Algorithm Modality (which algo to init/run)  ##
##  - PALM      : single palm  (product 31)     ##
##  - FACE      : single face  (product 33)     ##
##  - PALM_FACE : palm + face  (product 32)     ##
## Only PALM_FACE initializes BOTH models and   ##
## therefore supports runtime switching via the ##
## MID_SET_ALGO_MODE command. PALM / FACE load  ##
## a single model and are locked to it.         ##
##################################################
ALGO_MODE ?= PALM_FACE

ifeq ($(ALGO_MODE), PALM)
    APPL_DEFINES += -DALGO_MODE_PALM
else ifeq ($(ALGO_MODE), FACE)
    APPL_DEFINES += -DALGO_MODE_FACE
else ifeq ($(ALGO_MODE), PALM_FACE)
    APPL_DEFINES += -DALGO_MODE_PALM_FACE
else
    $(error Unknown ALGO_MODE '$(ALGO_MODE)', expect PALM / FACE / PALM_FACE)
endif

##################################
## Auto Baud Rate		##
## - Enable = 1			##
## - Disable = 0		##
##################################
AUTO_BAUD_RATE_ENABLE ?= 0

ifeq ($(AUTO_BAUD_RATE_ENABLE), 1)
    APPL_DEFINES += -DAUTO_BAUD_RATE
endif

ifneq ("$(TFLITE_ALGO)","")
    APPL_DEFINES += -DTFLITE_ALGO_ENABLED
endif

ifeq ($(FLASH_AS_SRAM_ENABLE), 1)
    APPL_DEFINES += -DFLASH_AS_SRAM
endif

##############
## FreeRTOS ##
##############
FREERTOS_SUPPORT ?= 0

################
## Config APP ##
################
include $(SCENARIO_APP_ROOT)/app_api/app_api.inc
APPL_APP_ROOT = $(SCENARIO_APP_ROOT)/$(APP_TYPE)

####################
## C source files ##
####################
ifeq ($(FREERTOS_SUPPORT), 0)
APPL_APP_CSRC_LIST = src/app_main.c
else ifeq ($(FREERTOS_SUPPORT), 1)
APPL_APP_CSRC_LIST = src/app_main_freertos.c
endif
                     
APPL_APP_CSRC_LIST += src/app_i2c_cmd.c
APPL_APP_CSRC_LIST += src/app_cs_wifi_cmd.c
APPL_APP_CSRC_LIST += src/app_cs_cateye.c
                     
ifeq ($(TRANSMIT_PROTOCOL), UART)
APPL_APP_CSRC_LIST += src/app_uart_cmd.c
else ifeq ($(TRANSMIT_PROTOCOL), UART_SPIM_HYBRID)
APPL_APP_CSRC_LIST += src/app_uart_cmd.c
else ifeq ($(TRANSMIT_PROTOCOL), UART_SPIS_HYBRID)
APPL_APP_CSRC_LIST += src/app_uart_cmd.c
endif

BOARD_TEST = 0
# board test source files
ifeq ($(BOARD_TEST), 1)
APPL_APP_CSRC_LIST += src/board_test/optical_correction_mode.c
endif

#####################
## CC source files ##
#####################
ifeq ($(TFLITE_ALGO), TFLITE_MICRO_GOOGLE_PERSON)
APPL_APP_CCSRC_LIST = src/google_person/app_algo.cc \
                      src/google_person/person_detect_model_data_vela.cc
else ifeq ($(TFLITE_ALGO), YOLO_FASTEST)
APPL_APP_CCSRC_LIST = src/yolo_fastest/app_algo.cc \
					  src/yolo_fastest/yolo_coco_vela.cc
else ifeq ($(TFLITE_ALGO), HMX_ALGO)
include $(APPL_APP_ROOT)/hmx_algo.inc
else ifeq ($(TFLITE_ALGO), PALM_VEIN)
APPL_APP_CSRC_LIST += FR_PALM/src/algo_common.c 
APPL_APP_CSRC_LIST += FR_PALM/src/algo_core.c 
APPL_APP_CSRC_LIST += FR_PALM/src/algo_face.c 
APPL_APP_CSRC_LIST += FR_PALM/src/algo_palm.c 
APPL_APP_CSRC_LIST += FR_PALM/src/db.c 
APPL_APP_CSRC_LIST += FR_PALM/src/protocol.c 
APPL_APP_CSRC_LIST += FR_PALM/src/lock_uart.c 
APPL_APP_CSRC_LIST += FR_PALM/src/lock_aes.c 
APPL_APP_CSRC_LIST += FR_PALM/src/dp.c 
APPL_APP_CSRC_LIST += FR_PALM/src/bitmap.c 
APPL_APP_CSRC_LIST += FR_PALM/src/security.c 
APPL_APP_CSRC_LIST += FR_PALM/src/wdt.c
APPL_APP_CSRC_LIST += FR_PALM/src/palm_face_debug.c
APPL_APP_CSRC_LIST += AE/src/ae.c 
endif

ifeq ($(AUTO_BAUD_RATE_ENABLE), 1)
APPL_APP_CSRC_LIST += FR_PALM/src/AutoBaudRate.c
endif

##################
## Header files ##
##################
APPL_APP_INCDIR_LIST = include
ifeq ($(TFLITE_ALGO), HMX_ALGO)
APPL_APP_INCDIR_LIST += include/hmx_algo
endif

ifeq ($(TFLITE_ALGO), PALM_VEIN)
APPL_APP_INCDIR_LIST += FR_PALM/inc 
APPL_APP_INCDIR_LIST += FR_PALM/include 
APPL_APP_INCDIR_LIST += AE/include 
APPL_APP_INCDIR_LIST += AE/inc
APPL_DEFINES += -DPIXTALK
APPL_DEFINES += -DBGA64
APPL_DEFINES += -DCUSTOMER_MODE
ifeq ($(CIS), HM1092_MIPI)
	APPL_DEFINES += -DHM1092_MIPI
endif
endif

# board test header files
APPL_APP_INCDIR_LIST += include/board_test

## append file path
APPL_APP_CSRCS = $(addprefix $(APPL_APP_ROOT)/, $(APPL_APP_CSRC_LIST))
APPL_APP_CCSRCS = $(addprefix $(APPL_APP_ROOT)/, $(APPL_APP_CCSRC_LIST))
APPL_APP_INCDIRS = $(addprefix $(APPL_APP_ROOT)/, $(APPL_APP_INCDIR_LIST))


##
# library support feature
# Add new library here
# The source code should be loacted in ~\library\{lib_name}\
##
LIB_SEL = sensordp pwrmgmt spi_ptl i2c_comm 
#LIB_SEL += img_proc 
LIB_SEL += sw_roi_ae 
ifeq ($(TFLITE_ALGO), PALM_VEIN)
LIB_SEL += palm_vein
endif
#LIB_SEL += audio

ifneq ("$(TFLITE_ALGO)","")
LIB_SEL += img_proc 
LIB_SEL += tflmtag2209_u55tag2205
ifeq ($(TFLITE_ALGO), HMX_ALGO)
LIB_SEL += hx_vip_algo
endif
endif

LIB_SEL += spi_eeprom

ifeq ($(STORAEG_MODULE), FATFS)
APPL_DEFINES += -DFATFS_ENABLE
MID_SEL = fatfs
FATFS_PORT_LIST = mmc_spi
CMSIS_DRIVERS_LIST = SPI
endif

ifeq ($(STORAEG_MODULE), PSRAM)
APPL_DEFINES += -DPSRAM_ENABLE
LIB_SEL += spi_psram
endif

ifeq ($(HAIDI_MODULE), EVT_CAPTURE)
APPL_DEFINES += -DEVT_CAPTURE_ENABLE
endif

ifeq ($(HAIDI_MODULE), EVT_MAIN)
APPL_DEFINES += -DEVT_MAIN
APPL_DEFINES += -DEVT_CAPTURE_ENABLE
APPL_DEFINES += -DPALM_FACE_ENABLE
endif
# Security Lib
LIB_SEL += security
SUPPORT_SEC_LIB = y
APPL_DEFINES += -DSUPPORT_SEC_LIB

ifeq ($(FREERTOS_SUPPORT), 1)
override OS_SEL := freertos_10_5_1
override OS_HAL := n
override MPU := n
APPL_DEFINES += -DOS_FREERTOS
else
override undefine OS_SEL
endif
override TRUSTZONE := y
override TRUSTZONE_TYPE := security
override TRUSTZONE_FW_TYPE := 1

ifeq ($(CORE_SETTING), DUAL_CORE)
override EPII_USECASE_SEL := drv_dualcore_cm55m_s_only
APPL_DEFINES += -DWE2_DUAL_CORE
else ifeq ($(CORE_SETTING), SINGLE_CORE)
APPL_DEFINES += -DWE2_SINGLE_CORE
override EPII_USECASE_SEL := drv_singlecore_cm55m_s_only
endif

override CIS_SEL := HM_COMMON

ifeq ($(strip $(TOOLCHAIN)), arm)
override LINKER_SCRIPT_FILE := $(SCENARIO_APP_ROOT)/$(APP_TYPE)/TrustZone_S_ONLY.sct
else#TOOLChain
override LINKER_SCRIPT_FILE := $(SCENARIO_APP_ROOT)/$(APP_TYPE)/TrustZone_S_ONLY.ld
endif

####################################
## Transmit Protocol APPL_DEFINES ##
####################################
APPL_DEFINES += -DI2C_COMM
ifeq ($(TRANSMIT_PROTOCOL), UART)
	APPL_DEFINES += -DUART_PROTOCOL
else ifeq ($(TRANSMIT_PROTOCOL), SPI_MASTER)
	APPL_DEFINES += -DSPI_MASTER_SEND
else ifeq ($(TRANSMIT_PROTOCOL), SPI_SLAVE)
	APPL_DEFINES += -DSPI_SLAVE_SEND
else ifeq ($(TRANSMIT_PROTOCOL), UART_SPIM_HYBRID)
	APPL_DEFINES += -DUART_PROTOCOL 
	APPL_DEFINES += -DSPI_MASTER_SEND
else ifeq ($(TRANSMIT_PROTOCOL), UART_SPIS_HYBRID)
	APPL_DEFINES += -DUART_PROTOCOL 
	APPL_DEFINES += -DSPI_SLAVE_SEND
endif
