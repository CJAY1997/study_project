#include "pch.h"
#include "framework.h"
#include "Command.h"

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
	CString strSubKey = _T("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run");
	//std::string strCmd = "mklink " + std::string(sSys) + "RemoteCtrl.exe" + std::string(sPath) + strExe;
	std::string strCmd = "cmd /K mklink " + std::string(sSys) + strExe + std::string(sPath) + strExe;
	int ret = system(strCmd.c_str());
	TRACE("ret=%d\r\n", ret);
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

/*
改bug的思路
0 观察现象
1 先确定范围
2 分析错误的可能性
3 调试或者打印日志,排查错误
4.处理错误
5.验证/长时间验证/多次验证/多条件验证
*/
void WriteStartUpDir(const CString& strPath) {
	CString strCmd = GetCommandLine();//返回当前进程的完整命令行字符串的指针,包括启动参数,为了防止有启动参数,所以可以换成GetModuleFileName()
	strCmd.Replace(_T("\""), _T(""));
	BOOL ret = CopyFile(strCmd, strPath, FALSE);
	// fopen CFile system(copy) CopyFile OpenFile
	if (ret == FALSE) {
		MessageBox(NULL, _T("复制文件夹,是否权限不足?\r\n"), _T("错误"), MB_ICONERROR | MB_TOPMOST);
		::exit(0);
	}
}

void ChooseAutoInvoke() {
	TCHAR wcsSystem[MAX_PATH] = _T("");
	//获取用户名
	TCHAR szUserName[UNLEN + 1]; // 缓冲区
	DWORD dwSize = UNLEN + 1;    // 缓冲区大小
	GetUserName(szUserName, &dwSize);
	// 使用 Format 方法正确构造路径
	CString strPath;
	strPath.Format(_T("C:\\Users\\%s\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\RemoteCtrl.exe"),
		szUserName);
	if (PathFileExists(strPath)) {
		return;
	}
	CString strInfo = _T("该程序只允许用于合法的涌入!\n");
	strInfo += _T("继续运行该程序,将使得这台机器处于被监控状态!\n");
	strInfo += _T("如果你不希望这样，请按“取消”按钮，退出程序。\n");
	strInfo += _T("按下“是”按钮，该程序将被复制到你的机器上，并随系统启动而自动运行！\n");
	strInfo += _T("按下“否”按钮，程序只运行一次，不会在系统内留下任何东西！\n");
	int ret = MessageBox(NULL, strInfo, _T("警告"), MB_YESNOCANCEL | MB_ICONWARNING | MB_TOPMOST);
	if (ret == IDYES) {
		//WriteRegisterTable();
		WriteStartUpDir(strPath);
	}
	else if (ret == IDCANCEL) {
		::exit(0);
	}
}

void ShowError() {
	LPVOID	lpMessageBuf = NULL;
	//strerror(errno);//标准C语言库
	FormatMessageW(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER,
		NULL, GetLastError(),
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPWSTR)&lpMessageBuf, 0, NULL);
	OutputDebugString(lpMessageBuf);
	LocalFree(lpMessageBuf);
}

bool IsAdmin() {
	HANDLE hToken = NULL;
	if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {//获取token
		ShowError();
		return false;
	}
	TOKEN_ELEVATION eve;
	DWORD len = 0;
	if (GetTokenInformation(hToken, TokenElevation, &eve, sizeof(eve), &len) == FALSE) {//根据token获取info
		ShowError();
		return false;
	}
	CloseHandle(hToken);
	if (len == sizeof(eve)) {
		return eve.TokenIsElevated;//根据token判断结果
	}
	printf("length of tokeninfomation is %d\r\n", len);
	return false;
}

int main() {
	if (IsAdmin()) {
		OutputDebugString("current is run as adminstor\r\n");
	}
	else {
		OutputDebugString("current is not run as adminstor\r\n");
	}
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
		else {
			CCommand cmd;
			ChooseAutoInvoke();
			CServerSocket* pserver = CServerSocket::getInstance();
			int ret = pserver->Run(&CCommand::RunCommand, &cmd);//?第一个参数类型不对吧,为什么要是静态的
			switch (ret) {
			case -1://网络初始化异常
				break;
			case -2:
				MessageBox(NULL, _T("多次无法正常接入用户,结束程序"), _T("接入用户失败!"), MB_OK | MB_ICONERROR);
				break;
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
