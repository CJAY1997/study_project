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
void udp_server() {
	printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	SOCKET sock = socket(PF_INET, SOCK_DGRAM, 0);
	while (sock == INVALID_SOCKET) {
		printf("Server: %s(%d):%s Create sock ERROR (%d)!!!\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError());
		return;
	}
	std::list<sockaddr_in> lstclients{};
	sockaddr_in server{}, client{};
	/*memset(&server,0,sizeof(server));
	memset(&client,0,sizeof(client));*/
	server.sin_family = AF_INET;
	server.sin_port = htons(20000);
	server.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(sock, (sockaddr*)&server, sizeof(server)) == -1) {
		printf("Server: %s(%d):%s Bind sock ERROR!!!\r\n", __FILE__, __LINE__, __FUNCTION__);
		closesocket(sock);
		return;
	}
	printf("Server: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, server.sin_addr.s_addr, ntohs(server.sin_port));
	/*std::string buf;//不推荐
	buf.resize(1024*256);
	memset((char*)buf.c_str(), 0, buf.size());*/
	std::string buf(1024 * 256, '\0');  // 直接初始化为全零
	int len = sizeof(client);
	int ret = 0;
	while (!_kbhit()) {//用来检测键盘是否有按键被按下
		ret = recvfrom(sock, (char*)buf.c_str(), buf.size(), 0, (sockaddr*)&client, &len);//recvfrom()- 用于UDP,recv()- 用于TCP
		if (ret > 0) {
			if (lstclients.empty()) {
				lstclients.push_back(client);
				printf("Server receive: %s(%d):%s ip:%08X port:%d\r\n", __FILE__, __LINE__, __FUNCTION__, client.sin_addr.s_addr, ntohs(client.sin_port));
				ret = sendto(sock, (char*)buf.c_str(), ret, 0, (sockaddr*)&client, len);
				printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
			}
			//CCJAYTool::Dump((BYTE*)buf.c_str(), ret, "UDP Server Receive");
			else {
				memcpy((void*)buf.c_str(), &lstclients.front(), sizeof(lstclients.front()));
				ret = sendto(sock, (char*)buf.c_str(), sizeof(lstclients.front()), 0, (sockaddr*)&client, len);

			}
			
		}
		else {
			printf("Server: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
		}
		Sleep(1);
	}
	closesocket(sock);
	printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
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
		std::string msg = "helloworld!\r\n";
		int ret = sendto(sock, msg.c_str(), msg.size(), 0, (sockaddr*)&server, sizeof(server));
		printf("host Client: %s(%d):%s ret=%d\r\n", __FILE__, __LINE__, __FUNCTION__, ret);
		if (ret > 0) {
			msg.resize(1024, '0');          // 扩展到1024，新增部分用'0'填充
			std::fill(msg.begin(), msg.end(), '0');  // 确保所有字符都是'0'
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
				ret = sendto(sock, (char*)msg.c_str(),msg.size(),0,(sockaddr*)paddr,sizeof(sockaddr_in));
				printf("从客户端发送结果: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			}
		}
	}
	closesocket(sock);
}

//int wmain(int argc, TCHAR* argv[]);
//int _tmain(int argc, TCHAR* argv[]);//字符集自动切换
int main(int argc, char* argv[]) {
	if (!CCJAYTool::Init()) return 1;
	initsock();

	if (argc == 1) {
		char wstrDir[MAX_PATH]{};
		GetCurrentDirectory(MAX_PATH, wstrDir);
		STARTUPINFO si{};
		PROCESS_INFORMATION pi{};
		string strCmd = argv[0];
		strCmd += " 1";
		//BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, wstrDir, &si, &pi);//CREATE_NEW_CONSOLE:使用 CREATE_NEW_CONSOLE 创建新的控制台窗口，适合需要用户交互的情况。使用 0 共享当前控制台，适合不需要用户交互的情况。
		BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, 0, NULL, wstrDir, &si, &pi);
		if (bRet) {
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
			TRACE("进程ID:%d\r\n", pi.dwProcessId);
			TRACE("线程ID:%d\r\n", pi.dwThreadId);
			strCmd += " 2";
			BOOL bRet = CreateProcess(NULL, (LPSTR)strCmd.c_str(), NULL, NULL, FALSE, 0, NULL, wstrDir, &si, &pi);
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
	clearsock();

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
