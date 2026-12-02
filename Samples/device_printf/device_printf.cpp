/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_printf.cpp
* Description   : Example of device information acquisition
* Version       : 1.0
* Date          : 2025-11-12
* Author        : tstc@tst-semi.com
* ---------- Revision History ----------
* <version> <date> <author> <desc>
* Revision 1.0， 2025-11-12, tstc@tst-semi.com
* Example creation
********************************************************************/

#include "../../Includes/Nori_Xvision_API/Nori_Xvision_API.h"

void PrintDeviceInfo(uint32_t uDeviceNum)
{
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        DEVICE_INFO DeviceInfo;

        CHECK_RET(Nori_Xvision_GetDeviceInfo(i, &DeviceInfo),"i=%d",i);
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

        CHECK_RET(Nori_Xvision_GetVersion(i, &VersionInfo),"i=%d",i);
        NORI_DEBUG_PRINT("Device[%d] SDKVersion:%s\n",     i, VersionInfo.SDKVersion);
        NORI_DEBUG_PRINT("Device[%d] DeviceType:%s\n",     i, VersionInfo.DeviceType);
        NORI_DEBUG_PRINT("Device[%d] ISPVersion:%s\n",     i, VersionInfo.ISPVersion);
        NORI_DEBUG_PRINT("Device[%d] FPGAVersion:%s\n",    i, VersionInfo.FPGAVersion);
    }
}

void PrintVideoInfo(uint32_t uCurrentDeviceID)
{
    uint32_t Format_Info_Size = 0;

    CHECK_RET(Nori_Xvision_GetDeviceVideoInfoSize(uCurrentDeviceID, &Format_Info_Size),
                "uCurrentDeviceID=%d, Format_Info_Size=%d",
                uCurrentDeviceID,
                Format_Info_Size);

    for (uint32_t i = 0; i < Format_Info_Size; i++)
    {
        VIDEO_INFO info;

        CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(uCurrentDeviceID, i, &info),
                    "i=%d",
                    i);

        NORI_DEBUG_PRINT("Device[%d] format:%c%c%c%c, width:%d, height:%d, fps:%.1f\r\n",
                            uCurrentDeviceID,
                            (char)(info.u_Format >> 0),
                            (char)(info.u_Format >> 8),
                            (char)(info.u_Format >> 16),
                            (char)(info.u_Format >> 24),
                            info.u_Width, info.u_Height, info.f_Fps);
    }
}


int main()
{
    uint32_t uDeviceNum;

    CHECK_RET(Nori_Xvision_Init(NORI_USB_DEVICE , &uDeviceNum),"uDeviceNum=%d",uDeviceNum);
    if (uDeviceNum == 0)
    {
        CHECK_RET(Nori_Xvision_UnInit(),"no args");
        NORI_DEBUG_PRINT("Press a key to exit.\n");
        getchar();
        return 0;
    }

    PrintDeviceInfo(uDeviceNum);

    PrintVersionInfo(uDeviceNum);

    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        PrintVideoInfo(i);
    }

    CHECK_RET(Nori_Xvision_UnInit(),"no args");
    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}
