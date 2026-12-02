/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : grab_asynchronous.cpp
* Description   : Example of grab asynchronous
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
#include <new> 

#define Capture_Save 
uint32_t g_frame_index = 0;

using namespace std;

class CMVMutex
{
public:
    CMVMutex()
    {
        pthread_mutex_init(&m_Mutex, nullptr);
    }

    ~CMVMutex()
    {
        pthread_mutex_destroy(&m_Mutex);
    }

    void _Lock()
    {
        pthread_mutex_lock(&m_Mutex);
    }

    void _Unlock()
    {
        pthread_mutex_unlock(&m_Mutex);
    }

private:
    pthread_mutex_t m_Mutex;
};

bool g_bExit = false;  //线程结束标记
#define Max_Count 5       //队列 缓冲区个数； 根据实际情况调节
uint32_t m_nImageSize = 0;    // 图像大小
CMVMutex *g_mutex = NULL;  //互斥锁

typedef struct _stImageNode_
{
	unsigned char* pData;
	uint32_t  nFrameLen;

	unsigned int nWidth;
	unsigned int nHeight;
	unsigned int nFrameNum;

	uint32_t	nMediaType;

}stImageNode;

class ArrayQueue
{
public:
	ArrayQueue()
	{
		this->size = 0;
		this->start = 0;
		this->end = 0;
		this->Queue = NULL;
		this->Qlen = 0;
	}


	~ArrayQueue()
	{
		g_mutex->_Lock();

		for (int i = 0; i < Qlen; i++)
		{
			Queue[i].nFrameNum = 0;
			Queue[i].nHeight = 0;
			Queue[i].nWidth = 0;
			Queue[i].nFrameLen = 0;
			if (Queue[i].pData)
			{
				free(Queue[i].pData);
				Queue[i].pData = NULL;
			}

			NORI_DEBUG_PRINT(" free ArrayQueue [%d] !\r\n", i);
		}

		delete[]Queue;
		Queue = NULL;

		size = 0;
		start = 0;
		end = 0;

		g_mutex->_Unlock();

	}

	// 队列初始化
	int Init(int nBufCount, uint64_t DefaultImagelen)
	{
		int nRet = 0;

		this->Queue = new (std::nothrow)stImageNode[nBufCount];
		if (this->Queue == NULL)
		{
			return  -1;
		}
		this->Qlen = nBufCount;


		for (int i = 0; i < nBufCount; i++)
		{
			Queue[i].nFrameNum = 0;
			Queue[i].nHeight = 0;
			Queue[i].nWidth = 0;
			Queue[i].nFrameLen = 0;
			Queue[i].pData = (unsigned char*)malloc(DefaultImagelen);
			Queue[i].nMediaType = 0;
			if (NULL == Queue[i].pData)
			{
				return  -1;
			}
		}

		return 0;

	}

	// 数据放入队列
	int push(int nFrameNum, int nWidth, int nHeight, unsigned char *pData, uint64_t nFrameLen, uint32_t nMediaType)
	{
		g_mutex->_Lock();

		if (size == Qlen)
		{
			g_mutex->_Unlock();
			return -1;
		}


		size++;
		Queue[end].nFrameNum = nFrameNum;
		Queue[end].nHeight = nHeight;
		Queue[end].nWidth = nWidth;
		Queue[end].nFrameLen = nFrameLen;
		Queue[end].nMediaType = nMediaType;

		if (NULL != Queue[end].pData  && NULL != pData)
		{
			memcpy(Queue[end].pData, pData, nFrameLen);
		}

		end = end == Qlen - 1 ? 0 : end + 1;
		g_mutex->_Unlock();

		return 0;
	}

	// 数据从队列中取出
	int  poll(int &nFrameNum, int &nHeight, int &nWidth, unsigned char *pData, uint32_t &nFrameLen, uint32_t &nMediaType)
	{

		g_mutex->_Lock();

		if (size == 0)
		{
			g_mutex->_Unlock();
			return -1;
		}


		nFrameNum = Queue[start].nFrameNum;
		nHeight = Queue[start].nHeight;
		nWidth = Queue[start].nWidth;
		nFrameLen = Queue[start].nFrameLen;
		nMediaType = Queue[start].nMediaType;

		if (NULL != pData && NULL != Queue[start].pData)
		{
			memcpy(pData, Queue[start].pData, nFrameLen);
		}

		size--;
		start = start == Qlen - 1 ? 0 : start + 1;

		g_mutex->_Unlock();


		return 0;
	}


private:
	stImageNode *Queue;
	int size;
	int start;
	int end;
	int Qlen;
};

ArrayQueue * m_queue = NULL;      //线程通信队列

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

    int nRet = NORI_OK;
	nRet = m_queue->push(g_frame_index, 
                    pFrame->PixFormat.u_Width, 
                    pFrame->PixFormat.u_Height, 
                    (unsigned char*)pFrame->pBufAddr, 
                    pFrame->buff_Length, 
                    pFrame->PixFormat.u_Format);//固定数组实现队列故是10 9 8 7 6 5 4 3 2 1

	if (NORI_OK != nRet)
	{
		NORI_DEBUG_PRINT("Add Image [%d] to list  failed (full)\r\n", g_frame_index);
	}
	else
	{
		NORI_DEBUG_PRINT("Add Image [%d] to list  success. \r\n", g_frame_index);
	}
	g_frame_index++;

	return 0;
}

void* WorkThread(void* pUser)
{
	int nRet = NORI_OK;

	int nWidth = 0;
	int nHeight = 0;
	uint32_t nFrameLen = 0;
	int nFrameNum = 0;
	uint32_t nMediaType = 0;

	unsigned char *pOutData = (unsigned char *)malloc(m_nImageSize);
	if (NULL == pOutData)
	{
		NORI_DEBUG_PRINT("WorkThread malloc size [%d] failed. \r\n", m_nImageSize);
		return  0;
	}
	NORI_DEBUG_PRINT("WorkThread Begin . \r\n");
	while (true != g_bExit)
	{
		// 变量初始化
		nWidth = 0;
		nHeight = 0;
		nFrameLen = 0;
		nFrameNum = 0;
		nMediaType = 0;

		nRet = m_queue->poll(nFrameNum, nHeight, nWidth, pOutData, nFrameLen, nMediaType);
		if (NORI_OK != nRet)
		{
			//NORI_DEBUG_PRINT("Poll failed, maybe no data. \r\n");
			usleep(2*1000);
			continue;
		}
		else
		{
			NORI_DEBUG_PRINT("Get nWidth [%d] nHeight [%d] nFrameNum [%d]  \r\n", nWidth, nHeight, nFrameNum);

			//根据实际场景需求，对图像进行 处理
#ifdef Capture_Save
			char filename[256] = { 0 };

			switch (nMediaType)
			{
			case VIDEO_MEDIA_TYPE_MJPG:
				snprintf(filename, 256, "./Capture/%u_%dX%d.jpg", nFrameNum, nWidth, nHeight);
				break;
			case VIDEO_MEDIA_TYPE_YUYV:
				snprintf(filename, 256, "./Capture/%u_%dX%d.yuv", nFrameNum, nWidth, nHeight);
				break;
			default:
				snprintf(filename, 256, "./Capture/%u_%dX%d.jpg", nFrameNum, nWidth, nHeight);
				break;
			}
			FILE* fs = fopen(filename, "wb+");
			if (fs != NULL)
			{

				fwrite(pOutData, 1, nFrameLen, fs);

				fclose(fs);
			}
#endif // Capture_Save	
		}
	}

	NORI_DEBUG_PRINT("WorkThread exit . \r\n");

	if (pOutData)
	{
		free(pOutData);
		pOutData = NULL;
	}

	return 0;
}

int main()
{
    uint32_t uDeviceNum,ret;
    uint32_t uCurrentDeviceID;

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

    VIDEO_INFO info_default;

	CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(uCurrentDeviceID, 0, &info_default),
                "uCurrentDeviceID=%d, info_default=[%c%c%c%c %dx%d %.1f]",
                uCurrentDeviceID,
                (char)(info_default.u_Format >> 0),
                (char)(info_default.u_Format >> 8),
                (char)(info_default.u_Format >> 16),
                (char)(info_default.u_Format >> 24),
                info_default.u_Width,
                info_default.u_Height,
                info_default.f_Fps);

    VIDEO_INFO user_video_info = info_default;

    m_nImageSize = user_video_info.u_Width*user_video_info.u_Height * 2;

    g_mutex = new (std::nothrow)CMVMutex();  //互斥锁
	if (g_mutex == NULL)
	{
		NORI_DEBUG_PRINT("g_mutex is null! \n");
		return 0;
	}

    //初始化队列
	m_queue = new (std::nothrow)ArrayQueue();
	if (m_queue == NULL)
	{
		NORI_DEBUG_PRINT("m_queue is null! \n");
		return 0;
	}
	ret = m_queue->Init(Max_Count, m_nImageSize);
	if (NORI_OK != ret)
	{
		NORI_DEBUG_PRINT("ArrayQueue init fail! nRet [0x%x]\n", ret);
		return 0;
	}
    pthread_t thread_id;
    pthread_create(&thread_id, NULL, WorkThread, (void*)(uintptr_t)uCurrentDeviceID);

	CHECK_RET(Nori_Xvision_DeviceVideoInit(uCurrentDeviceID, user_video_info),
                "uCurrentDeviceID=%d, user_video_info=[%c%c%c%c %dx%d %.1f]",
                uCurrentDeviceID,
                (char)(user_video_info.u_Format >> 0),
                (char)(user_video_info.u_Format >> 8),
                (char)(user_video_info.u_Format >> 16),
                (char)(user_video_info.u_Format >> 24),
                user_video_info.u_Width,
                user_video_info.u_Height,
                user_video_info.f_Fps);

	CHECK_RET(Nori_Xvision_VideoCallBack(uCurrentDeviceID,pCall_Back_Frame,(PVOID)(uintptr_t)uCurrentDeviceID),
            "uCurrentDeviceID=%d",
            uCurrentDeviceID);
	
	E_TRIGGER_MODE trigger_mode;
    CHECK_RET(Nori_Xvision_GetTriggerMode(uCurrentDeviceID,&trigger_mode),
            "uCurrentDeviceID=%d, trigger_mode=%d",
            uCurrentDeviceID,trigger_mode);
    if(trigger_mode != NON_TRIIGER_MODE)
    {
            trigger_mode = NON_TRIIGER_MODE;
            CHECK_RET(Nori_Xvision_SetTriggerMode(uCurrentDeviceID,trigger_mode),
                        "uCurrentDeviceID=%d, trigger_mode=%d",
                        uCurrentDeviceID,trigger_mode);

    }

    CHECK_RET(Nori_Xvision_VideoStart(uCurrentDeviceID),
                "uCurrentDeviceID=%d",
                uCurrentDeviceID);


    NORI_DEBUG_PRINT("Press a key to stop stream.\n");
    WaitForKeyPress();

    g_bExit = true;
    void* thread_ret;
    pthread_join(thread_id, &thread_ret); // 等待线程结束
    NORI_DEBUG_PRINT("WorkThread return %d\n",(int)(uintptr_t)thread_ret);

    CHECK_RET(Nori_Xvision_VideoStop(uCurrentDeviceID),
                "uCurrentDeviceID=%d",
                uCurrentDeviceID);

    CHECK_RET(Nori_Xvision_DeviceVideoUnInit(uCurrentDeviceID),
                "uCurrentDeviceID=%d",
                uCurrentDeviceID);

    if (m_queue)
	{
		delete m_queue;
		m_queue = NULL;
	}

    if (g_mutex)
	{
		delete g_mutex;
		g_mutex = NULL;
	}

	CHECK_RET(Nori_Xvision_UnInit(),"no args");
	
    NORI_DEBUG_PRINT("Press a key to exit.\n");
    getchar();

    return 0;
}
