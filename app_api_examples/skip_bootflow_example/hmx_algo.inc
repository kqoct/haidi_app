
HMX_BD_ENABLE = 1
HMX_FD_ENABLE = 1
HMX_FR_ENABLE = 1
HMX_HPOSE_ENABLE = 1
HMX_PARKING_ENABLE = 0

APPL_APP_CCSRC_LIST = $(APP_API_EXAMPLE_NAME)/src/hmx_algo/app_algo_hmx.cc

# Body Detection
ifeq ($(HMX_BD_ENABLE), 1)
APPL_APP_CCSRC_LIST += $(APP_API_EXAMPLE_NAME)/src/hmx_algo/hmx_algo_bd.cc
BD_MODEL = BD_V12
APPL_DEFINES += -DHMX_BD_ENABLE
endif

# Face Detection
ifeq ($(HMX_FD_ENABLE), 1)
APPL_APP_CCSRC_LIST += $(APP_API_EXAMPLE_NAME)/src/hmx_algo/hmx_algo_fd.cc
FD_MODEL = FD_V26
APPL_DEFINES += -DHMX_FD_ENABLE
endif

# Face Recognition
ifeq ($(HMX_FR_ENABLE), 1)
FR_MODEL = FR_V21
APPL_DEFINES += -DHMX_FR_ENABLE
endif

# Head Pose of Face Detection
ifeq ($(HMX_HPOSE_ENABLE), 1)
HEAD_POSE_MODEL = HEAD_POSE_V30
APPL_DEFINES += -DHMX_HPOSE_ENABLE
endif

# Parking Detection
ifeq ($(HMX_PARKING_ENABLE), 1)
APPL_APP_CCSRC_LIST += $(APP_API_EXAMPLE_NAME)/src/hmx_algo/hmx_algo_parking.cc
PARKING_MODEL = PARKING_V10
APPL_DEFINES += -DHMX_PARKING_ENABLE
endif



