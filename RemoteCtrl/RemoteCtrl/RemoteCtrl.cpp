#include "pch.h"
#include "CJAYTool.h"
#include "CServer.h"
#include "CServer.cpp"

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
//using namespace std;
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
/*
* 1 易用性
*		a 简化参数
*		b 类型适配(参数适配)
*		c 流程简化
* 2 易移植性(高内聚,低耦合)
*		a 
*/

void initsock() {
	WSADATA WSAData;
	if (WSAStartup(MAKEWORD(2, 2), &WSAData) != 0) {
		printf("Failed. Error Code: %d\n", WSAGetLastError());
		return;
	}
}

void clearsock() {
	WSACleanup();
}
#include "CSocket.hpp"
#include "CNetWork.h"

int RecvFromCB(void* arg, const CBuffer& buffer, CSockaddrIn& addr) {
	CNetServer* server = (CNetServer*)arg;
	return server->Sendto(addr, buffer);
}

int SendToCB(void* arg, const CSockaddrIn& addr, int ret) {
	CServer* server = (CServer*)arg;
	printf("sendto done! %p\r\n", server);
	return 0;
}

void udp_server() {
	std::list<CSockaddrIn> lstclients{};
	printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	CServerParameter param("127.0.0.1", 20000, SockType::UDP, nullptr, nullptr, nullptr, RecvFromCB, SendToCB);
	CNetServer server(param);
	server.Invoke(&server);
	printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	(void)getchar();
	return;
}

void udp_client(bool ishost = true) {
	Sleep(2000);
	sockaddr_in server{}, client{};
	int len = sizeof(server);
	server.sin_family = AF_INET;
	server.sin_port = htons(20000);
	server.sin_addr.s_addr = inet_addr("127.0.0.1");
	SOCKET sock = socket(PF_INET, SOCK_DGRAM, 0);
	while (sock == INVALID_SOCKET) {
		printf("Client: %s(%d):%s ERROR!!!\r\n", __FILE__, __LINE__, __FUNCTION__);
		return;
	}
	if (ishost) {//主客户端代码
		printf("host Client: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
		CBuffer msg{ "helloworld!\r\n" };
		int ret = sendto(sock, msg.c_str(), msg.size(), 0, (sockaddr*)&server, sizeof(server));
		printf("host Client: %s(%d):%s ret=%d\r\n", __FILE__, __LINE__, __FUNCTION__, ret);
		if (ret > 0) {

			ret = recvfrom(sock, (char*)msg.c_str(), msg.size(), 0, (sockaddr*)&server, &len);
			printf("host Client: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			if (ret > 0) {
				printf("主客户端信息: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, client.sin_addr.s_addr, ntohs(client.sin_port));
				printf("主客户端收到信息: %s(%d):%s \r\nmsg: %s\r\n", __FILE__, __LINE__, __FUNCTION__, msg.c_str());
			}
			ret = recvfrom(sock, (char*)msg.c_str(), msg.size(), 0, (sockaddr*)&server, &len);
			printf("host Client: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			if (ret > 0) {
				printf("主客户端信息: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, client.sin_addr.s_addr, ntohs(client.sin_port));
				printf("主客户端收到信息: %s(%d):%s \r\nmsg: %s\r\n", __FILE__, __LINE__, __FUNCTION__, msg.c_str());
			}
		}
		printf("host Client: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	}
	//从客户端代码
	else {
		printf("Client: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
		std::string msg = "helloworld!\r\n";
		int ret = sendto(sock, msg.c_str(), msg.size(), 0, (sockaddr*)&server, sizeof(server));
		printf("Client: %s(%d):%s ret=%d\r\n", __FILE__, __LINE__, __FUNCTION__, ret);
		if (ret > 0) {
			msg.resize(1024, '0');
			std::fill(msg.begin(), msg.end(), '0');
			ret = recvfrom(sock, (char*)msg.c_str(), msg.size(), 0, (sockaddr*)&server, &len);
			printf("Client: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			if (ret > 0) {
				sockaddr_in addr{};
				memcpy(&addr, msg.c_str(), msg.size());
				sockaddr_in* paddr = (sockaddr_in*)&addr;
				printf("从客户端信息: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, client.sin_addr.s_addr, ntohs(client.sin_port));
				printf("Client: %s(%d):%s msg size: %d\r\n", __FILE__, __LINE__, __FUNCTION__, msg.size());
				printf("从客户端信息: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, paddr->sin_addr.s_addr, ntohs(paddr->sin_port));
				msg = "hello,i am client\r\n";
				ret = sendto(sock, (char*)msg.c_str(), msg.size(), 0, (sockaddr*)paddr, sizeof(sockaddr_in));
				printf("从客户端发送结果: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			}
		}
	}
	closesocket(sock);
}

//int wmain(int argc, TCHAR* argv[]);
//int _tmain(int argc, TCHAR* argv[]);//字符集自动切换
int main(int argc, char* argv[]) {
	//UDP
	//if (!CCJAYTool::Init()) return 1;
	//initsock();

	//if (argc == 1) {
	//	char wstrDir[MAX_PATH]{};
	//	GetCurrentDirectory(MAX_PATH, wstrDir);
	//	STARTUPINFO si{};
	//	PROCESS_INFORMATION pi{};
	//	std::string strCmd = argv[0];
	//	strCmd += " 1";
	//	//BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, wstrDir, &si, &pi);//CREATE_NEW_CONSOLE:使用 CREATE_NEW_CONSOLE 创建新的控制台窗口，适合需要用户交互的情况。使用 0 共享当前控制台，适合不需要用户交互的情况。
	//	BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, 0, NULL, wstrDir, &si, &pi);
	//	if (bRet) {
	//		CloseHandle(pi.hThread);
	//		CloseHandle(pi.hProcess);
	//		TRACE("进程ID:%d\r\n", pi.dwProcessId);
	//		TRACE("线程ID:%d\r\n", pi.dwThreadId);
	//		strCmd += " 2";
	//		BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, 0, NULL, wstrDir, &si, &pi);
	//		if (bRet) {
	//			CloseHandle(pi.hThread);
	//			CloseHandle(pi.hProcess);
	//			TRACE("进程ID:%d\r\n", pi.dwProcessId);
	//			TRACE("线程ID:%d\r\n", pi.dwThreadId);
	//			udp_server();//服务器代码
	//		}
	//	}
	//}
	//else if (argc == 2) {//主客户端
	//	udp_client();
	//}
	//else {//从客户端
	//	udp_client(false);
	//}
	//clearsock();

	iocp();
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

/*
1.思路:做或者实现一个需求的过程
	确定需求(阶段性的)、选定技术方案、从框架开发到细节实现（从顶到底）、编译问题
	内存泄漏（线程结束、exit函数）、bug排查与功能调试（日志、断点、线程、调用堆栈、内存、监视、局部变量、自动变量）、
	压力测试（额外写代码的）、功能上线
2、设计：易用性、移植性（可易用性）、安全性（线程安全、异常处理、资源处理）、稳定性（鲁棒性）、可扩展性
	有度、有条件的（可读性、效率、易用性）
	



*/
