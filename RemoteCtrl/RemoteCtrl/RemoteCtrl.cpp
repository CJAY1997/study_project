// RemoteCtrl.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#include "pch.h"
#include "framework.h"
#include "RemoteCtrl.h"
#include "ServerSocket.h"
#include <direct.h>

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
void Dump(BYTE* pData, size_t nSize) {
    std::string strOut;
    for (size_t i = 0; i < nSize; i++) {
        char buf[8] = "";
        if (i > 0 && i % 16 == 0) strOut += "\n";//每隔16个字符加换行符
        snprintf(buf, sizeof(buf), "%02X ", pData[i] & 0xFF);//将pData输出到buffer,按格式化%02X=2位大写十六进制，补零，加空格
        strOut += buf;
    }
    strOut += "\n";
    OutputDebugStringA(strOut.c_str());//Windows API 提供的调试输出函数，用于在 ​调试器​（如 Visual Studio 的“输出窗口”）或 ​调试工具​（如 DebugView）中打印字符串信息
}

int MakeDriverInfo() {//1==>A 2==>B 3==>C... 26==>Z
    std::string result;
    for (int i = 1; i <= 26; i++) {
        if (_chdrive(i) == 0) {//_chdrive()改变change当前驱动器,失败返回0,成功说明驱动存在
            if (result.size() > 0)
                result += ',';
            result += 'A' + i - 1;
        }
    }
	OutputDebugStringA(result.c_str());
    CPacket pack(1, (BYTE*)result.c_str(), result.size());//打包
    Dump((BYTE*)pack.Data(),pack.size());
    //CServerSocket::getInstance()->Send(pack);
    return 0;
}
#include <stdio.h>
#include <io.h>
#include <list>

typedef struct file_info{
    file_info() {
        IsInvalid = FALSE;
        IsDirectory = -1;
        BOOL HasNext = TRUE;
        memset(szFileName, 0, sizeof(szFileName));
    }
    BOOL IsInvalid;//是否有效
    BOOL IsDirectory;//是否为目录 0 否 1 是
    BOOL HasNext;//是否还有后续 0 没有 1有
    char szFileName[256];//文件名
    
}FILEINFO,*PFILEINFO;

int MakeDirectoryInfo() {
    std::string strPath;
    //std::list<FILEINFO> lstFileInfos;
    if (CServerSocket::getInstance()->GetFilePath(strPath)==false) {
        OutputDebugString(_T("当前的命令,不是获取文件列表,命令解析错误!!"));
        return -1;
    }
    if (_chdir(strPath.c_str())!=0) {
        FILEINFO finfo;
        finfo.IsInvalid = TRUE;
        finfo.IsDirectory = TRUE;
        finfo.HasNext = FALSE;
        memcpy(finfo.szFileName, strPath.c_str(), strPath.size());
        //lstFileInfos.push_back(finfo);
        CPacket pack(2,(BYTE*)&finfo,sizeof(finfo));
        CServerSocket::getInstance()->Send(pack);
        OutputDebugString(_T("没有权限,访问目录!!"));
        return -2;
    }
    _finddata_t fdata;
    int hfind = 0;
    if ((hfind=_findfirst("*", &fdata))==-1) {
        OutputDebugString(_T("没有找到任何文件!!"));
        return -3;
    }

    do {
        FILEINFO finfo;
        finfo.IsDirectory = (fdata.attrib&_A_SUBDIR)!=0;
        memcpy(finfo.szFileName, fdata.name, strlen(fdata.name));
        //lstFileInfos.push_back(finfo);
		CPacket pack(2, (BYTE*)&finfo, sizeof(finfo));
		CServerSocket::getInstance()->Send(pack);
    } while (!_findnext(hfind, &fdata));
    //发送信息到控制端
    FILEINFO finfo;
    finfo.HasNext = FALSE;
	CPacket pack(2, (BYTE*)&finfo, sizeof(finfo));
	CServerSocket::getInstance()->Send(pack);
    return 0;
}

int RunFile() {
	std::string strPath;
    CServerSocket::getInstance()->GetFilePath(strPath);
    ShellExecuteA(NULL, NULL, strPath.c_str(), NULL,NULL,SW_SHOWNORMAL);//Windows API 中的一个关键函数，用于 ​执行外部程序、打开文件/文件夹或访问 URL (相当于双击了图标)
	CPacket pack(3, NULL, 0);
	CServerSocket::getInstance()->Send(pack);
    return 0;
}
//#pragma warning(disable:4996)  /fopen sprintf strcpy strstr 会在Linux下报这个警告
int DownloadFile() {
	std::string strPath;
	CServerSocket::getInstance()->GetFilePath(strPath);
    long long data{};
    FILE* pFile = NULL;
    errno_t err = fopen_s(&pFile, strPath.c_str(), "rb");//1.使用fopen的话.属性-C/C++预处理器加上_CRT_SECURE宏 2.#pragma warning(disable:4996)
    if (err != 0 || pFile == NULL) {//打开文件失败则发送空
		CPacket pack(4, (BYTE*)&data, 8);
		CServerSocket::getInstance()->Send(pack);
        return -1;
    }
    if (pFile != NULL) {
		fseek(pFile, 0, SEEK_END);//fseek 函数用于移动文件指针的位置
		data = _ftelli64(pFile);//_ftelli64 函数用于获取当前文件指针的位置，返回值为当前指针到文件开头的字节数。
		CPacket head(4, (BYTE*)&data, 8);
		fseek(pFile, 0, SEEK_SET);// 重置文件指针到开头
		char buffer[1024]{};
		size_t rlen{};
		do {
			rlen = fread(buffer, 1, 1024, pFile);//返回成功读取的数据项数量
			CPacket pack(4, (BYTE*)buffer, rlen);
			CServerSocket::getInstance()->Send(pack);
		} while (rlen >= 1024);
        fclose(pFile);
    }
	CPacket pack(4, NULL, 0);//收到空代表结尾
	CServerSocket::getInstance()->Send(pack);
	return 0;
}

int main()
{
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
        else
        {//1 进度的可控性 2 对接的方便性 3 可行性评估,提早暴露风险
            // TODO: socket \ bind \ listen \ accept \ read \ write \ close
            // 套接字初始化
   //         CServerSocket* pserver = CServerSocket::getInstance();
   //         int count = 0;
			//if (pserver->InitSocket() == false) {
			//	MessageBox(NULL, _T("网络初始化异常,未能成功初始化,请检查网络状态!"), _T("网络初始化失败"), MB_OK | MB_ICONERROR);
			//	exit(0);
			//}
   //         while (pserver != NULL) {
			//	if (pserver->AcceptClient() == false) {
			//		if (count >= 3) {
			//			MessageBox(NULL, _T("多次无法正常接入用户,结束程序"), _T("接入用户失败!"), MB_OK | MB_ICONERROR);
			//			exit(0);
			//		}
			//		MessageBox(NULL, _T("无法正常接入用户,自动重试"), _T("接入用户失败"), MB_OK | MB_ICONERROR);
			//		count++;
			//	}
   //             int ret = pserver->DealCommand();
   //             //TODO:
   //         }
            //全局的静态变量
            int nCmd = 1;
            switch (nCmd) {
            case 1://查看磁盘分区
                MakeDriverInfo();
                break;
            case2://查看指定目录下的文件
				MakeDirectoryInfo();
				break;
			case3://打开文件
                RunFile();
				break;
			case4://下载文件
                DownloadFile();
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
