#include "pch.h"
#include "CJAYTool.h"
#include "CServer.h"

#define IOCP_LIST_ADD 0
#define IOCP_LIST_PUSH 1
#define IOCP_LIST_POP 2

enum {
	IocpListEmpty,
	IocpListPush,
	IocpListPop
};

typedef struct IocpParam {
	int nOperator;//操作
	std::string strData;//数据
	_beginthread_proc_type cbFunc;//回调函数
	IocpParam(int op, const std::string& sData, _beginthread_proc_type cb = NULL) {
		nOperator = op;
		strData = sData;
		cbFunc = cb;
	}
	IocpParam() {
		nOperator = -1;
		strData = "";
		cbFunc = NULL;
	}
}IOCP_PARAM;

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
//#pragma comment(linker, "/subsystem:windows /entry:WinMainCRTStartup")
//#pragma comment(linker, "/subsystem:windows /entry:mainCRTStartup")
//#pragma comment(linker, "/subsystem:console /entry:mainCRTStartup")
//#pragma comment(linker, "/subsystem:console /entry:WinMainCRTStartup")
// 唯一的应用程序对象
//#define INVOKE_PATH _T("C:\\Windows\\SusWOW64\\RemoteCtrl.exe")
#define INVOKE_PATH _T("C:\\Users\\%s\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\RemoteCtrl.exe"

CWinApp theApp;
using namespace std;
//开机启动时,程序的权限是随启动用户的
//如果两者权限不一致,则会导致程序启动失败
//开机启动对环境变量有影响,如果依赖dll(动态库),则可能启动失败
//复制这些dll到system32下面或者sysWOW64下面
//system32下面,多是64为程序 syswow64下面多是32位程序
//链接器清单里使用invoker
//使用静态库而非动态库

bool ChooseAutoInvoke() {
	//获取用户名
	TCHAR szUserName[UNLEN + 1]; // 缓冲区
	DWORD dwSize = UNLEN + 1;    // 缓冲区大小
	GetUserName(szUserName, &dwSize);
	CString strPath;
	strPath.Format(_T("C:\\Users\\%s\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\RemoteCtrl.exe"),
		szUserName);
	CString strInfo = _T("该程序只允许用于合法的涌入!\n");
	strInfo += _T("继续运行该程序,将使得这台机器处于被监控状态!\n");
	strInfo += _T("如果你不希望这样，请按“取消”按钮，退出程序。\n");
	strInfo += _T("按下“是”按钮，该程序将被复制到你的机器上，并随系统启动而自动运行！\n");
	strInfo += _T("按下“否”按钮，程序只运行一次，不会在系统内留下任何东西！\n");
	int ret = MessageBox(NULL, strInfo, _T("警告"), MB_YESNOCANCEL | MB_ICONWARNING | MB_TOPMOST);
	if (ret == IDYES) {
		//WriteRegisterTable();//写入注册表
		CCJAYTool::WriteStartUpDir(strPath);//写入开机启动项
	}
	else if (ret == IDCANCEL) {
		return false;
	}
	return true;
}

void iocp() {
	CServer server;
	server.StartServer();
	getchar();
}

void udp_server() {
	printf("%s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	getchar();
}

void udp_client(bool ishost = true) {
	if(ishost)
		printf("%s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	else
		printf("%s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
}
//int wmain(int argc, TCHAR* argv[]);
//int _tmain(int argc, TCHAR* argv[]);//字符集自动切换
int main(int argc, char* argv[]) {
	if (!CCJAYTool::Init()) return 1;

	if (argc == 1) {
		char wstrDir[MAX_PATH]{};
		GetCurrentDirectory(MAX_PATH, wstrDir);
		STARTUPINFO si{};
		PROCESS_INFORMATION pi{};
		string strCmd = argv[0];
		strCmd += " 1";
		BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, wstrDir, &si, &pi);
		if (bRet) {
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
			TRACE("进程ID:%d\r\n", pi.dwProcessId);
			TRACE("线程ID:%d\r\n", pi.dwThreadId);
			strCmd += " 2";
			BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, wstrDir, &si, &pi);
			if (bRet) {
				CloseHandle(pi.hThread);
				CloseHandle(pi.hProcess);
				TRACE("进程ID:%d\r\n", pi.dwProcessId);
				TRACE("线程ID:%d\r\n", pi.dwThreadId);
				udp_server();//服务器代码
			}
		}
	}
	else if (argc == 2) {//主客户端
		udp_client();
	}
	else {//从客户端
		udp_client(false);
	}
	//iocp();
	//if (CCJAYTool::IsAdmin()) {//如果是管理员,直接运行
	//	if (!Init()) return 1;
	//	OutputDebugString("Current is run as Adminstartor\r\n");
	//	//ChooseAutoInvoke();//写入注册表自动启动
	//	/*if (!ChooseAutoInvoke()) {
	//		::exit(0);
	//	}*/
	//	CCommand cmd;
	//	CServerSocket* pserver = CServerSocket::getInstance();
	//	int ret = pserver->Run(&CCommand::RunCommand, &cmd);//?第一个参数类型不对吧,为什么要是静态的
	//	switch (ret) {
	//	case -1://网络初始化异常
	//		MessageBox(NULL, _T("网络初始化异常,未能成功初始化,请检查网络状态"), _T("网络初始化失败!"), MB_OK | MB_ICONERROR);
	//		::exit(0);
	//		break;
	//	case -2:
	//		MessageBox(NULL, _T("多次无法正常接入用户,结束程序"), _T("接入用户失败!"), MB_OK | MB_ICONERROR);
	//		break;
	//	}
	//	//exit(0);
	//} else {//不是就申请管理员权限再运行
	//	OutputDebugString("current is not run as adminstor\r\n");
	//	if (CCJAYTool::RunAsAdmin()==false) {
	//		CCJAYTool::ShowError();
	//		return 0;
	//	}
	//	::exit(0);
	//}
	return 0;
}

//class COverlapped {
//public:
//	OVERLAPPED m_overlapped;
//	DWORD m_operator;
//	char m_buffer[4096];
//	COverlapped(DWORD op) {
//		m_operator = op;
//		memset(&m_overlapped, 0, sizeof(OVERLAPPED));
//		memset(&m_buffer, 0, sizeof(OVERLAPPED));
//	}
//};
