
#include "HxHalFs.h"
#include "WE2_debug.h"
#include "xprintf.h"
#include "board.h"
#include "hx_drv_gpio.h"
#include "hx_drv_scu.h"

#define DBG_FS_DBG (0)
#define DBG_FS_ERR (1)

#if DBG_FS_DBG
#define dbg_FS_dbg(fmt, ...) xprintf(fmt, ##__VA_ARGS__)
#else
#define dbg_FS_dbg(fmt, ...)
#endif

#if DBG_FS_ERR
#define dbg_FS_err(fmt, ...) xprintf("[ERR]"fmt, ##__VA_ARGS__)
#else
#define dbg_FS_err(fmt, ...)
#endif

#define FS_MKDIR(DirPath)                       (f_mkdir(DirPath))
#define FS_OPEN(FileObj, FilePath, Mode)        (f_open(FileObj, FilePath, Mode))
#define FS_MOUNT(FsObj, DrvN, Opt)              (f_mount(FsObj, DrvN, Opt))
#define FS_GETLABEL(DrvN, Label, Vsn)           (f_getlabel(DrvN, Label, Vsn))
#define FS_SIZE(FileObj)                        (f_size( FileObj))
#define FS_CLOSE(FileObj)                       (f_close( FileObj))
#define FS_WRITE(FileObj, SrcD, SrcSize,Wb)     (f_write(FileObj, SrcD, SrcSize, Wb))
#define FS_READ(FileObj, DesAdd, FileSize, Rb)  (f_read(FileObj, DesAdd, FileSize, Rb))
#define FS_UNLINK(FilePath)                     (f_unlink(FilePath))
#define FS_GETFREE(DrvN, cluster, FileObj)      (f_getfree(DrvN, cluster, FileObj))
#define FS_STAT(FilePath, FileInfo)             (f_stat(FilePath, FileInfo))

static FATFS stCardFs; /* Filesystem object */


FS_FRESULT HxHalFsMount(bool bMount)
{

	FS_FRESULT res = FS_RET_NOT_READY;
	uint8_t retry = 0;

	dbg_FS_dbg("%s\n", __FUNCTION__);
	
	while (retry < FS_MOUNT_RETRY )
	{
		res = FS_MOUNT((bMount ? &stCardFs : NULL), DEV_SD, bMount);
		if (res == FS_RET_OK)
		{
			break;
		}
		retry++;
	}
	if (res != FS_RET_OK)
	{
		dbg_FS_err("f_mount fail, res: %d\r\n", res);
		return res;
	}
	return FS_RET_OK;
}


FS_FRESULT HxHalFsWrite(char *filePath,const void *pBuff, uint32_t pBytesWrite)
{
	FS_FRESULT res;
	FIL fileHandle; /* File object */
	uint32_t bytesWritten; /* Bytes written */
	
	dbg_FS_dbg("%s\n", __FUNCTION__);
	
	res = FS_OPEN(&fileHandle, filePath, FA_CREATE_ALWAYS | FA_WRITE);
	if(res != FS_RET_OK)
	{
		dbg_FS_err("f_open fail, res: %d\r\n", res);
		return res;
	}
	
	res = FS_WRITE(&fileHandle, pBuff, pBytesWrite, &bytesWritten);
	if(res != FS_RET_OK)
	{
		dbg_FS_err("f_write fail, res: %d\r\n", res);
		FS_CLOSE(&fileHandle);
		return res;
	}
	
	if(pBytesWrite != bytesWritten)
	{
		dbg_FS_err("f_write size mismatch\r\n");
		FS_CLOSE(&fileHandle);
		return FS_RET_INT_ERR;
	}
	FS_CLOSE(&fileHandle);
	
	return res;
}

int HxHalFsRead(char *filePath,const void *pBuff)
{
	FS_FRESULT res;
	FIL fileHandle;
	uint32_t bytesActualRead;
	uint32_t totalFileSize;
	
	dbg_FS_dbg("%s\n", __FUNCTION__);
	
	res = FS_OPEN(&fileHandle, filePath, FA_OPEN_EXISTING | FA_READ);
	if(res != FS_RET_OK)
	{
		dbg_FS_err("f_open fail, res: %d\r\n", res);
		return 0;
	}
	
	totalFileSize = FS_SIZE(&fileHandle);
	
	res = FS_READ(&fileHandle, pBuff, totalFileSize, &bytesActualRead);
	if(res != FS_RET_OK)
	{
		dbg_FS_err("f_read fail, res: %d\r\n", res);
		FS_CLOSE(&fileHandle);
		return 0;
	}
	
	if(totalFileSize != bytesActualRead)
	{
		dbg_FS_err("f_read size mismatch\r\n");
		FS_CLOSE(&fileHandle);
		return 0;
	}
	FS_CLOSE(&fileHandle);
	
	return bytesActualRead;
}

FS_FRESULT HxHalFsDelete(char *filePath)
{
	FS_FRESULT res;
	
	dbg_FS_dbg("%s\n", __FUNCTION__);
	
	res = FS_UNLINK(filePath);
	if(res != FS_RET_OK)
	{
		dbg_FS_err("file delete fail, res: %d\n", res);
		return res;
	}
	
	return res;
}

FS_FRESULT HxHalFsCap(FS_MB_t *pSpace)
{
	FS_FRESULT res;
	FATFS * pTargetFs;
	uint32_t freeClusters, freeSectors, totalSectors;

	dbg_FS_dbg("%s\n", __FUNCTION__);

	res = FS_GETFREE(DEV_SD, &freeClusters, &pTargetFs);
	if (res != FS_RET_OK)
	{
		dbg_FS_err("f_getfree fail, res %d\n", res);
		return res;
	}

	totalSectors = (uint32_t)(pTargetFs->n_fatent - 2) * (uint32_t)pTargetFs->csize; //cluster 0、1 reserved
	freeSectors = (uint32_t)freeClusters *(uint32_t)pTargetFs->csize;
	pSpace->total_MB = totalSectors / 2048;
	pSpace->free_MB = freeSectors / 2048;
	pSpace->used_MB = pSpace->total_MB - pSpace->free_MB;
	
	if (pSpace->total_MB > 0)
	{
		pSpace->usage_pct = (pSpace->used_MB * 100) / pSpace->total_MB;
	}
	else
	{
		pSpace->usage_pct = 0;
	}
	
	dbg_FS_dbg("SD Card: Total : %u MB, Free : %u MB, Used : %u MB, Usage : %u%%\n",
		pSpace->total_MB, pSpace->free_MB, pSpace->used_MB, pSpace->usage_pct);
	
	return FS_RET_OK;
}

