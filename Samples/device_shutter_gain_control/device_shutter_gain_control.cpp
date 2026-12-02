/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : device_shutter_gain_control.cpp
* Description   : Example of device shutter gain control
* Version       : 1.0
* Date          : 2025-11-12
* Author        : tstc@tst-semi.com
* ---------- Revision History ----------
* <version> <date> <author> <desc>
* Revision 1.0， 2025-11-12, tstc@tst-semi.com
* Example creation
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
#include <fcntl.h>
#include <errno.h>

#define Capture_Save
bool g_bExit = false;

uint32_t g_DeviceNum;

typedef struct target_device
{
    /* data */
    uint32_t device_id;
    uint32_t video_info_size;
    uint32_t video_info_index;
    VIDEO_INFO video_info;
    E_TRIGGER_MODE trigger_mode;
    uint32_t shutter_value;
    uint32_t gain_value;
}target_device_t;

target_device_t g_target_device;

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

        CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(g_target_device.device_id, i, &info),
                    "i=%d",
                    i);

        NORI_DEBUG_PRINT("Device[%d] format:%c%c%c%c, width:%d, height:%d, fps:%.1f\r\n",
                            g_target_device.device_id,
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
    int ch;
    int oldf;

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);  // 关闭规范模式和回显
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);

    if (ch != EOF)
    {
        ungetc(ch, stdin);
        return 1;
    }

    return 0;
}

void WaitForKeyPress(void)
{
    uint32_t t = 0;
    while (!kbhit())
    {
        usleep(10 * 1000); // 10ms
    }
    getchar(); // 读取按键
}


uint32_t pCall_Back_Frame(PVOID psize,FRAME_BUFFER_DATA* pFrame,PVOID Arg)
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
	uint32_t uCurrentDeviceID = (intptr_t)pUser;
    uint32_t ret;

    do
    {
        /* code */
        int32_t current, flags, step, min, max, def;
        int32_t target;

         /*
        * UVC Exposure Time (Absolute) Control
        * 1 V4L2_CID_EXPOSURE_AUTO          get info
        * 2 V4L2_CID_EXPOSURE_AUTO          Set V4L2_EXPOSURE_MANUAL
        */
		CHECK_RET(Nori_Xvision_GetProcessingUnitControl(uCurrentDeviceID, V4L2_CID_EXPOSURE_AUTO, &current, &flags, &step, &min, &max, &def),
                    "uCurrentDeviceID=%d, current=%d, flags=%d, step=%d, min=%d, max=%d, def=%d",
                    uCurrentDeviceID,current, flags, step, min, max, def);	
		
        if(current != V4L2_EXPOSURE_MANUAL)
        {
            target = V4L2_EXPOSURE_MANUAL;
            CHECK_RET(Nori_Xvision_SetProcessingUnitControl(uCurrentDeviceID, V4L2_CID_EXPOSURE_AUTO, target),
                        "uCurrentDeviceID=%d, target=%d",
                        uCurrentDeviceID,target);	
        }
    } while (0);
    

    while (true)
	{
        //sensor exposure time get set
		uint32_t current_shutter, user_shutter;
		CHECK_RET(Nori_Xvision_GetSensorShutter(uCurrentDeviceID, &current_shutter),
                    "uCurrentDeviceID=%d, current_shutter=%d",
                    uCurrentDeviceID,current_shutter);		

		user_shutter = current_shutter+1;
		CHECK_RET(Nori_Xvision_SetSensorShutter(uCurrentDeviceID, user_shutter),
                    "uCurrentDeviceID=%d, user_shutter=%d",
                    uCurrentDeviceID,user_shutter);		

		//sensor gain get set
		uint32_t current_gain, user_gain, min_gain, max_gain, step_gain;
		CHECK_RET(Nori_Xvision_GetSensorGain(uCurrentDeviceID, &current_gain, &min_gain, &max_gain, &step_gain),
                    "uCurrentDeviceID=%d, gain: current %d, min %d, max %d, step %d",
                    uCurrentDeviceID,current_gain, min_gain, max_gain, step_gain);		
		
		user_gain = current_gain+1;
		CHECK_RET(Nori_Xvision_SetSensorGain(uCurrentDeviceID, user_gain),
                    "uCurrentDeviceID=%d, user_gain=%d",
                    uCurrentDeviceID,user_gain);		
             
		usleep(1000*1000);
		if (g_bExit)
		{
			break;
		}
	}
    return 0;
}

void user_set()
{
    NORI_DEBUG_PRINT("Please input the device ID to operate (0 ~ %u): ", g_DeviceNum - 1);
    char buf[16];
    if (!fgets(buf, sizeof(buf), stdin)) {
        NORI_DEBUG_PRINT("Input error!\n");
        return ;
    }
    // 转换为数字
    char* endptr = NULL;
    g_target_device.device_id = strtoul(buf, &endptr, 10);

    // 检查是否有非数字字符或超出范围
    if (endptr == buf || *endptr != '\n' || g_target_device.device_id >= g_DeviceNum) {
        NORI_DEBUG_PRINT("Invalid device ID! Exiting.\n");
        CHECK_RET(Nori_Xvision_UnInit(),"no args");
        return ;
    }


    PrintVideoInfo();

    NORI_DEBUG_PRINT("Please input the device video index to operate (0 ~ %u): ", g_target_device.video_info_size - 1);
    if (!fgets(buf, sizeof(buf), stdin)) {
        NORI_DEBUG_PRINT("Input error!\n");
        return ;
    }

    g_target_device.video_info_index= strtoul(buf, &endptr, 10);


    CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(g_target_device.device_id, g_target_device.video_info_index, &g_target_device.video_info),
                "g_target_device.device_id=%d,g_target_device.video_info_index=%d ",
                g_target_device.device_id,g_target_device.video_info_index);

    CHECK_RET(Nori_Xvision_DeviceVideoInit(g_target_device.device_id, g_target_device.video_info),
                "g_target_device.device_id=%d, g_target_device.video_info=[%c%c%c%c %dx%d %.1f]",
                g_target_device.device_id,
                (char)(g_target_device.video_info.u_Format >> 0),
                (char)(g_target_device.video_info.u_Format >> 8),
                (char)(g_target_device.video_info.u_Format >> 16),
                (char)(g_target_device.video_info.u_Format >> 24),
                g_target_device.video_info.u_Width,
                g_target_device.video_info.u_Height,
                g_target_device.video_info.f_Fps);
    
    CHECK_RET(Nori_Xvision_VideoCallBack(g_target_device.device_id,pCall_Back_Frame,(PVOID)(uintptr_t)g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    CHECK_RET(Nori_Xvision_GetTriggerMode(g_target_device.device_id,&g_target_device.trigger_mode),
            "g_target_device.device_id=%d, g_target_device.trigger_mode=%d",
            g_target_device.device_id,g_target_device.trigger_mode);
    if(g_target_device.trigger_mode != NON_TRIIGER_MODE)
    {
            g_target_device.trigger_mode = NON_TRIIGER_MODE;
            CHECK_RET(Nori_Xvision_SetTriggerMode(g_target_device.device_id,g_target_device.trigger_mode),
                "g_target_device.device_id=%d, g_target_device.trigger_mode=%d",
                g_target_device.device_id,g_target_device.trigger_mode);
    }
}

int main()
{

    CHECK_RET(Nori_Xvision_Init(NORI_USB_DEVICE , &g_DeviceNum),
                "g_DeviceNum=%d",
                g_DeviceNum);
    if (g_DeviceNum == 0)
    {
        CHECK_RET(Nori_Xvision_UnInit(),"no args");
        NORI_DEBUG_PRINT("Press a key to exit.\n");
        getchar();
        return 0;
    }

    PrintDeviceInfo(g_DeviceNum);

    PrintVersionInfo(g_DeviceNum);    

    user_set();

    CHECK_RET(Nori_Xvision_VideoStart(g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    pthread_t thread_id;
    pthread_create(&thread_id, NULL, WorkThread, (void*)(uintptr_t)g_target_device.device_id);

    NORI_DEBUG_PRINT("Press a key to stop stream.\n");
    WaitForKeyPress();

     g_bExit = true;
    void* thread_ret;
    pthread_join(thread_id, &thread_ret); // 等待线程结束
    NORI_DEBUG_PRINT("WorkThread return %d\n",(int)(uintptr_t)thread_ret);

    CHECK_RET(Nori_Xvision_VideoStop(g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    CHECK_RET(Nori_Xvision_DeviceVideoUnInit(g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    CHECK_RET(Nori_Xvision_UnInit(),"no args");

    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}
