#include "pch.h"
#include "framework.h"
#include "Command.h"
#include <conio.h>
#include "CQueue.h"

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

void threadmain(HANDLE hIOCP) {
	std::list<std::string>	lstString;
	DWORD dwTransferred = 0;
	ULONG_PTR CompletionKey = 0;
	LPOVERLAPPED Overlapped = nullptr;
	int count = 0, count0 = 0, total = 0;
	while (GetQueuedCompletionStatus(hIOCP, &dwTransferred, &CompletionKey, &Overlapped, INFINITE)) {
		if ((dwTransferred == 0) || (CompletionKey == NULL)) {
			printf("thread is prepare to exit\r\n");
			break;
		}
		IOCP_PARAM* pParam = (IOCP_PARAM*)CompletionKey;
		if (pParam->nOperator == IocpListPush) {
			lstString.push_back(pParam->strData);
			printf("push size = %d %p\r\n", lstString.size(), Overlapped);
			count0++;
		}
		else if (pParam->nOperator == IocpListPop) {
			printf("%p size = %d\r\n", pParam->cbFunc, lstString.size());
			std::string* pStr = nullptr;
			if (lstString.size() > 0) {
				pStr = new std::string(lstString.front());
				lstString.pop_front();
			}
			if (pParam->cbFunc) {
				pParam->cbFunc(pStr);
			}
			count++;
		}
		else if (pParam->nOperator == IocpListEmpty) {
			lstString.clear();
		}
		delete pParam;
		printf("total = %d\r\n", ++total);
	}
	//lstString.clear();
	printf("thread exit! push count=%d, pop count=%d\r\n", count, count0);
}

void threadQueueEntry(HANDLE hIOCP) {
	threadmain(hIOCP);
	//_endthread();//代码到此为止,会导致本地对象无法调用析构函数,从而是的内存发生泄漏
}

void func(void* arg) {
	std::string* pstr = (std::string*)arg;
	if (pstr != NULL) {
		printf("pop frome list:%s\r\n", pstr->c_str());
		delete pstr;
	}
	else {
		printf("list is empty, no data\r\n");
	}
}
void test() {//性能测试
	printf("Start test\r\n");
	//printf("press any key to exit...\r\n");
	CQueue<std::string> lstStrings;
	ULONGLONG tick = GetTickCount64(), tick0 = GetTickCount64(), total = GetTickCount64();
	while (GetTickCount64() - total <= 1000) {//_kbhit()是一个用于检查控制台是否有键盘输入的函数
		//if (GetTickCount64() - tick0 > 10) {
			//std::string str{ "hello world" };
			lstStrings.PushBack("hello world");
			tick0 = GetTickCount64();
		//}
		//Sleep(1);
	}
	size_t count = lstStrings.Size();
	printf("exiting....! size = %d\r\n", lstStrings.Size());
	total = GetTickCount64();
	while (GetTickCount64() - total <= 1000) {//_kbhit()是一个用于检查控制台是否有键盘输入的函数
		//if (GetTickCount64() - tick > 20) {
			std::string str;
			lstStrings.PopFront(str);
			tick = GetTickCount64();
		//}
		//Sleep(1);

	}

	//std::this_thread::sleep_for(std::chrono::seconds(2));
	lstStrings.Clear();
	printf("exit done  ! size = %d\r\n", lstStrings.Size());
	std::list<std::string> lstData;
	total = GetTickCount64();
	while (GetTickCount64() - total <= 500) {
		lstData.push_back("hello world");
	}
	count = lstData.size();
	printf("lstData push done  ! size = %d\r\n", lstData.size());

	total = GetTickCount64();
	while (GetTickCount64() - total <= 1000) {
		if(!lstData.empty())
		lstData.pop_front();
	}
	printf("lstData pop done  ! size = %d\r\n", (count - lstData.size())*4);
	printf("End test\r\n\r\n");
}
/*
1 bug测试/功能测试
2 关键因素的测试(内存泄露, 运行的稳定性, 条件性)
3 压力测试(可靠性测试)
*/
int main() {
	if (!CCJAYTool::Init()) return 1;
	for (int i = 0; i < 10; i++) {
		test();
	}

	return 0;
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