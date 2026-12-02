/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : grab_callback.cpp
* Description   : Example of grab callback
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
#include <termios.h>
#include <cctype>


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

void setStdinEcho(bool enable)
{
    struct termios tty;
    tcgetattr(STDIN_FILENO, &tty);
    if (!enable)
        tty.c_lflag &= ~ECHO;
    else
        tty.c_lflag |= ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &tty);
}

bool ReadHex8Masked(uint8_t out[8])
{
    int byteIndex = 0;
    int nibble = -1; // -1 表示还没输入高 4 位

    // 不关闭回显（明文显示）
    // setStdinEcho(false);

    while (byteIndex < 8)
    {
        int ch = getchar();

        // Linux 下回车是 '\n'
        if (ch == '\n')
        {
            if (byteIndex == 8)
            {
                putchar('\n');
                setStdinEcho(true);
                return true;
            }
            else
                continue;
        }

        // 退格（Linux 下退格可能是 127）
        if (ch == 127 || ch == '\b')
        {
            if (nibble == -1 && byteIndex > 0)
            {
                byteIndex--;
                nibble = 0;
                printf("\b \b\b \b");
            }
            else if (nibble != -1)
            {
                nibble = -1;
                printf("\b \b");
            }
            fflush(stdout);
            continue;
        }

        // 空格：只作为分隔符
        if (ch == ' ')
        {
            if (nibble == -1)
                putchar(' ');
            fflush(stdout);
            continue;
        }

        // 16 进制字符判断
        if (!isxdigit(ch))
            continue;

        int value;
        if (ch >= '0' && ch <= '9') value = ch - '0';
        else if (ch >= 'a' && ch <= 'f') value = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'F') value = ch - 'A' + 10;
        else continue;

        if (nibble == -1)
        {
            out[byteIndex] = (uint8_t)(value << 4);
            nibble = 0;
            //putchar('*');
            putchar(ch);   // ← 明文显示
        }
        else
        {
            out[byteIndex] |= (uint8_t)value;
            nibble = -1;
            byteIndex++;
            //putchar('*');
            putchar(ch);   // ← 明文显示
        }
        fflush(stdout);
    }

    putchar('\n');
    setStdinEcho(true);
    return true;
}

void* WorkThread(void* pUser)
{
	int uDeviceID = (intptr_t)pUser;

	FRAME_BUFFER_DATA *pFrame = nullptr;

	while (true)
	{
		pFrame = Nori_Xvision_GetFrameBuff(uDeviceID, 1, 2000);
		if (pFrame != NULL)
		{
            NORI_DEBUG_PRINT("\r\033[2K");
			NORI_DEBUG_PRINT("Width:%d Hight:%d fps:%.1f pFrame->u_FrameNum:%d pFrame->u_FrameLen:%d \r",
            pFrame->PixFormat.u_Width,
            pFrame->PixFormat.u_Height, 
            pFrame->PixFormat.f_Fps, 
            pFrame->index, 
            pFrame->buff_Length);

#ifdef Capture_Save
			char filename[128] = { 0 };

			switch (pFrame->PixFormat.u_Format)
			{
			case VIDEO_MEDIA_TYPE_MJPG:
				snprintf(filename, 128, "./Capture/%u_%dX%d.jpg", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;
			case VIDEO_MEDIA_TYPE_YUYV:
				snprintf(filename, 128, "./Capture/%u_%dX%d.yuv", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;
			default:
				snprintf(filename, 128, "./Capture/%u_%dX%d.jpg", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
				break;
			}

            FILE* fs = fopen(filename, "wb+");
            if (fs != NULL)
            {

                fwrite(pFrame->pBufAddr, 1, pFrame->buff_Length, fs);

                fclose(fs);
            }

            if(pFrame->PixFormat.u_Format == VIDEO_MEDIA_TYPE_YUYV)
            {
                snprintf(filename, 128, "./Capture/%u_%dX%d.bmp", pFrame->index, pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
                uint8_t* out_bgr = new uint8_t[pFrame->PixFormat.u_Width*pFrame->PixFormat.u_Height*3];
                uint8_t* yuyv = static_cast<uint8_t*>(pFrame->pBufAddr);
                Nori_Xvision_YuyvToBGR24(yuyv, out_bgr,pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height);
                Nori_Xvision_SaveBGR24ToBMP(filename,out_bgr,pFrame->PixFormat.u_Width, pFrame->PixFormat.u_Height,true);
                delete[] out_bgr;
            }
            
			
#endif // Capture_Save	

			Nori_Xvision_FreeFrameBuff(uDeviceID, pFrame);

		}

		if (g_bExit)
		{
			break;
		}
	}
	return 0;
}

void user_set()
{
    char buf[16];
    char* endptr = NULL;

    NORI_DEBUG_PRINT("Please input the device ID to operate (0 ~ %u): ", g_DeviceNum - 1);
    if (!fgets(buf, sizeof(buf), stdin)) {
        NORI_DEBUG_PRINT("Input error!\n");
        return ;
    }

    // 转换为数字
    g_target_device.device_id = strtoul(buf, &endptr, 10);

    // 检查是否有非数字字符或超出范围
    if (endptr == buf || *endptr != '\n' || g_target_device.device_id >= g_DeviceNum) {
        NORI_DEBUG_PRINT("Invalid device ID! Exiting.\n");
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


    g_target_device.trigger_mode = NON_TRIIGER_MODE;
    CHECK_RET(Nori_Xvision_SetTriggerMode(g_target_device.device_id,g_target_device.trigger_mode),
                "g_target_device.device_id=%d, g_target_device.trigger_mode=%d",
                g_target_device.device_id,g_target_device.trigger_mode);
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

   uint8_t Device_Check[8] = {0};
   uint32_t Len =8;
    printf("请输入 8 个字节（16进制，空格分隔）：\n");

   if (ReadHex8Masked(Device_Check))
   {
      // printf("输入完成：\n");
      // for (int i = 0; i < 8; i++)
	 // printf("%02X ", Device_Check[i]);
       printf("\n");
    }

    uint32_t ret = Nori_Xvision_DeviceCheck(g_target_device.device_id,Device_Check,Len);
    if(ret==NORI_OK)
    {
	printf("Nori_Xvision_DeviceCheck return:0x%X\n",ret);
    }
    else
    {
		printf("Nori_Xvision_DeviceCheck return:0x%X\n",ret);


		CHECK_RET(Nori_Xvision_DeviceVideoUnInit(g_target_device.device_id),
			    "i=%d",
			    g_target_device.device_id);

		CHECK_RET(Nori_Xvision_UnInit(),"no args");
		return 0;
    }

    CHECK_RET(Nori_Xvision_VideoStart(g_target_device.device_id),
                "g_target_device.device_id=%d",
                g_target_device.device_id);

    pthread_t thread_id;
    pthread_create(&thread_id, NULL, WorkThread, (void*)(uintptr_t)g_target_device.device_id);    

    NORI_DEBUG_PRINT("Press a key to stop stream.\n");

    int c;
    while ((c = getchar()) != '\n' && c != EOF); // 清空缓冲区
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
