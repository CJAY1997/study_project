#pragma once
class CCJAYTool
{
public:
	static void Dump(BYTE* pData, size_t nSize) {
		OutputDebugStringA("Control Dump Start:\r\n");
		std::string strOut;
		for (size_t i = 0; i < nSize; i++) {
			char buf[8] = "";
			if (i > 0 && i % 16 == 0) strOut += "\n";//每隔16个字符加换行符
			snprintf(buf, sizeof(buf), "%02X ", pData[i] & 0xFF);//将pData输出到buffer,按格式化%02X=2位大写十六进制，补零，加空格
			strOut += buf;
		}
		strOut += "\n";
		OutputDebugStringA(strOut.c_str());//Windows API 提供的调试输出函数，用于在 ​调试器​（如 Visual Studio 的“输出窗口”）或 ​调试工具​（如 DebugView）中打印字符串信息
		OutputDebugStringA("Control Dump End!\r\n");
	}

	static void ShowError() {
		//LPSTR lpMessageBuf = NULL;
		////strerror(errno);//标准C语言库
		//FormatMessageA(
		//	FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER,
		//	NULL, GetLastError(),
		//	MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		//	(LPSTR)&lpMessageBuf, 0, NULL);
		//OutputDebugString(lpMessageBuf);
		//MessageBoxA(NULL, lpMessageBuf, _T("ShowError:发生错误"), MB_ICONERROR);
		//LocalFree(lpMessageBuf);
		DWORD dwError = GetLastError();
		LPSTR lpMsgBuf = nullptr;

		FormatMessageA(
			FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			NULL,
			dwError,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPSTR)&lpMsgBuf,
			0, NULL);

		CStringA errMsg;
		if (lpMsgBuf) {
			errMsg.Format("错误代码: %u\n错误描述: %s", (UINT)dwError, lpMsgBuf);
		}
		else {
			errMsg.Format("错误代码: %u\n错误描述: 未知错误", (UINT)dwError);
		}

		MessageBoxA(NULL, errMsg, "登录错误", MB_OK | MB_ICONERROR);

		if (lpMsgBuf) {
			LocalFree(lpMsgBuf);
		}
	}

	static bool IsAdmin() {
		HANDLE hToken = NULL;
		if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {//获取token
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

	static bool RunAsAdmin() { // 需要安全策略里开启Administrator账户 禁止空密码,只能登录控制台
		STARTUPINFOW si = { 0 }; //指定新进程的主窗口外观、标准句柄等。= {0}将其所有成员初始化为零，并将cb成员设置为结构体的大小（这是必需的）。
		si.cb = sizeof(STARTUPINFOW);
		PROCESS_INFORMATION pi = { 0 }; //函数成功后会在这里返回新进程及其主线程的句柄和ID。
		TCHAR sPath[MAX_PATH] = _T("");
		GetModuleFileName(NULL, sPath, MAX_PATH);
		BOOL ret = CreateProcessWithLogonW(LPCWSTR(L"Administrator"), NULL, LPCWSTR(L"1"), LOGON_WITH_PROFILE, NULL, (LPWSTR)sPath, CREATE_UNICODE_ENVIRONMENT, NULL, NULL, &si, &pi);
		if (!ret) {
			MessageBoxW(NULL, (LPWSTR)sPath, L"管理员权限进程创建失败", 0);
			ShowError();
			return false;
		}
		else {
			MessageBoxW(NULL, (LPWSTR)sPath, L"管理员权限进程创建成功", 0);
			return true;
		}
		WaitForSingleObject(pi.hProcess, INFINITE);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);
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

	static void WriteStartUpDir(const CString& strPath) {
		//CString strCmd = GetCommandLine(); //返回当前进程的完整命令行字符串的指针,包括启动参数,为了防止有启动参数,所以可以换成GetModuleFileName()
		//strCmd.Replace(_T("\""), _T(""));
		TCHAR sPath[MAX_PATH] = _T("");
		GetModuleFileName(NULL, sPath, MAX_PATH);
		BOOL ret = CopyFile(sPath, strPath, FALSE);
		// fopen CFile system(copy) CopyFile OpenFile
		if (ret == FALSE) {
			MessageBox(NULL, _T("复制文件夹,是否权限不足?\r\n"), _T("错误"), MB_ICONERROR | MB_TOPMOST);
			::exit(0);
		}
	}
};
