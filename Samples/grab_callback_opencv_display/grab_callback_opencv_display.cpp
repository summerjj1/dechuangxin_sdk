/********************************************************************
* Copyright (c) Norigine Technology (ShenZhen)Co.,Ltd
* File          : grab_callback_opencv_display.cpp
* Description   : Example of grab callback opencv display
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
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>
#include <termios.h>
#include <opencv2/opencv.hpp>
#include <new>
#include <vector>
#include <chrono>
#include <map>

#define MAX_COUNT 10
#define WIN_WIDTH 640
#define WIN_HEIGHT 480

using namespace std;
using namespace std::chrono;

//--------------------- 互斥锁 ---------------------
class CMVMutex
{
public:
    CMVMutex() { pthread_mutex_init(&m_Mutex, nullptr); }
    ~CMVMutex() { pthread_mutex_destroy(&m_Mutex); }

    void _Lock() { pthread_mutex_lock(&m_Mutex); }
    void _Unlock() { pthread_mutex_unlock(&m_Mutex); }

private:
    pthread_mutex_t m_Mutex;
};

//--------------------- 队列 ---------------------
typedef struct _stImageNode_
{
    unsigned char* pData;
    uint32_t nFrameLen;
    unsigned int nWidth;
    unsigned int nHeight;
    unsigned int nFrameNum;
    uint32_t nMediaType;
} stImageNode;

class ArrayQueue
{
public:
    ArrayQueue() : size(0), start(0), end(0), Queue(nullptr), Qlen(0) { pthread_mutex_init(&m_Mutex, nullptr); }
    ~ArrayQueue()
    {
        pthread_mutex_lock(&m_Mutex);
        for (int i = 0; i < Qlen; i++)
        {
            if (Queue[i].pData) free(Queue[i].pData);
        }
        delete[] Queue;
        pthread_mutex_unlock(&m_Mutex);
        pthread_mutex_destroy(&m_Mutex);
    }

    int Init(int nBufCount, uint64_t DefaultImagelen)
    {
        Queue = new (std::nothrow) stImageNode[nBufCount];
        if (!Queue) return -1;
        Qlen = nBufCount;
        for (int i = 0; i < nBufCount; i++)
        {
            Queue[i].nFrameNum = 0;
            Queue[i].nWidth = 0;
            Queue[i].nHeight = 0;
            Queue[i].nFrameLen = 0;
            Queue[i].pData = (unsigned char*)malloc(DefaultImagelen);
            if (!Queue[i].pData) return -1;
            Queue[i].nMediaType = 0;
        }
        return 0;
    }

    int push(int nFrameNum, int nWidth, int nHeight, unsigned char* pData, uint64_t nFrameLen, uint32_t nMediaType)
    {
        pthread_mutex_lock(&m_Mutex);
        if (size == Qlen)
        {
            // 队列满：覆盖最旧帧（前进 start）
            start = (start + 1) % Qlen;
            size--;
            // 继续插入（相当于丢弃最旧）
        }

        size++;
        Queue[end].nFrameNum = nFrameNum;
        Queue[end].nWidth = nWidth;
        Queue[end].nHeight = nHeight;
        Queue[end].nFrameLen = nFrameLen;
        Queue[end].nMediaType = nMediaType;
        if (pData && Queue[end].pData)
            memcpy(Queue[end].pData, pData, nFrameLen);
        end = (end + 1) % Qlen;
        pthread_mutex_unlock(&m_Mutex);
        return 0;
    }


    int poll(int& nFrameNum, int& nWidth, int& nHeight, unsigned char* pData, uint32_t& nFrameLen, uint32_t& nMediaType)
    {
        pthread_mutex_lock(&m_Mutex);
        if (size == 0)
        {
            pthread_mutex_unlock(&m_Mutex);
            return -1;
        }

        nFrameNum = Queue[start].nFrameNum;
        nWidth = Queue[start].nWidth;
        nHeight = Queue[start].nHeight;
        nFrameLen = Queue[start].nFrameLen;
        nMediaType = Queue[start].nMediaType;
        if (pData && Queue[start].pData)
            memcpy(pData, Queue[start].pData, nFrameLen);
        size--;
        start = (start + 1) % Qlen;
        pthread_mutex_unlock(&m_Mutex);
        return 0;
    }

private:
    stImageNode* Queue;
    int size;
    int start;
    int end;
    int Qlen;
    pthread_mutex_t m_Mutex;
};

//--------------------- 全局变量 ---------------------
vector<ArrayQueue*> m_queues;   // 每个设备单独队列
vector<uint32_t> m_nImageSizes; // 每个设备图像大小
volatile bool g_bExit = false;
vector<uint32_t> g_frame_index;

//--------------------- 捕获帧率统计 ---------------------
struct FrameRateInfo
{
    int count = 0;
    double fps = 0.0;
    high_resolution_clock::time_point last_time = high_resolution_clock::now();
};
vector<FrameRateInfo> capture_fps;

//--------------------- 回调函数 ---------------------
uint32_t pCall_Back_Frame(PVOID psize, FRAME_BUFFER_DATA* pFrame, PVOID Arg)
{
    int dev_id = (int)(uintptr_t)Arg;
    if (dev_id >= m_queues.size()) return 0;

    m_queues[dev_id]->push(g_frame_index[dev_id],
        pFrame->PixFormat.u_Width,
        pFrame->PixFormat.u_Height,
        (unsigned char*)pFrame->pBufAddr,
        pFrame->buff_Length,
        pFrame->PixFormat.u_Format);

    g_frame_index[dev_id]++;

    // 捕获帧率
    capture_fps[dev_id].count++;
    auto now = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(now - capture_fps[dev_id].last_time).count();
    if (duration >= 1000)
    {
        capture_fps[dev_id].fps = capture_fps[dev_id].count * 1000.0 / duration;
        capture_fps[dev_id].count = 0;
        capture_fps[dev_id].last_time = now;
    }

    return 0;
}

//--------------------- 显示线程 ---------------------
void* DisplayThread(void* arg)
{
    int dev_id = (int)(uintptr_t)arg;
    unsigned char* pOutData = (unsigned char*)malloc(m_nImageSizes[dev_id]);
    if (!pOutData) return nullptr;

    std::string win_name = "Device_" + std::to_string(dev_id);
    cv::namedWindow(win_name, cv::WINDOW_AUTOSIZE);

    auto last_time = high_resolution_clock::now();
    int refresh_count = 0;
    double refresh_fps = 0.0;

    while (!g_bExit)
    {
        int nWidth = 0, nHeight = 0, nFrameNum = 0;
        uint32_t nFrameLen = 0, nMediaType = 0;

        if (m_queues[dev_id]->poll(nFrameNum, nWidth, nHeight, pOutData, nFrameLen, nMediaType) != 0)
        {
            usleep(2 * 1000);
            continue;
        }

        cv::Mat frame;
        std::string fmt_str;
        switch (nMediaType)
        {
        case VIDEO_MEDIA_TYPE_MJPG:
            frame = cv::imdecode(cv::Mat(1, nFrameLen, CV_8UC1, pOutData), cv::IMREAD_COLOR);
            fmt_str = "MJPG";
            break;
        case VIDEO_MEDIA_TYPE_YUYV:
            frame = cv::Mat(nHeight, nWidth, CV_8UC2, pOutData);
            cv::cvtColor(frame, frame, cv::COLOR_YUV2BGR_YUY2);
            fmt_str = "YUY2";
            break;
        default:
           frame = cv::imdecode(cv::Mat(1, nFrameLen, CV_8UC1, pOutData), cv::IMREAD_COLOR);
            fmt_str = "MJPG";
            break;
        }

        if (!frame.empty())
        {
            cv::Mat matResized;
            cv::resize(frame, matResized, cv::Size(WIN_WIDTH, WIN_HEIGHT));

            // 显示刷新帧率
            refresh_count++;
            auto now = high_resolution_clock::now();
            auto duration = duration_cast<milliseconds>(now - last_time).count();
            if (duration >= 1000)
            {
                refresh_fps = refresh_count * 1000.0 / duration;
                refresh_count = 0;
                last_time = now;
            }

            char info_text[256];
            snprintf(info_text, sizeof(info_text),
                    "Format: %s\nResolution: %dx%d\nCapture FPS: %.1f\nDisplay FPS: %.1f",
                    fmt_str.c_str(), nWidth, nHeight,
                    capture_fps[dev_id].fps, refresh_fps);

            // 分行显示
            int base_x = 10;
            int base_y = 30;
            int line_height = 25;  // 每行文字的间距
            double font_scale = 0.7;

            std::istringstream iss(info_text);
            std::string line;
            int i = 0;

            while (std::getline(iss, line)) {
                cv::putText(matResized, line,
                            cv::Point(base_x, base_y + i * line_height),
                            cv::FONT_HERSHEY_SIMPLEX, font_scale,
                            cv::Scalar(0, 255, 0), 2);
                i++;
            }


            cv::imshow(win_name, matResized);
            cv::waitKey(1);
        }
    }

    free(pOutData);
    return nullptr;
}

//--------------------- Main ---------------------
int main()
{
    uint32_t uDeviceNum = 0;
    uint32_t ret;
    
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

    m_queues.resize(uDeviceNum);
    m_nImageSizes.resize(uDeviceNum);
    g_frame_index.resize(uDeviceNum, 0);
    capture_fps.resize(uDeviceNum);

    // 初始化队列和图像大小
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        VIDEO_INFO info_default;
        CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(i, 0, &info_default),
                "i=%d, info_default=[%c%c%c%c %dx%d %.1f]",
                i,
                (char)(info_default.u_Format >> 0),
                (char)(info_default.u_Format >> 8),
                (char)(info_default.u_Format >> 16),
                (char)(info_default.u_Format >> 24),
                info_default.u_Width,
                info_default.u_Height,
                info_default.f_Fps);

        m_nImageSizes[i] = info_default.u_Width * info_default.u_Height * 3;
        m_queues[i] = new ArrayQueue();
        if (!m_queues[i] || m_queues[i]->Init(MAX_COUNT, m_nImageSizes[i]) != 0)
        {
            NORI_DEBUG_PRINT("Queue init failed for device %d\n", i);
            return 0;
        }
    }

    // 创建显示线程
    vector<pthread_t> threads(uDeviceNum);
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        pthread_create(&threads[i], nullptr, DisplayThread, (void*)(uintptr_t)i);
    }

    // 初始化视频回调
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        VIDEO_INFO info_default;
        CHECK_RET(Nori_Xvision_GetDeviceVideoInfo(i, 0, &info_default),
                "i=%d, info_default=[%c%c%c%c %dx%d %.1f]",
                i,
                (char)(info_default.u_Format >> 0),
                (char)(info_default.u_Format >> 8),
                (char)(info_default.u_Format >> 16),
                (char)(info_default.u_Format >> 24),
                info_default.u_Width,
                info_default.u_Height,
                info_default.f_Fps);

    VIDEO_INFO user_video_info = info_default;
	CHECK_RET(Nori_Xvision_DeviceVideoInit(i, user_video_info),
                "i=%d, user_video_info=[%c%c%c%c %dx%d %.1f]",
                i,
                (char)(user_video_info.u_Format >> 0),
                (char)(user_video_info.u_Format >> 8),
                (char)(user_video_info.u_Format >> 16),
                (char)(user_video_info.u_Format >> 24),
                user_video_info.u_Width,
                user_video_info.u_Height,
                user_video_info.f_Fps);

    CHECK_RET(Nori_Xvision_VideoCallBack(i,pCall_Back_Frame,(PVOID)(uintptr_t)i),
            "i=%d",
            i);
            
    E_TRIGGER_MODE trigger_mode;
    CHECK_RET(Nori_Xvision_GetTriggerMode(i,&trigger_mode),
            "i=%d, trigger_mode=%d",
            i,trigger_mode);
    if(trigger_mode != NON_TRIIGER_MODE)
    {
            trigger_mode = NON_TRIIGER_MODE;
            CHECK_RET(Nori_Xvision_SetTriggerMode(i,trigger_mode),
                        "i=%d, trigger_mode=%d",
                        i,trigger_mode);

    }

    CHECK_RET(Nori_Xvision_VideoStart(i),
                "i=%d",
                i);
    }

    NORI_DEBUG_PRINT("Press any key to stop stream.\n");
    getchar();

    g_bExit = true;

    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        pthread_join(threads[i], nullptr);
    }

    // 停止视频并释放资源
    for (uint32_t i = 0; i < uDeviceNum; i++)
    {
        CHECK_RET(Nori_Xvision_VideoStop(i),
                    "i=%d",
                    i);

        CHECK_RET(Nori_Xvision_DeviceVideoUnInit(i),
                    "i=%d",
                    i);
        delete m_queues[i];
        m_queues[i] = nullptr;
    }

    CHECK_RET(Nori_Xvision_UnInit(),"no args");

    return 0;
}
