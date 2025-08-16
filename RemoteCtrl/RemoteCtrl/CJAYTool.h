#pragma once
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
};

