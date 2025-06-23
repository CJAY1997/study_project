// RemoteCtrl.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#include "pch.h"
#include "framework.h"
#include "RemoteCtrl.h"
#include "ServerSocket.h"
#include <direct.h>
#include <atlimage.h> //CImage

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
//#pragma comment(linker, "/subsystem:windows /entry:WinMainCRTStartup")
//#pragma comment(linker, "/subsystem:windows /entry:mainCRTStartup")
//#pragma comment(linker, "/subsystem:console /entry:mainCRTStartup")
//#pragma comment(linker, "/subsystem:console /entry:WinMainCRTStartup")

// 唯一的应用程序对象

CWinApp theApp;

using namespace std;
void Dump(BYTE* pData, size_t nSize) {
    std::string strOut;
    for (size_t i = 0; i < nSize; i++) {
        char buf[8] = "";
        if (i > 0 && i % 16 == 0) strOut += "\n";//每隔16个字符加换行符
        snprintf(buf, sizeof(buf), "%02X ", pData[i] & 0xFF);//将pData输出到buffer,按格式化%02X=2位大写十六进制，补零，加空格
        strOut += buf;
    }
    strOut += "\n";
    OutputDebugStringA(strOut.c_str());//Windows API 提供的调试输出函数，用于在 ​调试器​（如 Visual Studio 的“输出窗口”）或 ​调试工具​（如 DebugView）中打印字符串信息
}

int MakeDriverInfo() {//1==>A 2==>B 3==>C... 26==>Z
    std::string result;
    for (int i = 1; i <= 26; i++) {
        if (_chdrive(i) == 0) {//_chdrive()改变change当前驱动器,失败返回0,成功说明驱动存在
            if (result.size() > 0)
                result += ',';
            result += 'A' + i - 1;
        }
    }
	OutputDebugStringA(result.c_str());
    CPacket pack(1, (BYTE*)result.c_str(), result.size());//打包
    Dump((BYTE*)pack.Data(),pack.size());
    //CServerSocket::getInstance()->Send(pack);
    return 0;
}
#include <stdio.h>
#include <io.h>
#include <list>

typedef struct file_info{
    file_info() {
        IsInvalid = FALSE;
        IsDirectory = -1;
        BOOL HasNext = TRUE;
        memset(szFileName, 0, sizeof(szFileName));
    }
    BOOL IsInvalid;//是否有效
    BOOL IsDirectory;//是否为目录 0 否 1 是
    BOOL HasNext;//是否还有后续 0 没有 1有
    char szFileName[256];//文件名
    
}FILEINFO,*PFILEINFO;

int MakeDirectoryInfo() {
    std::string strPath;
    //std::list<FILEINFO> lstFileInfos;
    if (CServerSocket::getInstance()->GetFilePath(strPath)==false) {
        OutputDebugString(_T("当前的命令,不是获取文件列表,命令解析错误!!"));
        return -1;
    }
    if (_chdir(strPath.c_str())!=0) {
        FILEINFO finfo;
        finfo.IsInvalid = TRUE;
        finfo.IsDirectory = TRUE;
        finfo.HasNext = FALSE;
        memcpy(finfo.szFileName, strPath.c_str(), strPath.size());
        //lstFileInfos.push_back(finfo);
        CPacket pack(2,(BYTE*)&finfo,sizeof(finfo));
        CServerSocket::getInstance()->Send(pack);
        OutputDebugString(_T("没有权限,访问目录!!"));
        return -2;
    }
    _finddata_t fdata;
    int hfind = 0;
    if ((hfind=_findfirst("*", &fdata))==-1) {
        OutputDebugString(_T("没有找到任何文件!!"));
        return -3;
    }

    do {
        FILEINFO finfo;
        finfo.IsDirectory = (fdata.attrib&_A_SUBDIR)!=0;
        memcpy(finfo.szFileName, fdata.name, strlen(fdata.name));
        //lstFileInfos.push_back(finfo);
		CPacket pack(2, (BYTE*)&finfo, sizeof(finfo));
		CServerSocket::getInstance()->Send(pack);
    } while (!_findnext(hfind, &fdata));
    //发送信息到控制端
    FILEINFO finfo;
    finfo.HasNext = FALSE;
	CPacket pack(2, (BYTE*)&finfo, sizeof(finfo));
	CServerSocket::getInstance()->Send(pack);
    return 0;
}

int RunFile() {
	std::string strPath;
    CServerSocket::getInstance()->GetFilePath(strPath);
    ShellExecuteA(NULL, NULL, strPath.c_str(), NULL,NULL,SW_SHOWNORMAL);//Windows API 中的一个关键函数，用于 ​执行外部程序、打开文件/文件夹或访问 URL (相当于双击了图标)
	CPacket pack(3, NULL, 0);
	CServerSocket::getInstance()->Send(pack);
    return 0;
}
//#pragma warning(disable:4996)  /fopen sprintf strcpy strstr 会在Linux下报这个警告
int DownloadFile() {
	std::string strPath;
	CServerSocket::getInstance()->GetFilePath(strPath);
    long long data{};
    FILE* pFile = NULL;
    errno_t err = fopen_s(&pFile, strPath.c_str(), "rb");//1.使用fopen的话.属性-C/C++预处理器加上_CRT_SECURE宏 2.#pragma warning(disable:4996)
    if (err != 0 || pFile == NULL) {//打开文件失败则发送空
		CPacket pack(4, (BYTE*)&data, 8);
		CServerSocket::getInstance()->Send(pack);
        return -1;
    }
    if (pFile != NULL) {
		fseek(pFile, 0, SEEK_END);//fseek 函数用于移动文件指针的位置
		data = _ftelli64(pFile);//_ftelli64 函数用于获取当前文件指针的位置，返回值为当前指针到文件开头的字节数。
		CPacket head(4, (BYTE*)&data, 8);
		fseek(pFile, 0, SEEK_SET);// 重置文件指针到开头
		char buffer[1024]{};
		size_t rlen{};
		do {
			rlen = fread(buffer, 1, 1024, pFile);//返回成功读取的数据项数量
			CPacket pack(4, (BYTE*)buffer, rlen);
			CServerSocket::getInstance()->Send(pack);
		} while (rlen >= 1024);
        fclose(pFile);
    }
	CPacket pack(4, NULL, 0);//收到空代表结尾
	CServerSocket::getInstance()->Send(pack);
	return 0;
}

int MouseEvent(){
    MOUSEEV mouse;//可以用枚举优化
    if (CServerSocket::getInstance()->GetMouseEvent(mouse)) {
        DWORD nFlags = 0;
        switch (mouse.nButton) {//为什么用1248,因为二进制代表第1234个比特位
        case 0://左键
            nFlags = 1;
            break;
        case 1://右键
            nFlags = 2;
            break;
        case 2://中键
            nFlags = 4;
            break;
		case 4://没有按键
			nFlags = 8;
			break;
        }
        if (nFlags != 8)SetCursorPos(mouse.ptXY.x, mouse.ptXY.y);
		switch (mouse.nAction) {
		case 0://单击
			nFlags |= 0x10;
			break;
		case 1://双击
			nFlags |= 0x20;
			break;
		case 2://按下
			nFlags |= 0x40;
			break;
		case 3://放开
			nFlags |= 0x80;
			break;
        default:
            break;
		}
        switch (nFlags) {
		case 0x21://左键双击
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, GetMessageExtraInfo());
        case 0x11://左键单击
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());// 鼠标事件的类型,移动的 X 坐标, 移动的 Y 坐标, 滚动量或其他数据(通常为120代表滚动一格), 额外信息,mouse_event() 已被 SendInput() 函数取代，后者提供了更强大的功能和更高的精度,GetMessageExtraInfo()获取额外信息,如win\alt\shift\ctrl键信息等,发送到当前窗口
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, GetMessageExtraInfo());
            break;
		case 0x41://左键按下
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x81://左键放开
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x22://右键双击
			mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, GetMessageExtraInfo());
		case 0x12://右键单击
			mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x42://右键按下
            mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x82://右键放开
            mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x24://中键双击
			mouse_event(MOUSEEVENTF_MIDDLEDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, GetMessageExtraInfo());
		case 0x14://中键单击
			mouse_event(MOUSEEVENTF_MIDDLEDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x44://中键按下
            mouse_event(MOUSEEVENTF_MIDDLEDOWN, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x84://中键放开
            mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x08://单纯的鼠标移动
            mouse_event(MOUSEEVENTF_MOVE, mouse.ptXY.x, mouse.ptXY.y, 0, GetMessageExtraInfo());
			break;
        }
        CPacket pack(4, NULL, 0);
        CServerSocket::getInstance()->Send(pack);
    }
    else {
        OutputDebugString(_T("获取鼠标操作参数失败!!"));
        return -1;
    }
    return 0;
}

int SendScreen() {
    CImage screen;//适合Windows GDI global device interface全局设备接口
    HDC hScreen=::GetDC(NULL);//设备上下文:如显示器(设备)和显示器所有的设置(上下文)
    int nBitPerPixel = GetDeviceCaps(hScreen, BITSPIXEL);//获取设备的属性(设备,属性) //24位也叫真色彩 ARGB8888 32bit / RGB888 24bit / RGB565 /RGB444
    int nWidth = GetDeviceCaps(hScreen, HORZRES);
    int nHeight = GetDeviceCaps(hScreen, VERTRES);
    screen.Create(nWidth, nHeight, nBitPerPixel);
    BitBlt(screen.GetDC(),0,0,1920,1080,hScreen,0,0,SRCCOPY);
    ReleaseDC(NULL, hScreen);
    HGLOBAL hMem=GlobalAlloc(GMEM_MOVEABLE, 0);
    if (hMem == NULL)return -1;
    IStream* pStream = NULL;
    HRESULT ret=CreateStreamOnHGlobal(hMem, TRUE, &pStream);
    
    if (ret == S_OK) {
        screen.Save(pStream, Gdiplus::ImageFormatPNG);
        LARGE_INTEGER bg = {0};
        pStream->Seek(bg,STREAM_SEEK_SET,NULL);
        PBYTE pData=(PBYTE)GlobalLock(hMem);
        SIZE_T nSize = GlobalSize(hMem);
        CPacket pack(6, pData, nSize);
        CServerSocket::getInstance()->Send(pack);
        GlobalUnlock(hMem);
    }

	//screen.Save(_T("test2025.png"), Gdiplus::ImageFormatPNG);
  //  DWORD tick = GetTickCount64();//获取当前时间的滴答数（毫秒）
  //    for (int i = 0; i < 10; i++) {
		//DWORD tick = GetTickCount64();//获取当前时间的滴答数（毫秒）
		//screen.Save(_T("test2025.png"), Gdiplus::ImageFormatPNG);
		//TRACE("png %d\r\n", GetTickCount64() - tick);
		//tick = GetTickCount64();
		//screen.Save(_T("test2025.jpg"), Gdiplus::ImageFormatJPEG);
		//TRACE("jpg %d\r\n", GetTickCount64() - tick);
  //  }
    pStream->Release();
    GlobalFree(hMem);
    screen.ReleaseDC();
    return 0;
}
#include "LockInfoDialog.h"
CLockInfoDialog dlg;
unsigned threadID{};

unsigned _stdcall threadLockDlg(void* arg) {
    TRACE("%S(%d):%d\r\n", __FUNCTION__,__LINE__,GetCurrentThreadId());
	dlg.Create(IDD_DIALOG_INFO, NULL);
	dlg.ShowWindow(SW_SHOW);
	//遮蔽后台窗口
	CRect rect;//四个值为左、上、右、下坐标
	rect.left = 0;
	rect.top = 0;
	rect.right = GetSystemMetrics(SM_CXFULLSCREEN);
	rect.bottom = GetSystemMetrics(SM_CYFULLSCREEN);
	rect.bottom *= 1.03;
	TRACE("right = %d bottom = %d\r\n", rect.right, rect.bottom);
	dlg.MoveWindow(rect);
	//窗口置顶
	//dlg.SetWindowPos(&dlg.wndTopMost, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
	//限制鼠标功能
	ShowCursor(false); // 光标显示
    //隐藏 Windows 系统托盘（任务栏）窗口
	::ShowWindow(::FindWindow(_T("Shell_trayWnd"), NULL), SW_HIDE);
	//dlg.GetWindowRect(rect); // 将对话框的当前位置和大小填充到 rect 对象中
	rect.left = 0;
	rect.top = 0;
	rect.right = 1;
	rect.bottom = 1;
	ClipCursor(rect); // 限制鼠标活动范围
	MSG msg;
	while (GetMessage(&msg, NULL, 0, 0)) {//函数从 消息队列 中检索消息。如果有消息，返回值为非零；如果消息队列为空，返回零。 
		TranslateMessage(&msg);//用于处理键盘输入。
		DispatchMessage(&msg);//将消息发送到窗口过程以进行处理。
		if (msg.message == WM_KEYDOWN) {
			TRACE("msg:%08X wparam:%08x lparam:%08X\r\n", msg.message, msg.wParam, msg.lParam);
			//if (msg.wParam == 'Q' || msg.wParam == 'q')
			if (msg.wParam == 0x1b) {//按下esc退出 a(0x41)
				break;
			}
		}
	}
    ShowCursor(true);
    ::ShowWindow(::FindWindow(_T("Shell_trayWnd"), NULL), SW_SHOW);
	dlg.DestroyWindow();
    _endthreadex(0);
    return 0;
}

int LockMachine() {//模态 (Modal)模态窗口是一个对话框，它在打开时阻止用户与其他窗口交互。非模态相反
    if ((dlg.m_hWnd == NULL)||(dlg.m_hWnd==INVALID_HANDLE_VALUE)) {
        //_beginthread(threadLockDlg, 0, NULL);
        _beginthreadex(NULL, 0, threadLockDlg, NULL, 0, &threadID);//使用_beginthreadex而不是_beginthread因为要拿到threadId,往这个线程里发送消息(使用PostThreadMessage),使用SendMessage不生效
        TRACE("threadID=%d\r\n",threadID);
    }
	CPacket pack(7, NULL, 0);
	CServerSocket::getInstance()->Send(pack);
    return 0;
}

int UnlockMachine() {
    //dlg.SendMessage(WM_KEYDOWN, 0x41, 0x001E0001);
    //::SendMessage(dlg.m_hWnd, WM_KEYDOWN, 0x41, 0x001E0001);
    PostThreadMessage(threadID, WM_KEYDOWN, 0x41, 0x001E0001);//向指定线程发送消息
	CPacket pack(7, NULL, 0);
	CServerSocket::getInstance()->Send(pack);
    return 0;
}

int main()
{
    int nRetCode = 0;

    HMODULE hModule = ::GetModuleHandle(nullptr);

    if (hModule != nullptr)
    {
        // 初始化 MFC 并在失败时显示错误    
        if (!AfxWinInit(hModule, nullptr, ::GetCommandLine(), 0))
        {
            // TODO: 在此处为应用程序的行为编写代码。
            wprintf(L"错误: MFC 初始化失败\n");
            nRetCode = 1;
        }
        else
        {//1 进度的可控性 2 对接的方便性 3 可行性评估,提早暴露风险
            // TODO: socket \ bind \ listen \ accept \ read \ write \ close
            // 套接字初始化
   //         CServerSocket* pserver = CServerSocket::getInstance();
   //         int count = 0;
			//if (pserver->InitSocket() == false) {
			//	MessageBox(NULL, _T("网络初始化异常,未能成功初始化,请检查网络状态!"), _T("网络初始化失败"), MB_OK | MB_ICONERROR);
			//	exit(0);
			//}
   //         while (pserver != NULL) {
			//	if (pserver->AcceptClient() == false) {
			//		if (count >= 3) {
			//			MessageBox(NULL, _T("多次无法正常接入用户,结束程序"), _T("接入用户失败!"), MB_OK | MB_ICONERROR);
			//			exit(0);
			//		}
			//		MessageBox(NULL, _T("无法正常接入用户,自动重试"), _T("接入用户失败"), MB_OK | MB_ICONERROR);
			//		count++;
			//	}
   //             int ret = pserver->DealCommand();
   //             //TODO:
   //         }
            //全局的静态变量
            int nCmd = 7;
            switch (nCmd) {
            case 1://查看磁盘分区
                MakeDriverInfo();
                break;
            case 2://查看指定目录下的文件
				MakeDirectoryInfo();
				break;
			case 3://打开文件
                RunFile();
				break;
			case 4://下载文件
                DownloadFile();
				break;
			case 5://鼠标操作
				MouseEvent();
				break;
            case 6://发送屏幕内容-->发送屏幕的截图
                SendScreen();
                break;
            case 7:
                LockMachine();
                Sleep(50);
                LockMachine();
                break;
            case 8:
				UnlockMachine();
				break;
            }
            Sleep(5000);
            UnlockMachine();
            TRACE("m_hWnd = %08X\r\n",dlg.m_hWnd);
            while (dlg.m_hWnd!=NULL) {
                Sleep(10);
            }
        }
    }
    else
    {
        // TODO: 更改错误代码以符合需要
        wprintf(L"错误: GetModuleHandle 失败\n");
        nRetCode = 1;
    }

    return nRetCode;
}
