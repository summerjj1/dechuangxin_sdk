/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_user_data_control.cpp
* Description   : Example of device user data control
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

#define LOOP_COUNT 10
double timespec_to_ms(struct timespec *start, struct timespec *end) {
    return (end->tv_sec - start->tv_sec) * 1000.0 +
           (end->tv_nsec - start->tv_nsec) / 1e6;
}

int main()
{
    uint32_t uDeviceNum;
    uint32_t uCurrentDeviceID;
    BYTE	UserDataWrite[0x1000] = {0};
	BYTE	UserDataRead[0x1000] = {0};
    double total_set = 0.0, total_get = 0.0;

    struct timespec t1, t2;

   CHECK_RET(Nori_Xvision_Init(NORI_USB_DEVICE , &uDeviceNum),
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

    for (int i = 0; i < LOOP_COUNT; i++) {
        memset(UserDataWrite, i%255, 0x1000);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        CHECK_RET(Nori_Xvision_SetUserData(uCurrentDeviceID, 0, UserDataWrite),
                    "uCurrentDeviceID=%d, UserDataWrite=%d",
                    uCurrentDeviceID,UserDataWrite[0]);
        clock_gettime(CLOCK_MONOTONIC, &t2);
        double elapsed = timespec_to_ms(&t1, &t2);
        total_set += elapsed;

        clock_gettime(CLOCK_MONOTONIC, &t1);
        CHECK_RET(Nori_Xvision_GetUserData(uCurrentDeviceID, 0, UserDataRead),
                    "uCurrentDeviceID=%d, UserDataRead=%d",
                    uCurrentDeviceID,UserDataRead[0]);
        clock_gettime(CLOCK_MONOTONIC, &t2);
        elapsed = timespec_to_ms(&t1, &t2);
        total_get += elapsed;

        for (size_t j = 0; j < 0x1000; j++)
        {
            /* code */
            if(UserDataRead[j] != UserDataWrite[j]){
                NORI_DEBUG_PRINT("UserDataRead[%ld] != UserDataWrite[%ld],%d != %d\n",j,j,UserDataRead[j] , UserDataWrite[j]);
                CHECK_RET(Nori_Xvision_UnInit(),"no args");
                NORI_DEBUG_PRINT("Press a key to exit.\n");
                getchar();
                return 0;
            }
                
        }

    }
    printf("Nori_Xvision_SetUserData average elapsed = %.3f ms\n",
           total_set / LOOP_COUNT);
    printf("Nori_Xvision_GetUserData average elapsed = %.3f ms\n",
           total_get / LOOP_COUNT);

    CHECK_RET(Nori_Xvision_UnInit(),"no args");

    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}
