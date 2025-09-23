#include "pch.h"
#include "framework.h"
#include "Command.h"
#include <conio.h>
#include <chrono>
#include <thread>

#define IOCP_LIST_ADD 0;
#define IOCP_LIST_PUSH 1;
#define IOCP_LIST_POP 2;

enum {
	IocpListEmpy,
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
		_beginthread_proc_type cb = NULL;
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

void WriteRegisterTable(const CString& strPath) {
	//1.创建软连接
	char sPath[MAX_PATH] = "";
	char sSys[MAX_PATH] = "";
	std::string strExe = "\\RemoteCtrl.exe ";
	GetCurrentDirectoryA(MAX_PATH, sPath);
	GetSystemDirectoryA(sSys, sizeof(sSys));
	BOOL ret = CopyFile(sPath, strPath, FALSE);
	// fopen CFile system(copy) CopyFile OpenFile
	if (ret == FALSE) {
		MessageBox(NULL, _T("复制文件夹,是否权限不足?\r\n"), _T("错误"), MB_ICONERROR | MB_TOPMOST);
		::exit(0);
	}
	CString strSubKey = _T("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run");
	//std::string strCmd = "mklink " + std::string(sSys) + "RemoteCtrl.exe" + std::string(sPath) + strExe;
	/*std::string strCmd = "cmd /K mklink " + std::string(sSys) + strExe + std::string(sPath) + strExe;
	int ret = system(strCmd.c_str());
	TRACE("ret=%d\r\n", ret);*/
	//2.写注册表
	HKEY hKey = NULL;
	ret = RegOpenKeyEx(HKEY_LOCAL_MACHINE, strSubKey, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &hKey);
	if (ret != ERROR_SUCCESS) {
		RegCloseKey(hKey);
		MessageBox(NULL, _T("设置自动开机启动失败!\r\n是否权限不足?"), _T("错误"), MB_ICONERROR | MB_TOPMOST);
		::exit(0);
	}
	//CString strPath = CString(_T("%SystemRoot%\\SysWOW64\\RemoteCtrl.exe"));
	//ret = RegSetValueEx(hKey, _T("RemoteCtrl"), 0, REG_SZ, (BYTE*)(LPCTSTR)strPath, strPath.GetLength() * sizeof(TCHAR)); //设置添加注册表
	if (ret != ERROR_SUCCESS) {
		RegCloseKey(hKey);
		MessageBox(NULL, _T("设置自动开机启动失败!\r\n是否权限不足?"), _T("错误"), MB_ICONERROR | MB_TOPMOST);
		::exit(0);
	}
	RegCloseKey(hKey);
}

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

bool Init() {
	HMODULE hModule = ::GetModuleHandle(nullptr);
	if (hModule == nullptr) {
		wprintf(L"错误: GetModuleHandle 失败\n");
		return false;
	}
	if (!AfxWinInit(hModule, nullptr, ::GetCommandLine(), 0))
	{
		// TODO: 在此处为应用程序的行为编写代码。
		wprintf(L"错误: MFC 初始化失败\n");
		return false;
	}
	return true;
}

void threadQueueEntry(HANDLE hIOCP) {
	std::list<std::string>	lstString;
	DWORD dwTransferred = 0;
	ULONG_PTR CompletionKey = 0;
	LPOVERLAPPED Overlapped = nullptr;
	while (GetQueuedCompletionStatus(hIOCP, &dwTransferred, &CompletionKey, &Overlapped, INFINITE)) {
		if ((dwTransferred == 0) || (CompletionKey == NULL)) {
			printf("thread is prepare to exit\r\n");
			break;
		}
		IOCP_PARAM* pParam = (IOCP_PARAM*)CompletionKey;
		if (pParam->nOperator == IocpListPush) {
			lstString.push_back(pParam->strData);
		}
		else if (pParam->nOperator == IocpListPop) {
			std::string* pStr = NULL;
			if (lstString.size() > 0) {
				std::string* pStr = new std::string(lstString.front());
				lstString.pop_front();
			}
			if (pParam->cbFunc) {
				pParam->cbFunc(pStr);
			}
		}
		delete pParam;
	}
	_endthread();
}

void func(void* arg) {
	std::string* pstr = (std::string*)arg;
	if (pstr != NULL) {
		printf("pop frome list:%s\r\n", pstr->c_str());
		delete pstr;
	}
	else {

	}
}

int main() {
	if (!Init()) return 1;
	MessageBox(NULL, _T("调试用,按确定继续"), _T("提示"), MB_OK);
	HANDLE hIOCP = INVALID_HANDLE_VALUE;// Input/Output Completion Port

	hIOCP = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);//epoll的区别点1,因为是队列,多线程会导致不安全,所以只能一个线程
	//最后一个参数NumberOfConcurrentThreads:并发线程数​核心参数。指定系统允许在此端口上同时运行的线程数量。• ​如果为 0​：系统默认为允许与 CPU 数量相等的线程并发运行。这是最常用的设置，以获得最佳性能。• ​如果为 N​：系统将确保最多只有 N 个线程处理完成包。
	HANDLE thread = (HANDLE)_beginthread(threadQueueEntry, 0, hIOCP);

	ULONGLONG tick = GetTickCount64();
	auto startTime = std::chrono::high_resolution_clock::now(); // 记录开始时间点
	//完成端口 把请求和实现 分离了
	while (_kbhit() != 0) {//_kbhit()是一个用于检查控制台是否有键盘输入的函数
		auto currentTime = std::chrono::high_resolution_clock::now();
		// 修改2: 使用chrono的duration计算时间差，转换为毫秒
		auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - startTime).count();
		/*if (GetTickCount64() - tick > 1000) {
			PostQueuedCompletionStatus(hIOCP, 0, 0, NULL);
			tick = GetTickCount64();
		}*/
		if (elapsedMs > 1300) {
			PostQueuedCompletionStatus(hIOCP, sizeof(IOCP_PARAM), (ULONG_PTR)new IOCP_PARAM(IocpListPop, "hello world"), NULL);
		}
		if (elapsedMs > 2000) {
			PostQueuedCompletionStatus(hIOCP, sizeof(IOCP_PARAM), (ULONG_PTR)new IOCP_PARAM(IocpListPush, "hello world"), NULL);
			startTime = currentTime; // 重置开始时间
		}
		this_thread::sleep_for(1ms);
	}
	if (hIOCP != NULL && hIOCP != INVALID_HANDLE_VALUE) {
		WaitForSingleObject(hIOCP, INFINITE);
		CloseHandle(hIOCP);//所有线程结束再关闭才合理
	}
	printf("exit done!\r\n");
	::exit(0);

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
}