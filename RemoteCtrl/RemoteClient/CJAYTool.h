#pragma once
#include <Windows.h>
#include <string>
#include <atlimage.h>//CImage

class CCJAYTool
{
public:
	inline static void Dump(BYTE* pData, size_t nSize) {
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

	//将传入的二进制数据（strBuffer）解析为图像，并加载到 CImage对象中,失败返回-1,成功时返回 S_OK（HRESULT类型，其值为 ​0
	static int Byte2Image(CImage& image, const std::string& strBuffer) {
		BYTE* pData = (BYTE*)strBuffer.c_str();
		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, 0);//申请全局内存
		if (hMem == nullptr) {
			TRACE("内存不足了!\r\n");
			Sleep(1);
			return -1;
		}
		IStream* pStream = nullptr;
		HRESULT hRet = CreateStreamOnHGlobal(hMem, TRUE, &pStream);
		if (hRet == S_OK) {
			ULONG length = 0;
			pStream->Write(pData, strBuffer.size(), &length);
			LARGE_INTEGER bg = { 0 };
			pStream->Seek(bg, STREAM_SEEK_SET, NULL);//跳转到流的开头
			if ((HBITMAP)image != NULL) image.Destroy();
			image.Load(pStream);
		}
		return hRet;
	}

	static std::string GetErrInfo(int wsaErrCode) {
		std::string ret;
		LPVOID lpMsgBuf = NULL;//指向一个缓冲区，用于存储系统生成的错误消息。
		FormatMessage(
			FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER,
			NULL,
			wsaErrCode,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPTSTR)&lpMsgBuf, 0, NULL);
		ret = (char*)lpMsgBuf;
		LocalFree(lpMsgBuf);
		return ret;
	}
};

