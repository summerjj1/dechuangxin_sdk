// ...existing code...
/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_command_trigger_control.cpp
* Description   : Example of command triggered control
* Version       : 1.1
* Date          : 2025-11-26
* Author        : optimized
********************************************************************/

#include "../../Includes/Nori_Xvision_API/Nori_Xvision_API.h"

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <termios.h>
#include <errno.h>
#include <ctype.h>
#include <atomic>
#include <time.h>

#define Capture_Save

static std::atomic_bool g_bExit(false);
static uint32_t g_DeviceNum = 0;

typedef struct target_device
{
    uint32_t device_id;
    uint32_t video_info_size;
    uint32_t video_info_index;
    VIDEO_INFO video_info;
    E_TRIGGER_MODE trigger_mode;
    uint32_t shutter_value;
    uint32_t gain_value;
} target_device_t;

static target_device_t g_target_device = {0};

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

void PrintVideoInfo()
{
    CHECK_RET(Nori_Xvision_GetDeviceVideoInfoSize(g_target_device.device_id, &g_target_device.video_info_size),
                "g_target_device.device_id=%d, g_target_device.video_info_size=%d",
                g_target_device.device_id,
                g_target_device.video_info_size);

    for (uint32_t i = 0; i < g_target_device.video_info_size; i++)
    {
        VIDEO_INFO info;
        CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(g_target_device.device_id, i, &info), "i=%d", i);
        NORI_DEBUG_PRINT("Video[%u] format:%c%c%c%c, %dx%d, fps:%.1f\n",
                            i,
                            (char)(info.u_Format >> 0),
                            (char)(info.u_Format >> 8),
                            (char)(info.u_Format >> 16),
                            (char)(info.u_Format >> 24),
                            info.u_Width, info.u_Height, info.f_Fps);
    }
}

static int kbhit(void)
{
    struct termios oldt, newt;
    int oldf;
    int ch;

    if (tcgetattr(STDIN_FILENO, &oldt) != 0) return 0;
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);

    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

void WaitForKeyPress(void)
{
    while (!kbhit() && !g_bExit.load()) {
        struct timespec ts = {0, 100 * 1000000}; // 100ms
        nanosleep(&ts, NULL);
    }
    // consume key if present
    if (kbhit()) getchar();
}

static bool ParseUintInput(const char *buf, uint32_t max_value, uint32_t *out_value)
{
    if (!buf || !out_value) return false;
    const char *p = buf;
    while (isspace((unsigned char)*p)) ++p;
    if (*p == '\0') return false;

    char *endptr = NULL;
    errno = 0;
    unsigned long val = strtoul(p, &endptr, 10);
    while (isspace((unsigned char)*endptr)) ++endptr;

    if (endptr == p || *endptr != '\0' || errno != 0 || val > max_value) return false;
    *out_value = (uint32_t)val;
    return true;
}

uint32_t pCall_Back_Frame(PVOID psize, FRAME_BUFFER_DATA* pFrame, PVOID Arg)
{
   int dev_id = (int)(uintptr_t)Arg;
    NORI_DEBUG_PRINT("\r\033[2K");
    NORI_DEBUG_PRINT("Device[%d] format:%c%c%c%c, width:%d, height:%d, fps:%.1f, frameNum:%d, frameLen:%d \r\n",
                        dev_id,
                        (char)(pFrame->PixFormat.u_Format >> 0),
                        (char)(pFrame->PixFormat.u_Format >> 8),
                        (char)(pFrame->PixFormat.u_Format >> 16),
                        (char)(pFrame->PixFormat.u_Format >> 24),
                        pFrame->PixFormat.u_Width,
                        pFrame->PixFormat.u_Height,
                        pFrame->PixFormat.f_Fps,
                        pFrame->index,
                        pFrame->buff_Length);


#ifdef Capture_Save
			char filename[256] = { 0 };

			switch (pFrame->PixFormat.u_Format)
			{
			case VIDEO_MEDIA_TYPE_MJPG:
				snprintf(filename, 256, "./Capture/%u_%dX%d.jpg", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;
			case VIDEO_MEDIA_TYPE_YUYV:
				snprintf(filename, 256, "./Capture/%u_%dX%d.yuv", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;	
			default:
				snprintf(filename, 256, "./Capture/%u_%dX%d.jpg", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;
			}
			FILE* fs = fopen(filename, "wb+");

			if (fs != NULL)
			{
				
				fwrite(pFrame->pBufAddr, 1, pFrame->buff_Length, fs);

				fclose(fs);
			}
#endif // Capture_Save	
	return 0;
}

void* WorkThread(void* pUser)
{
    uint32_t uCurrentDeviceID = (uintptr_t)pUser;

    while (!g_bExit.load()) {
        CHECK_RET(Nori_Xvision_SetTriggerCommand(uCurrentDeviceID),
                    "uCurrentDeviceID=%d",
                    uCurrentDeviceID);        
        // sleep 1s or break early when exiting
        for (int i = 0; i < 10 && !g_bExit.load(); ++i) usleep(100 * 1000);
    }
    return (void*)(uintptr_t)0;
}

void user_set()
{
    char buf[64];
    uint32_t tmp;

    NORI_DEBUG_PRINT("Please input the device ID to operate (0 ~ %u): ", g_DeviceNum - 1);
    if (!fgets(buf, sizeof(buf), stdin)) { NORI_DEBUG_PRINT("Input error!\n"); return; }
    if (!ParseUintInput(buf, g_DeviceNum - 1, &tmp)) { NORI_DEBUG_PRINT("Invalid device ID!\n"); return; }
    g_target_device.device_id = tmp;

    PrintVideoInfo();

    NORI_DEBUG_PRINT("Please input the device video index to operate (0 ~ %u): ", g_target_device.video_info_size ? g_target_device.video_info_size - 1 : 0);
    if (!fgets(buf, sizeof(buf), stdin)) { NORI_DEBUG_PRINT("Input error!\n"); return; }
    if (!ParseUintInput(buf, g_target_device.video_info_size ? g_target_device.video_info_size - 1 : 0, &tmp)) { NORI_DEBUG_PRINT("Invalid video index!\n"); return; }
    g_target_device.video_info_index = tmp;

    CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(g_target_device.device_id, g_target_device.video_info_index, &g_target_device.video_info),
                "g_target_device.device_id=%d,g_target_device.video_info_index=%d ",
                g_target_device.device_id,g_target_device.video_info_index);

    CHECK_RET(Nori_Xvision_DeviceVideoInit(g_target_device.device_id, g_target_device.video_info),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    CHECK_RET(Nori_Xvision_VideoCallBack(g_target_device.device_id, pCall_Back_Frame, (PVOID)(uintptr_t)g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    g_target_device.trigger_mode = COMMAND_TRIGGER_MODE;
    CHECK_RET(Nori_Xvision_SetTriggerMode(g_target_device.device_id, g_target_device.trigger_mode),
                "g_target_device.device_id=%d", g_target_device.device_id);

    // Ensure manual exposure
    {
        int32_t current, flags, step, min, max, def;
        if (Nori_Xvision_GetProcessingUnitControl(g_target_device.device_id, V4L2_CID_EXPOSURE_AUTO, &current, &flags, &step, &min, &max, &def) == NORI_OK) {
            if (current != V4L2_EXPOSURE_MANUAL) {
                CHECK_RET(Nori_Xvision_SetProcessingUnitControl(g_target_device.device_id, V4L2_CID_EXPOSURE_AUTO, V4L2_EXPOSURE_MANUAL),
                            "set exposure manual fail");
            }
        }
    }

    // Read current shutter/gain (best-effort)
    {
        uint32_t cur_shutter=0, cur_gain=0,min_gain=0,max_gain=0,step_gain=0;
        if (Nori_Xvision_GetSensorShutter(g_target_device.device_id, &cur_shutter) == NORI_OK) NORI_DEBUG_PRINT("Current shutter: %u\n", cur_shutter);
        if (Nori_Xvision_GetSensorGain(g_target_device.device_id, &cur_gain, &min_gain,&max_gain, &step_gain) == NORI_OK){
            NORI_DEBUG_PRINT("gain: current %u, min %u, max %u, step %u\n", cur_gain, min_gain, max_gain, step_gain);
        }
    }

    NORI_DEBUG_PRINT("Please input shutter value: ");
    if (!fgets(buf, sizeof(buf), stdin)) { NORI_DEBUG_PRINT("Input error!\n"); return; }
    if (!ParseUintInput(buf, 0xFFFFFFFFu, &g_target_device.shutter_value)) { NORI_DEBUG_PRINT("Invalid shutter value!\n"); return; }
    CHECK_RET(Nori_Xvision_SetSensorShutter(g_target_device.device_id, g_target_device.shutter_value),
          "device=%u, shutter=%u",
          g_target_device.device_id, g_target_device.shutter_value);

    NORI_DEBUG_PRINT("Please input gain: ");
    if (!fgets(buf, sizeof(buf), stdin)) { NORI_DEBUG_PRINT("Input error!\n"); return; }
    if (!ParseUintInput(buf, 0xFFFFFFFFu, &g_target_device.gain_value)) { NORI_DEBUG_PRINT("Invalid gain value!\n"); return; }
    CHECK_RET(Nori_Xvision_SetSensorGain(g_target_device.device_id, g_target_device.gain_value),
          "device=%u, gain=%u",
          g_target_device.device_id, g_target_device.gain_value);
}

int main()
{
    CHECK_RET(Nori_Xvision_Init(NORI_USB_DEVICE , &g_DeviceNum), "g_DeviceNum=%d", g_DeviceNum);
    if (g_DeviceNum == 0)
    {
        Nori_Xvision_UnInit();
        NORI_DEBUG_PRINT("No device found. Press a key to exit.\n");
        getchar();
        return 0;
    }

    PrintDeviceInfo(g_DeviceNum);
    PrintVersionInfo(g_DeviceNum);

    user_set();

    if (g_target_device.device_id >= g_DeviceNum) {
        NORI_DEBUG_PRINT("Invalid device selected.\n");
        Nori_Xvision_UnInit();
        return 1;
    }

    CHECK_RET(Nori_Xvision_VideoStart(g_target_device.device_id), "g_target_device.device_id=%d", g_target_device.device_id);

    pthread_t thread_id;
    if (pthread_create(&thread_id, NULL, WorkThread, (void*)(uintptr_t)g_target_device.device_id) != 0) {
        NORI_DEBUG_PRINT("Failed to create work thread\n");
        Nori_Xvision_VideoStop(g_target_device.device_id);
        Nori_Xvision_DeviceVideoUnInit(g_target_device.device_id);
        Nori_Xvision_UnInit();
        return 1;
    }

    NORI_DEBUG_PRINT("Press a key to stop stream.\n");
    WaitForKeyPress();

    g_bExit.store(true);
    void* thread_ret;
    pthread_join(thread_id, &thread_ret);

    CHECK_RET(Nori_Xvision_VideoStop(g_target_device.device_id), "g_target_device.device_id=%d", g_target_device.device_id);
    CHECK_RET(Nori_Xvision_DeviceVideoUnInit(g_target_device.device_id), "g_target_device.device_id=%d", g_target_device.device_id);
    CHECK_RET(Nori_Xvision_UnInit(), "uninit");

    NORI_DEBUG_PRINT("Done. Press a key to exit.\n");
    getchar();

    return 0;
}
