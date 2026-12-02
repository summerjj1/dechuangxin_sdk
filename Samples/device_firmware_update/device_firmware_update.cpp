/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_firmware_update.cpp
* Description   : Example of Device firmware update
* Version       : 1.0
* Date          : 2025-11-12
* Author        : tstc@tst-semi.com
* ---------- Revision History ----------
* <version> <date> <author> <desc>
* Revision 1.0， 2025-11-12, tstc@tst-semi.com
* Example creation
* Revision 1.1， 2026-1-15, tstc@tst-semi.com
* Add Firmware Control
********************************************************************/

#include "../../Includes/Nori_Xvision_API/Nori_Xvision_API.h"
#include "../../Includes/Nori_Xvision_API/Nori_Xvision_FirmwareControl.h"
#include <unistd.h>

typedef struct _FIRMWARE_INFO_
{
	unsigned short idVendor;							///< [OUT] \~chinese 设备厂商ID					 \~english Vendor ID
	unsigned short idProduct;							///< [OUT] \~chinese 设备产品ID                  \~english Product ID
	/*
					有效长度(字节)
	字符串名称		Gen56	Gen60
	bcdDevice		4		8
	iManufacturer	32		47
	iProduct		32		47
	iSerialNumber	32		47
	AudioProduct	32		47
	EXID			16		64
	*/
	unsigned char bcdDevice[MAX_PATH];				///< [OUT] \~chinese 设备版本号                      \~english Device Version (BCD)
	unsigned char iManufacturer[MAX_PATH];				///< [OUT] \~chinese 厂商字符串                  \~english Manufacturer String
	unsigned char iProduct[MAX_PATH];					///< [OUT] \~chinese 产品字符串                  \~english Product String
	unsigned char iSerialNumber[MAX_PATH];				///< [OUT] \~chinese 序列号                      \~english Serial Number
	unsigned char AudioProduct[MAX_PATH];				///< [OUT] \~chinese 音频产品字符串              \~english Audio Product String
	unsigned char EXID[MAX_PATH];						///< [OUT] \~chinese 用户自定义序列号            \~english User ESN

	unsigned int  FwType;
} FIRMWARE_INFO;

void PrintDeviceInfo(uint32_t uDeviceNum)
{
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        DEVICE_INFO DeviceInfo;

        CHECK_RET(Nori_Xvision_GetDeviceInfo(i, &DeviceInfo),
                    "i=%d",
                    i);
        NORI_DEBUG_PRINT("Device[%d] vid:0x%04x\n",        i, DeviceInfo.idVendor);
        NORI_DEBUG_PRINT("Device[%d] pid:0x%04x\n",        i, DeviceInfo.idProduct);
        NORI_DEBUG_PRINT("Device[%d] bcd:0x%04x\n",        i, DeviceInfo.bcdDevice);
        NORI_DEBUG_PRINT("Device[%d] iProduct:%s\n",       i, DeviceInfo.iProduct);
        NORI_DEBUG_PRINT("Device[%d] iManufacturer:%s\n",  i, DeviceInfo.iManufacturer);
        NORI_DEBUG_PRINT("Device[%d] iSerialNumber:%s\n",  i, DeviceInfo.iSerialNumber);
    }
}

void PrintVersionInfo(uint32_t uDeviceNum)
{
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        VERSION_INFO VersionInfo;

        CHECK_RET(Nori_Xvision_GetVersion(i, &VersionInfo),
                    "i=%d",
                    i);
        NORI_DEBUG_PRINT("Device[%d] SDKVersion:%s\n",     i, VersionInfo.SDKVersion);
        NORI_DEBUG_PRINT("Device[%d] DeviceType:%s\n",     i, VersionInfo.DeviceType);
        NORI_DEBUG_PRINT("Device[%d] ISPVersion:%s\n",     i, VersionInfo.ISPVersion);
        NORI_DEBUG_PRINT("Device[%d] FPGAVersion:%s\n",    i, VersionInfo.FPGAVersion);
    }
}

int main(int argc, char* argv[])
{
    if (argc < 2) {
        NORI_DEBUG_PRINT("Usage: sudo %s <firmware_file>\n", argv[0]);
        return 1;
    }

    if (geteuid() != 0) {
        printf("Please run with sudo: sudo %s <firmware_file>\n", argv[0]);
        return 1;
    }

    uint32_t uDeviceNum;
    uint32_t uCurrentDeviceID = 0;
    uint8_t  *pFwData;
    uint32_t uFwSize;
    float    fschedule;
    const char* firmware_file = argv[1];

    CHECK_RET(Nori_Xvision_Init(NORI_USB_DEVICE | NORI_UBOOT_DEVICE, &uDeviceNum),
                "uDeviceNum=%d",
                uDeviceNum);
    if (uDeviceNum == 0)
    {
            CHECK_RET(Nori_Xvision_UnInit(),"no args");
            NORI_DEBUG_PRINT("Press a key to exit.\n");
            getchar();
            return 0;
    }

    PrintDeviceInfo(uDeviceNum);

    PrintVersionInfo(uDeviceNum);

    FILE *fp = fopen(firmware_file, "rb");
    if (fp == NULL)
    {
        perror("fopen");
        NORI_DEBUG_PRINT("Press Enter to exit.\n");
        getchar();
        return 0;
    }

    fseek(fp, 0, SEEK_END);
    uFwSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (uFwSize <= 0)
    {
        NORI_DEBUG_PRINT("File size error.\n");
        fclose(fp);
        return 0;
    }

    pFwData = new uint8_t[uFwSize];
    size_t readBytes = fread(pFwData, 1, uFwSize, fp);
    fclose(fp);

    if (readBytes != (size_t)uFwSize)
    {
        NORI_DEBUG_PRINT("Read file error.\n");
        delete[] pFwData;
        return 0;
    }

    // 让用户通过键盘输入要操作的设备ID
    NORI_DEBUG_PRINT("Please input the device ID to operate (0 ~ %u): ", uDeviceNum - 1);
    char buf[16];
    if (!fgets(buf, sizeof(buf), stdin)) {
        NORI_DEBUG_PRINT("Input error!\n");
        return 1;
    }
    // 转换为数字
    char* endptr = NULL;
    uCurrentDeviceID = strtoul(buf, &endptr, 10);

    // 检查是否有非数字字符或超出范围
    if (endptr == buf || *endptr != '\n' || uCurrentDeviceID >= uDeviceNum) {
        NORI_DEBUG_PRINT("Invalid device ID! Exiting.\n");
        CHECK_RET(Nori_Xvision_UnInit(),"no args");
        return 1;
    }

    if (uCurrentDeviceID >= uDeviceNum) {
        NORI_DEBUG_PRINT("Invalid device ID!\n");
        CHECK_RET(Nori_Xvision_UnInit(),"no args");
        return 1;
    }

    NORI_DEBUG_PRINT("Selected device ID: %u\n", uCurrentDeviceID);

    if (0)
	{
		//用户自定义固件信息修改
		FIRMWARE_INFO src_info = { 0 };
		FIRMWARE_INFO user_info = { 0 };
        FIRMWARE_INFO new_info = { 0 };
		void* pFwHandle = Nori_Xvision_FirmwareInit(pFwData, uFwSize, &src_info.FwType);
		// ch:解析固件信息 | en:Analyze firmware information
		CHECK_RET(Nori_Xvision_FirmwareGetVID(pFwHandle, &src_info.idVendor)                ,"src_info.idVendor =0x%04x"    ,src_info.idVendor      );
		CHECK_RET(Nori_Xvision_FirmwareGetPID(pFwHandle, &src_info.idProduct)               ,"src_info.idProduct=0x%04x"    ,src_info.idProduct     );
		CHECK_RET(Nori_Xvision_FirmwareGetBCD(pFwHandle, src_info.bcdDevice)                ,"src_info.bcdDevice=%s"        ,src_info.bcdDevice     );
		CHECK_RET(Nori_Xvision_FirmwareGetManufacturer(pFwHandle, src_info.iManufacturer)   ,"src_info.iManufacturer=%s"    ,src_info.iManufacturer );
		CHECK_RET(Nori_Xvision_FirmwareGetSerialNumber(pFwHandle, src_info.iSerialNumber)   ,"src_info.iSerialNumber=%s"    ,src_info.iSerialNumber );
		CHECK_RET(Nori_Xvision_FirmwareGetProduct(pFwHandle, src_info.iProduct)             ,"src_info.iProduct=%s"         ,src_info.iProduct      );
		CHECK_RET(Nori_Xvision_FirmwareGetAudioProduct(pFwHandle, src_info.AudioProduct)    ,"src_info.AudioProduct=%s"     ,src_info.AudioProduct  );
		CHECK_RET(Nori_Xvision_FirmwareGetESN(pFwHandle, src_info.EXID)                     ,"src_info.EXID=%s"             ,src_info.EXID          );

		// ch:修改固件信息 | en:Modify firmware information
		user_info.idVendor = 0x1bcf;
		user_info.idProduct = 0x2d50;
		memcpy(user_info.iManufacturer, "Manufacturer Test", sizeof("Manufacturer Test"));
		memcpy(user_info.iSerialNumber, "SerialNumber Test", sizeof("SerialNumber Test"));
		memcpy(user_info.iProduct, "Product Test", sizeof("Product Test"));
		memcpy(user_info.AudioProduct, "AudioProduct Test", sizeof("AudioProduct Test"));
		memcpy(user_info.EXID, "EXID Test", sizeof("EXID Test"));

        CHECK_RET(Nori_Xvision_FirmwareSetVID(pFwHandle, user_info.idVendor)                 ,"user_info.idVendor =0x%04x"    ,user_info.idVendor      );
		CHECK_RET(Nori_Xvision_FirmwareSetPID(pFwHandle, user_info.idProduct)                ,"user_info.idProduct=0x%04x"    ,user_info.idProduct     );		
		CHECK_RET(Nori_Xvision_FirmwareSetManufacturer(pFwHandle, user_info.iManufacturer)   ,"user_info.iManufacturer=%s"    ,user_info.iManufacturer );
		CHECK_RET(Nori_Xvision_FirmwareSetSerialNumber(pFwHandle, user_info.iSerialNumber)   ,"user_info.iSerialNumber=%s"    ,user_info.iSerialNumber );
		CHECK_RET(Nori_Xvision_FirmwareSetProduct(pFwHandle, user_info.iProduct)             ,"user_info.iProduct=%s"         ,user_info.iProduct      );
		CHECK_RET(Nori_Xvision_FirmwareSetAudioProduct(pFwHandle, user_info.AudioProduct)    ,"user_info.AudioProduct=%s"     ,user_info.AudioProduct  );
		CHECK_RET(Nori_Xvision_FirmwareSetESN(pFwHandle, user_info.EXID)                     ,"user_info.EXID=%s"             ,user_info.EXID          );

		do
		{
			//打印测试修改的固件信息,实际使用过程中可不打印
			// ch:解析固件信息 | en:Analyze firmware information
			CHECK_RET(Nori_Xvision_FirmwareGetVID(pFwHandle, &new_info.idVendor)                ,"new_info.idVendor =0x%04x"    ,new_info.idVendor      );
            CHECK_RET(Nori_Xvision_FirmwareGetPID(pFwHandle, &new_info.idProduct)               ,"new_info.idProduct=0x%04x"    ,new_info.idProduct     );
            CHECK_RET(Nori_Xvision_FirmwareGetBCD(pFwHandle, new_info.bcdDevice)                ,"new_info.bcdDevice=%s"        ,new_info.bcdDevice     );
            CHECK_RET(Nori_Xvision_FirmwareGetManufacturer(pFwHandle, new_info.iManufacturer)   ,"new_info.iManufacturer=%s"    ,new_info.iManufacturer );
            CHECK_RET(Nori_Xvision_FirmwareGetSerialNumber(pFwHandle, new_info.iSerialNumber)   ,"new_info.iSerialNumber=%s"    ,new_info.iSerialNumber );
            CHECK_RET(Nori_Xvision_FirmwareGetProduct(pFwHandle, new_info.iProduct)             ,"new_info.iProduct=%s"         ,new_info.iProduct      );
            CHECK_RET(Nori_Xvision_FirmwareGetAudioProduct(pFwHandle, new_info.AudioProduct)    ,"new_info.AudioProduct=%s"     ,new_info.AudioProduct  );
            CHECK_RET(Nori_Xvision_FirmwareGetESN(pFwHandle, new_info.EXID)                     ,"new_info.EXID=%s"             ,new_info.EXID          );
		} while (0);

		uint32_t uUserFwSize;
		BYTE *pUserFwData;
		CHECK_RET(Nori_Xvision_FirmwareGetLen(pFwHandle, 0, &uUserFwSize),"uUserFwSize=%d",uUserFwSize);
		CHECK_RET(Nori_Xvision_FirmwareGetData(pFwHandle, 0, &pUserFwData),"no args");
        
        CHECK_RET(Nori_Xvision_FirmWareUpdate(uCurrentDeviceID, pUserFwData, uUserFwSize, &fschedule),
            "uCurrentDeviceID=%d",
            uCurrentDeviceID);

		CHECK_RET(Nori_Xvision_FirmwareUnInit(pFwHandle),"no args");
	}
	else
	{
        CHECK_RET(Nori_Xvision_FirmWareUpdate(uCurrentDeviceID, pFwData, uFwSize, &fschedule),
            "uCurrentDeviceID=%d",
            uCurrentDeviceID);
	}

    delete[] pFwData;
    pFwData = NULL;

    CHECK_RET(Nori_Xvision_UnInit(),"no args");
    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}
