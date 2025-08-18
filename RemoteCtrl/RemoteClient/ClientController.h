#pragma once
#include "ClientSocket.h"
#include "CWatchDialog.h"
#include "resource.h"
#include "RemoteClientDlg.h"
#include "StatusDlg.h"
#include <map>
#include "CJAYTool.h"

#define WM_SEND_PACK (WM_USER+1)//发送包数据
#define WM_SEND_DATA (WM_USER+2)//发送数据
#define WM_SHOW_STATUS (WM_USER+3) //展示状态
#define WM_SHOW_WATCH (WM_USER+4) //远程监控
#define WM_SEND_MESSAGE (WM_USER+0x1000) //自定义消息处理

class CClientController {
public:
	//获取全局唯一对象
	static CClientController* getInstance();
	int InitController();
	//启动
	int Invoke(CWnd*& m_pMainWnd);
	//发送消息
	LRESULT SendMessage(MSG msg);
	//更新网络服务器的地址
	void UpdateAddress(int nIP, int nPort) {
		CClientSocket::getInstance()->UpdateAddress(nIP, nPort);
	}
	int DealCommand() {
		return CClientSocket::getInstance()->DealCommand();
	}
	void CloseSocket() {
		CClientSocket::getInstance()->CloseSocket();
	}
	bool SendPacket(const CPacket& pack) {
		CClientSocket* pClient = CClientSocket::getInstance();
		if (!pClient->InitSocket()) return false;
		pClient->Send(pack);
	}
	// 1 查看磁盘分区
	// 2 查看指定目录下的文件
	// 3 打开文件
	// 4 下载文件
	// 5 鼠标操作
	// 6 发送屏幕内容
	// 7 锁机
	// 8 解锁
	// 9 删除文件
	// 1981 测试连接
	//返回值,是命令号,如果小于0则是错误
	int SendCommandPacket(int nCmd, bool bAutoClose = true, BYTE* pData = nullptr, size_t nLength = 0) {
		CClientSocket* pClient = CClientSocket::getInstance();
		if (!pClient->InitSocket()) return false;
		pClient->Send(CPacket(nCmd, pData, nLength));
		int cmd = DealCommand();
		TRACE("%s:Ack:%d\r\n", __FUNCTION__, nCmd);
		if (bAutoClose) { CloseSocket(); }
		return cmd;
	}
	int GetImage(CImage& image) {
		CClientSocket* pClient = CClientSocket::getInstance();
		return CCJAYTool::Byte2Image(image, pClient->GetPacket().strData);
	}

	int DownFile(CString strPath) {
		CFileDialog dlg(FALSE, NULL,
			strPath,OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY, NULL, &m_remoteDlg);// 创建文件对话框以选择保存路径
		int result = dlg.DoModal();
		if (result == IDOK) {//返回值是 IDOK 或 IDCANCEL，表示用户是点击了“确定”还是“取消”按钮。
			m_strRemote = dlg.GetPathName();
			m_strLocal = dlg.GetPathName();
			m_hThreadDownload = (HANDLE)_beginthread(&CClientController::threadEntryForDownFile, 0, this);//参数1:线程的入口函数，必须是一个接受 void* 参数并返回 void 的函数
			if (WaitForSingleObject(m_hThreadDownload, 0) == WAIT_TIMEOUT) {
				return -1;
			}
			m_statusDlg.BeginWaitCursor();//光标设置为沙漏状态
			m_statusDlg.m_info.SetWindowText(_T("命令正在执行中!"));
			m_statusDlg.ShowWindow(SW_SHOW);// 显示状态对话框
			m_statusDlg.CenterWindow(&m_remoteDlg);// 将对话框居中
			m_statusDlg.SetActiveWindow();// 设置为活动窗口
		}
		else if (result == IDCANCEL) {
			m_statusDlg.ShowWindow(SW_HIDE);
			::MessageBox(NULL,_T("已取消下载文件!"), _T("提示!"), MB_OK);
		}
		m_statusDlg.EndWaitCursor();
		return 0;
	}

	void StartWatchScreen();

protected:
	static void threadEntryForDownFile(void* arg);
	void threadDownloadFile();
	static void threadEntryForWatchData(void* arg);//线程入口函数：线程入口函数必须是非成员函数或静态成员函数。所以不会有this指针,所以在类内只能定义为static成员函数
	void threadWatchScreen();
	CClientController() ://构造函数
		m_statusDlg(&m_remoteDlg),
		m_watchDlg(&m_remoteDlg)
	{
		m_isClosed = true;
		m_hThread = INVALID_HANDLE_VALUE;
		m_hThreadDownload = INVALID_HANDLE_VALUE;
		m_hThreadWatch = INVALID_HANDLE_VALUE;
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
			memcpy(&msg, &other.msg, sizeof(MSG));
		}
		MsgInfo& operator=(const MsgInfo& other) {
			if (this != &other) {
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
	HANDLE m_hThreadDownload;
	HANDLE m_hThreadWatch;
	bool m_isClosed;//监视是否关闭
	//下载文件的远程路径
	CString m_strRemote;
	//下载文件的本地保存路径
	CString m_strLocal;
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