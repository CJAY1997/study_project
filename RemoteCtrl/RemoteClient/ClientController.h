#pragma once
#include "ClientSocket.h"
#include "CWatchDialog.h"
#include "resource.h"
#include "RemoteClientDlg.h"
#include "StatusDlg.h"
#include <map>

#define WM_SEND_PACK (WM_USER+1)//发送包数据
#define WM_SEND_DATA (WM_USER+2)//发送数据
#define WM_SHOW_STATUS (WM_USER+3) //展示状态
#define WM_SHOW_WATCH (WM_USER+4) //远程监控
#define WM_SEND_MESSAGE (WM_USER+0x1000) //自定义消息处理

class CClientController
{
public:
	//获取全局唯一对象
	static CClientController* getInstance();
	int InitController();
	//启动
	int Invoke(CWnd*& m_pMainWnd);
	//发送消息
	LRESULT SendMessage(MSG msg);
protected:
	CClientController() :
		m_statusDlg(&m_remoteDlg),
		m_watchDlg(&m_remoteDlg)
	{
		m_hThread = INVALID_HANDLE_VALUE;
		m_nThreadID = -1;
	}
	~CClientController() {
		WaitForSingleObject(m_hThread, 100);//Windows API 的核心同步函数，用于等待一个内核对象变为信号状态（signaled）​信号状态​：对象已完成操作或可用（如线程已退出）​非信号状态​：对象忙或不可用（如线程仍在运行）
	}
	void threadFunc();
	static unsigned __stdcall threadEntry(void* arg);
	static void releaseInstance() {
		if (m_instance != nullptr) {
			delete m_instance;
			m_instance = nullptr;
		}
	}
	LRESULT OnSendPack(UINT nMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnSendData(UINT nMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnShowStatus(UINT nMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnShowWatcher(UINT nMsg, WPARAM wParam, LPARAM lParam);
private:
	typedef struct MsgInfo {
		MSG msg;
		LRESULT result;
		MsgInfo(MSG other) {
			result = 0;
			memcpy(&msg, &other, sizeof(MSG));//也可以直接赋值的吧?
		}
		MsgInfo() {
			result = 0;
			memset(&msg, 0, sizeof(MSG));
		}
		MsgInfo(const MsgInfo& other) {
			result = other.result;
			memcpy(&msg,&other.msg,sizeof(MSG));
		}
		MsgInfo& operator=(const MsgInfo& other) {
			if (this!=&other) {
				result = other.result;
				memcpy(&msg, &other.msg, sizeof(MSG));
			}
			return *this;
		}
	} MSGINFO;
	//静态成员在类内声明,类外定义
	typedef LRESULT(CClientController::* MSGFUNC)(UINT nMsg, WPARAM wParam, LPARAM lParam);//LRESULT是一个 ​32 位（或 64 位）有符号整数​（具体定义：typedef LONG_PTR LRESULT;）用于承载 ​消息处理的结果状态​ 或 ​特定数据​（如句柄、标志位等）,窗口过程是处理 Windows 消息（如鼠标点击、键盘输入）的回调函数 返回值 LRESULT​：表示消息处理结果（例如 0表示成功处理，非零值可能表示错误或特殊状态）。
	static std::map <UINT, MSGFUNC> m_mapFunc;
	CWatchDialog m_watchDlg;
	CRemoteClientDlg m_remoteDlg;
	CStatusDlg m_statusDlg;
	HANDLE m_hThread;
	unsigned m_nThreadID;
	static CClientController* m_instance;
	class CHelper {
	public:
		CHelper() {
			CClientController::getInstance();
		}
		~CHelper() {
			CClientController::releaseInstance();
		}
	};
	static CHelper m_helper;
};