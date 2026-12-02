/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_gpio_control.cpp
* Description   : Example of gpio control
* Version       : 1.0
* Date          : 2025-11-12
* Author        : tstc@tst-semi.com
* ---------- Revision History ----------
* <version> <date> <author> <desc>
* Revision 1.0， 2025-11-12, tstc@tst-semi.com
* Example creation
* Revision 1.1, 2025-11-26, optimized
* Improved input validation and error handling
********************************************************************/

#include "../../Includes/Nori_Xvision_API/Nori_Xvision_API.h"
#include <errno.h>
#include <ctype.h>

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

/**
 * @brief Parse device ID from user input with validation
 * @param buf Input buffer
 * @param max_device_id Maximum valid device ID
 * @param out_device_id Pointer to store parsed device ID
 * @return true if valid, false otherwise
 */
static bool ParseDeviceID(const char *buf, uint32_t max_device_id, uint32_t *out_device_id)
{
    if (!buf || !out_device_id) return false;

    // Skip leading whitespace
    const char *p = buf;
    while (isspace((unsigned char)*p)) ++p;

    // Check if empty after stripping whitespace
    if (*p == '\0') return false;

    // Parse number
    char *endptr = NULL;
    errno = 0;
    unsigned long val = strtoul(p, &endptr, 10);

    // Skip trailing whitespace
    while (isspace((unsigned char)*endptr)) ++endptr;

    // Validate parse result
    if (endptr == p || *endptr != '\0' || errno != 0) {
        return false;
    }

    // Check range
    if (val > max_device_id) {
        return false;
    }

    *out_device_id = (uint32_t)val;
    return true;
}

int main()
{
    uint32_t uDeviceNum = 0;
    uint32_t uCurrentDeviceID = 0;
    E_GPIO_ID IO_ID = GPIO_PIN7;
    IO_CONTORL IoControl = { OUTPUT_MODE, HIGH };
    uint32_t ret = NORI_OK;

    // Initialize device
    ret = Nori_Xvision_Init(NORI_USB_DEVICE, &uDeviceNum);
    CHECK_RET(ret, "Nori_Xvision_Init failed, uDeviceNum=%d", uDeviceNum);

    if (uDeviceNum == 0)
    {
        NORI_DEBUG_PRINT("No devices found.\n");
        Nori_Xvision_UnInit();
        NORI_DEBUG_PRINT("Press a key to exit.\n");
        getchar();
        return 0;
    }

    // Print device and version information
    PrintDeviceInfo(uDeviceNum);
    PrintVersionInfo(uDeviceNum);

    // Get device ID from user
    NORI_DEBUG_PRINT("\nPlease input the device ID to operate (0 ~ %u): ", uDeviceNum - 1);
    fflush(stdout);

    char buf[64];
    if (!fgets(buf, sizeof(buf), stdin)) {
        NORI_DEBUG_PRINT("Input error or EOF reached!\n");
        Nori_Xvision_UnInit();
        return 1;
    }

    // Validate and parse device ID
    if (!ParseDeviceID(buf, uDeviceNum - 1, &uCurrentDeviceID)) {
        NORI_DEBUG_PRINT("Invalid device ID! Please enter a number between 0 and %u.\n", uDeviceNum - 1);
        Nori_Xvision_UnInit();
        return 1;
    }

    // Set GPIO control
    NORI_DEBUG_PRINT("\nSetting GPIO on Device[%u]: mode=%d, level=%d\n", 
                     uCurrentDeviceID, IoControl.gpio_mode, IoControl.gpio_level);

    ret = Nori_Xvision_SetIO(uCurrentDeviceID, IO_ID, IoControl);
    if (ret != NORI_OK) {
        NORI_DEBUG_PRINT("Failed to set IO: ret=0x%08x\n", ret);
        Nori_Xvision_UnInit();
        return 1;
    }

    NORI_DEBUG_PRINT("GPIO control successful!\n");

    // Cleanup
    ret = Nori_Xvision_UnInit();
    if (ret != NORI_OK) {
        NORI_DEBUG_PRINT("Warning: Nori_Xvision_UnInit failed with code 0x%08x\n", ret);
    }

    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}