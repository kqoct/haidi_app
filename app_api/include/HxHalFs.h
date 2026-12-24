


#ifndef __HX_HAL_FS__
#define __HX_HAL_FS__

#include <stdbool.h>
#include "ff.h"

#define DEV_SD "0:"
#define FS_MOUNT_RETRY  3

typedef enum {
	FS_RET_OK = 0,				/* (0) Succeeded */
	FS_RET_DISK_ERR,			/* (1) A hard error occurred in the low level disk I/O layer */
	FS_RET_INT_ERR,				/* (2) Assertion failed */
	FS_RET_NOT_READY,			/* (3) The physical drive cannot work */
	FS_RET_NO_FILE,				/* (4) Could not find the file */
	FS_RET_NO_PATH,				/* (5) Could not find the path */
	FS_RET_INVALID_NAME,		/* (6) The path name format is invalid */
	FS_RET_DENIED,				/* (7) Access denied due to prohibited access or directory full */
	FS_RET_EXIST,				/* (8) Access denied due to prohibited access */
	FS_RET_INVALID_OBJECT,		/* (9) The file/directory object is invalid */
	FS_RET_WRITE_PROTECTED,		/* (10) The physical drive is write protected */
	FS_RET_INVALID_DRIVE,		/* (11) The logical drive number is invalid */
	FS_RET_NOT_ENABLED,			/* (12) The volume has no work area */
	FS_RET_NO_FILESYSTEM,		/* (13) There is no valid FAT volume */
	FS_RET_MKFS_ABORTED,		/* (14) The f_mkfs() aborted due to any problem */
	FS_RET_TIMEOUT,				/* (15) Could not get a grant to access the volume within defined period */
	FS_RET_LOCKED,				/* (16) The operation is rejected according to the file sharing policy */
	FS_RET_NOT_ENOUGH_CORE,		/* (17) LFN working buffer could not be allocated */
	FS_RET_TOO_MANY_OPEN_FILES,	/* (18) Number of open files > FF_FS_LOCK */
	FS_RET_INVALID_PARAMETER	/* (19) Given parameter is invalid */
} FS_FRESULT;

typedef enum
{
	FLE_FORMAT_JPG = 0,
	FLE_FORMAT_RAW,
	FLE_FORMAT_TXT,
	FLE_FORMAT_BIN,
	FLE_FORMAT_MAX
} FileFormat_t;

typedef struct
{
	uint32_t total_MB; // SD capacity (MB)
	uint32_t free_MB; // SD empty capacity（un-used) (MB)
	uint32_t used_MB; // SD used capacity (MB)
	uint8_t usage_pct; // SD used % (0 ~ 100 %)
} FS_MB_t;

/*
 * @brief initial SD Card
 * @param IsMount			[in] True, mount; False, dismount
 * @return FRESULT			 FatFS standard code
*/
//FRESULT HxHalFsInit(void);
FS_FRESULT HxHalFsMount(bool IsMount);

/*

 * @brief write file to SD Card
 * @param filePath			[in] file name
 * @param pBuff				[in] Pointer to the data buffer to write
 * @param dataSize			[in] file size
 * @return FRESULT			 FatFS standard code
*/
FS_FRESULT HxHalFsWrite(char *filePath,const void *pBuff, uint32_t dataSize);

/*

 * @brief read file from SD Card
 * @param filePath			[in] file name
 * @param pBuff				[out] receive buffer addr
 * @param pBytesRead		[out] actaticl receive size
 * @return int				return Read file size
*/
int HxHalFsRead(char *filePath,const void *pBuff);


/*
 * @brief file delete
 * @param filePath			[in] file name
 * @return FRESULT			 FatFS standard code
 */
FS_FRESULT HxHalFsDelete(char *filePath);


/*
 * @brief Check SD Card Capability
 * @param pSpace 			[in/out]	 
 * @return FRESULT			FatFS standard code
*/
FS_FRESULT HxHalFsCap(FS_MB_t *pSpace);

#endif //End of __HX_HAL_FS__