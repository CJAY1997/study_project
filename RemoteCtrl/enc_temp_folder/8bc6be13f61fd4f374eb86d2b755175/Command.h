#pragma once
#include "resource.h"

#include <map>
#include <atlimage.h>//CImage
#include <direct.h>
#include "Packet.h"
#include "ServerSocket.h"
#include "CJAYTool.h"

#include <stdio.h>//MakeDirectoryInfo用到的头文件
#include <io.h>
#include <list>
#pragma warning(disable:4966)//关闭警告

#include "LockInfoDialog.h"

class CCommand
{
public:
	CCommand();
	~CCommand() {};
	int ExcuteCommand(int nCmd, std::list<CPacket>& lstPacket, CPacket& inPacket);
	static void RunCommand(void* arg, int status, std::list<CPacket>& lstPacket, CPacket& inPacket) {
		CCommand* thiz = (CCommand*)arg;
		if (status > 0) {
			int ret = thiz->ExcuteCommand(status, lstPacket, inPacket);
			if (ret != 0) {
				TRACE("执行命令失败: %d ret=%d\r\n", status, ret);
			}
			//thiz->ExcuteCommand(status, lstPacket, inPacket);
		}
		else {
			MessageBox(NULL, _T("网络初始化异常,未能成功初始化,请检查网络状态!"), _T("网络初始化失败"), MB_OK | MB_ICONERROR);
		}
	}

protected:
	typedef int (CCommand::* CMDFUNC)(std::list<CPacket>&, CPacket&);//成员函数指针
	std::map<int, CMDFUNC> m_mapFunction;
	CLockInfoDialog dlg;
	unsigned threadID;

protected:
	static unsigned _stdcall threadLockDlg(void* arg) {
		CCommand* thiz = (CCommand*)arg;
		thiz->threadLockDlgMain();
		_endthreadex(0);
		return 0;
	}

	void threadLockDlgMain() {
		TRACE("%S(%d):%d\r\n", __FUNCTION__, __LINE__, GetCurrentThreadId());
		dlg.Create(IDD_DIALOG_INFO, NULL);
		dlg.ShowWindow(SW_SHOW);
		//1 遮蔽后台窗口
		CRect rect;//四个值为左、上、右、下坐标
		rect.left = 0;
		rect.top = 0;
		rect.right = GetSystemMetrics(SM_CXFULLSCREEN);// w1 获取屏幕宽度
		rect.bottom = GetSystemMetrics(SM_CYFULLSCREEN);// 获取屏幕高度
		rect.bottom = (LONG)(rect.bottom * 1.03);
		TRACE("right = %d bottom = %d\r\n", rect.right, rect.bottom);
		dlg.MoveWindow(rect);//1.1 调整对话框至全屏
		CWnd* pText = dlg.GetDlgItem(IDC_STATIC);//通过控件ID获取对话框或窗口中的子控件（如按钮、编辑框、列表框等）的指针。
		if (pText) {
			CRect rtText;
			pText->GetWindowRect(rtText);
			int nWidth = rtText.Width();//w0
			int x = (rect.right - nWidth) / 2;
			int nHeight = rtText.Height();//
			int y = (rect.bottom - nHeight) / 2;
			pText->MoveWindow(x, y, rtText.Width(), rtText.Height());
		}
		//1.2 窗口置顶
		dlg.SetWindowPos(&dlg.wndTopMost, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		ShowCursor(false);//2 隐藏鼠标光标
		//3 隐藏Windows任务栏（通过查找系统托盘窗口）
		::ShowWindow(::FindWindow(_T("Shell_trayWnd"), NULL), SW_HIDE);
		//dlg.GetWindowRect(rect); // 将对话框的当前位置和大小填充到 rect 对象中
		rect.left = 0;
		rect.top = 0;
		rect.right = 1;
		rect.bottom = 1;
		ClipCursor(rect); //4 限制鼠标活动范围
		MSG msg;
		while (GetMessage(&msg, NULL, 0, 0)) {//函数从 消息队列 中检索消息。如果有消息，返回值为非零；如果消息队列为空，返回零。
			TranslateMessage(&msg);//用于处理键盘输入。
			DispatchMessage(&msg);//将消息发送到窗口过程以进行处理。
			if (msg.message == WM_KEYDOWN) {
				TRACE("msg:%08X wparam:%08x lparam:%08X\r\n", msg.message, msg.wParam, msg.lParam);
				break;
				//if (msg.wParam == 'Q' || msg.wParam == 'q')
				//if (msg.wParam == 0x1b) {//按下esc退出 a(0x41)
					//break;
				//}
			}
		}
		ClipCursor(NULL);//1 恢复鼠标限制
		ShowCursor(true);//2 显示光标
		::ShowWindow(::FindWindow(_T("Shell_trayWnd"), NULL), SW_SHOW);//3 恢复任务栏
		dlg.DestroyWindow();
	}

	int MakeDriverInfo(std::list<CPacket>& lstPacket, CPacket& inPacket) {//1==>A 2==>B 3==>C... 26==>Z
		std::string result;
		for (int i = 1; i <= 26; i++) {
			if (_chdrive(i) == 0) { //_chdrive()改变change当前驱动器,失败返回0,成功说明驱动存在
				if (result.size() > 0)
					result += ',';
				result += 'A' + i - 1;
			}
		}
		result += ',';
		lstPacket.push_back(CPacket(1, (BYTE*)result.c_str(), result.size()));
		/*OutputDebugStringA(result.c_str());
		OutputDebugStringA("\r\n");*/
		return 0;
	}

	int MakeDirectoryInfo(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		std::string strPath = inPacket.strData;
		if (_chdir(strPath.c_str()) != 0) {
			FILEINFO finfo;
			finfo.HasNext = FALSE;
			lstPacket.push_back(CPacket(2, (BYTE*)&finfo, sizeof(FILEINFO)));
			OutputDebugString(_T("没有权限,访问目录!!"));
			return -2;
		}
		_finddata_t fdata;
		int hfind = 0;
		if ((hfind = _findfirst("*", &fdata)) == -1) {
			OutputDebugString(_T("没有找到任何文件!!"));
			FILEINFO finfo;
			finfo.HasNext = FALSE;
			lstPacket.push_back(CPacket(2, (BYTE*)&finfo, sizeof(FILEINFO)));
			return -3;
		}
		int Count{};
		do {
			FILEINFO finfo;
			finfo.IsDirectory = (fdata.attrib & _A_SUBDIR) != 0;
			memcpy(finfo.szFileName, fdata.name, strlen(fdata.name));
			TRACE("%s\r\n", finfo.szFileName);
			lstPacket.push_back(CPacket(2, (BYTE*)&finfo, sizeof(FILEINFO)));
			Count++;
		} while (!_findnext(hfind, &fdata));
		TRACE("Server: 目录%s文件数为 = [%d]\r\n", strPath, Count);
		FILEINFO finfo;
		finfo.HasNext = FALSE;
		lstPacket.push_back(CPacket(2, (BYTE*)&finfo, sizeof(FILEINFO)));
		return 0;
	}

	int RunFile(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		std::string strPath = inPacket.strData;
		ShellExecuteA(NULL, NULL, strPath.c_str(), NULL, NULL, SW_SHOWNORMAL);//Windows API 中的一个关键函数，用于 执行外部程序、打开文件/文件夹或访问 URL (相当于双击了图标)
		lstPacket.push_back(CPacket(3, NULL, 0));
		return 0;
	}
	//#pragma warning(disable:4996)  /fopen sprintf strcpy strstr 会在Linux下报这个警告

	int DownloadFile(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		
		std::string strPath = inPacket.strData;
		long long data=0;
		FILE* pFile = nullptr;
		errno_t err = fopen_s(&pFile, strPath.c_str(), "rb");
		//1.使用fopen的话.属性-C/C++预处理器加上_CRT_SECURE宏 2.#pragma warning(disable:4996)
		if (err != 0) {//errno_t=0为成功打开,不为0说明打开文件失败则发送空
			lstPacket.push_back(CPacket(4, (BYTE*)&data, 8));
			return -1;
		}
		if (pFile != nullptr) {
			fseek(pFile, 0, SEEK_END);//fseek 函数用于移动文件指针的位置
			data = _ftelli64(pFile);//_ftelli64 函数用于获取当前文件指针的位置，返回值为当前指针到文件开头的字节数。
			CPacket pack(4, (BYTE*)&data, 8);
			lstPacket.push_back(pack);
			long long l = *(long long*)pack.strData.c_str();
			fseek(pFile, 0, SEEK_SET);// 重置文件指针到开头
			char buffer[1024]{};
			size_t rlen{};
			do {
				rlen = fread(buffer, 1, 1024, pFile);//返回成功读取的数据项数量
				lstPacket.push_back(CPacket(4, (BYTE*)buffer, rlen));
			} while (rlen >= 1024);
			fclose(pFile);
		}
		else {
			lstPacket.push_back(CPacket(4, NULL, 0));//收到空代表结尾
		}
		return 0;
	}

	int MouseEvent(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		MOUSEEV mouse;
		memcpy((void*)&mouse, inPacket.strData.c_str(), sizeof(MOUSEEV));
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
		TRACE("mouse event : %08X  X:%d Y:%d\r\n", nFlags, mouse.ptXY.x, mouse.ptXY.y);
		switch (nFlags) {
		case 0x21://左键双击
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());
			mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0,
				GetMessageExtraInfo());
		case 0x11://左键单击
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());// 鼠标事件的类型,移动的 X 坐标, 移动的 Y 坐标, 滚动量或其他数据(通常为120代表滚动一格), 额外信息,mouse_event() 已被 SendInput() 函数取代，后者提供了更强大的功能和更高的精度,GetMessageExtraInfo()获取额外信息,如win\alt\shift\ctrl键信息等,发送到当前窗口
			mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x41://左键按下
			mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, GetMessageExtraInfo());
			break;
		case 0x81://左键放开
			mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0,
				GetMessageExtraInfo());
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
		lstPacket.push_back(CPacket(5, NULL, 0));
		return 0;
	}

	int SendScreen(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		//获取整个屏幕的设备上下文(DC)设备上下文适合Windows GDI global device interface全局设备接口,DC:如显示器(设备)和显示器所有的设置(上下文)
		CImage screen;//创建CImage对象用于存储屏幕图像
		HDC hScreen = ::GetDC(NULL);// // NULL表示获取主屏幕的DC
		int nBitPerPixel = GetDeviceCaps(hScreen, BITSPIXEL);//获取设备的属性(设备,属性) //24位也叫真色彩 ARGB8888 32bit / RGB888 24bit / RGB565 /RGB444
		int nWidth = GetDeviceCaps(hScreen, HORZRES);
		int nHeight = GetDeviceCaps(hScreen, VERTRES);
		// 创建图像对象，指定宽度、高度和位深度
		screen.Create(nWidth, nHeight, nBitPerPixel);// 创建与屏幕尺寸匹配的位图
		// 从屏幕设备上下文复制图像到 CImage 对象
		BitBlt(screen.GetDC(), 0, 0, nWidth, nHeight, hScreen, 0, 0, SRCCOPY);
		ReleaseDC(NULL, hScreen);// 释放屏幕设备上下文
		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, 0);// 分配全局内存
		if (hMem == NULL) return -1;
		IStream* pStream = NULL;
		// 创建流以保存图像
		HRESULT ret = CreateStreamOnHGlobal(hMem, TRUE, &pStream);//因CreateStream参数为TRUE，会自动释放hMem

		if (ret == S_OK) {
			screen.Save(pStream, Gdiplus::ImageFormatPNG);
			// 重置流指针到起始位置
			LARGE_INTEGER bg = { 0 };
			pStream->Seek(bg, STREAM_SEEK_SET, NULL);
			// 锁定内存并获取PNG数据
			PBYTE pData = (PBYTE)GlobalLock(hMem);
			SIZE_T nSize = GlobalSize(hMem);

			lstPacket.push_back(CPacket(6, pData, nSize));
			GlobalUnlock(hMem);
		}
		// 注：下方被注释的代码是性能测试逻辑，用于比较PNG/JPEG的编码速度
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
		GlobalFree(hMem);
		pStream->Release();
		screen.ReleaseDC();
		return 0;
	}

	int LockMachine(std::list<CPacket>& lstPacket, CPacket& inPacket) {//模态 (Modal)模态窗口是一个对话框，它在打开时阻止用户与其他窗口交互。非模态相反
		if ((dlg.m_hWnd == NULL) || (dlg.m_hWnd == INVALID_HANDLE_VALUE)) {
			//_beginthread(threadLockDlg, 0, NULL);
			_beginthreadex(NULL, 0, &CCommand::threadLockDlg, this, 0, &threadID);//使用_beginthreadex而不是_beginthread因为要拿到threadId,往这个线程里发送消息(使用PostThreadMessage),使用SendMessage不生效
			TRACE("threadID=%d\r\n", threadID);
		}
		lstPacket.push_back(CPacket(7, NULL, 0));
		return 0;
	}

	int UnlockMachine(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		//dlg.SendMessage(WM_KEYDOWN, 0x41, 0x001E0001);
		//::SendMessage(dlg.m_hWnd, WM_KEYDOWN, 0x41, 0x001E0001);
		PostThreadMessage(threadID, WM_KEYDOWN, 0x41, 0x001E0001);//向指定线程发送消息
		lstPacket.push_back(CPacket(8, NULL, 0));
		return 0;
	}

	int TestConnect(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		lstPacket.push_back(CPacket(1981, NULL, 0));
		return 0;
	}

	int DeletelocalFile(std::list<CPacket>& lstPacket, CPacket& inPacket) {
		std::string strPath = inPacket.strData;
		TCHAR sPath[MAX_PATH] = _T("");//定义宽字符数组
		mbstowcs(sPath, strPath.c_str(), strPath.size());// 转换 std::string 到 TCHAR
		MultiByteToWideChar(CP_ACP, 0, strPath.c_str(), strPath.size(), sPath, sizeof(sPath) / sizeof(TCHAR));
		DeleteFileA(strPath.c_str());
		lstPacket.push_back(CPacket(9, NULL, 0));
		return 0;
	}
};

