/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_firmware_update.cpp
* Description   : Example of Firmware Control
* Version       : 1.0
* Date          : 2026-1-15
* Author        : tstc@tst-semi.com
* ---------- Revision History ----------
* <version> <date> <author> <desc>
* Revision 1.0， 2026-1-15, tstc@tst-semi.com
* Example creation
********************************************************************/

#include "../../Includes/Nori_Xvision_API/Nori_Xvision_API.h"
#include "../../Includes/Nori_Xvision_API/Nori_Xvision_FirmwareControl.h"

typedef struct _FIRMWARE_INFO_
{
	unsigned short idVendor;							///< [OUT] \~chinese 设备厂商ID					 \~english Vendor ID
	unsigned short idProduct;							///< [OUT] \~chinese 设备产品ID                  \~english Product ID
	/*
					有效长度(字节)
	字符串名称		Gen56	Gen60
	bcdDevice		4		8
	Manufacturer	32		47
	Product		    32		47
	SerialNumber	32		47
	EXID			16		64
	*/
	unsigned char bcdDevice[MAX_PATH];				///< [OUT] \~chinese 设备版本号                      \~english Device Version (BCD)
	unsigned char iManufacturer[MAX_PATH];				///< [OUT] \~chinese 厂商字符串                  \~english Manufacturer String
	unsigned char iProduct[MAX_PATH];					///< [OUT] \~chinese 产品字符串                  \~english Product String
	unsigned char iSerialNumber[MAX_PATH];				///< [OUT] \~chinese 序列号                      \~english Serial Number
	unsigned char EXID[MAX_PATH];						///< [OUT] \~chinese 用户自定义序列号            \~english User ESN

	unsigned int  FwType;
} FIRMWARE_INFO;

int main(int argc, char* argv[])
{
    uint8_t  *pFwData;
    uint32_t uFwSize;

    FILE *fp = fopen("sf.bin", "rb");
    if (fp == NULL)
    {
        perror("fopen sf.bin");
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
    CHECK_RET(Nori_Xvision_FirmwareGetESN(pFwHandle, src_info.EXID)                     ,"src_info.EXID=%s"             ,src_info.EXID          );

    // ch:修改固件信息 | en:Modify firmware information
    user_info.idVendor = 0x1bcf;
    user_info.idProduct = 0x2d50;
    memcpy(user_info.iManufacturer, "Manufacturer Test", sizeof("Manufacturer Test"));
    memcpy(user_info.iSerialNumber, "SerialNumber Test", sizeof("SerialNumber Test"));
    memcpy(user_info.iProduct, "Product Test", sizeof("Product Test"));
    memcpy(user_info.EXID, "EXID Test", sizeof("EXID Test"));

    CHECK_RET(Nori_Xvision_FirmwareSetVID(pFwHandle, user_info.idVendor)                 ,"user_info.idVendor =0x%04x"    ,user_info.idVendor      );
    CHECK_RET(Nori_Xvision_FirmwareSetPID(pFwHandle, user_info.idProduct)                ,"user_info.idProduct=0x%04x"    ,user_info.idProduct     );		
    CHECK_RET(Nori_Xvision_FirmwareSetManufacturer(pFwHandle, user_info.iManufacturer)   ,"user_info.iManufacturer=%s"    ,user_info.iManufacturer );
    CHECK_RET(Nori_Xvision_FirmwareSetSerialNumber(pFwHandle, user_info.iSerialNumber)   ,"user_info.iSerialNumber=%s"    ,user_info.iSerialNumber );
    CHECK_RET(Nori_Xvision_FirmwareSetProduct(pFwHandle, user_info.iProduct)             ,"user_info.iProduct=%s"         ,user_info.iProduct      );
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
        CHECK_RET(Nori_Xvision_FirmwareGetESN(pFwHandle, new_info.EXID)                     ,"new_info.EXID=%s"             ,new_info.EXID          );
    } while (0);

    uint32_t uUserFwSize;
    BYTE *pUserFwData;
    CHECK_RET(Nori_Xvision_FirmwareGetLen(pFwHandle, 0, &uUserFwSize),"uUserFwSize=%d",uUserFwSize);
    CHECK_RET(Nori_Xvision_FirmwareGetData(pFwHandle, 0, &pUserFwData),"no args");

    FILE *fp_w = fopen("sf_new.bin", "wb");
    if (fp_w == NULL)
    {
        perror("fopen");
        NORI_DEBUG_PRINT("Press Enter to exit.\n");
        getchar();
        return 0;
    }
    else
    {
        fwrite(pUserFwData,1,uUserFwSize,fp_w);
        fclose(fp_w);
    }

    CHECK_RET(Nori_Xvision_FirmwareUnInit(pFwHandle),"no args");

    return 0;
}