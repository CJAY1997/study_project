#pragma once
#include "pch.h"
#include "framework.h"
#pragma pack(push) // 保存对齐状态
#pragma pack(1) //强制1字节对齐（无填充)
//#define BUFFER_SIZE 4096
constexpr int BUFFER_SIZE = 2048000;

class CPacket {
public:
	CPacket() :sHead(0), nLength(0), sCmd(0), sSum(0) {}
	//拷贝构造函数
	CPacket(const CPacket& pack) {
		sHead = pack.sHead;
		nLength = pack.nLength;
		sCmd = pack.sCmd;
		strData = pack.strData;
		sSum = pack.sSum;
	}
	//打包
	CPacket(WORD nCmd, const BYTE* pData, size_t nSize) {
		sHead = 0xFEFF;
		nLength = nSize + 4; // 
		sCmd = nCmd;
		if (nSize > 0) {
			strData.resize(nSize);
			//memcpy((void*)strData.c_str(), pData, nSize);c_str()是只读的
			memcpy(&strData[0], pData, nSize);
		}
		else {
			strData.clear();//全部清空字符串内容
		}
		sSum = 0;
		for (size_t j = 0; j < strData.size(); j++) {
			sSum += BYTE(strData[j]) & 0xFF;
		}
	}

	CPacket(const BYTE* pData, size_t& nSize) {
		size_t i = 0;
		for (; i < nSize; i++) {
			if (*(WORD*)(pData + i) == 0xFEFF) {
				sHead = *(WORD*)(pData + i);
				i += 2;
				break;
			}//---------------------FEFF-------------------------
		}
		if (i + 4 + 2 + 2 > nSize) {//包数据可能不全,或者包头未能全部接收到
			nSize = 0;//?
			return;
		}
		nLength = *(DWORD*)(pData + i); i += 4;
		if (nLength + i > nSize) { //接收到的包不全,解析失败,返回
			nSize = 0;
			return;
		}
		sCmd = *(WORD*)(pData + i); i += 2;
		if (nLength > 4) {
			strData.resize(nLength - 2 - 2);
			memcpy(&strData[0], pData + i, nLength - 4);
			i += nLength - 4;
		}
		sSum = *(WORD*)(pData + i); i += 2;
		WORD sum{};
		for (size_t j = 0; j < strData.size(); j++) {
			sum += BYTE(strData[j]) & 0xFF;//BYTE()是调用 BYTE 的构造函数
		}
		if (sum == sSum) {
			nSize = i;//head2 length4 data...
			return;
		}
		nSize = 0;//表示没有解析到
	}

	CPacket& operator=(const CPacket& other) {//重载=运算符
		if (this != &other) {
			sHead = other.sHead;
			nLength = other.nLength;
			sCmd = other.sCmd;
			strData = other.strData;
			sSum = other.sSum;
		}
		return*this;
	}

	int Size() {return nLength + 6;}//包数据的大小

	const char* Data() {
		strOut.resize(nLength + 6);
		BYTE* pData = (BYTE*)strOut.c_str();
		*(WORD*)pData = sHead; pData += 2;
		*(DWORD*)(pData) = nLength; pData += 4;
		*(WORD*)pData = sCmd; pData += 2;
		size_t s = strData.size();
		memcpy(pData, strData.c_str(), strData.size());
		pData += strData.size();
		*(WORD*)pData = sSum;
		return strOut.c_str();
	}

	~CPacket() {}

public:
	WORD sHead;//固定位0xFEFF   2
	DWORD nLength;//包长度(从控制命令开始,到和校验结束)   4 + nLength
	WORD sCmd;//控制命令  2 最大2^16-1=65535
	std::string strData;//包数据
	WORD sSum;//和校验  2
	std::string strOut;//整个包的数据
};
#pragma pack(pop)

typedef struct MouseEvent {
	MouseEvent() {
		nAction = 0;
		nButton = -1;
		ptXY.x = 0;
		ptXY.y = 0;
	}
	WORD nAction;//点击\移动\双击
	WORD nButton;//左键\右键\中键
	POINT ptXY;//坐标
}MOUSEEV, * PMOUSEEV;

typedef struct file_info {
	file_info() {
		IsInvalid = FALSE;
		IsDirectory = -1;
		HasNext = TRUE;
		memset(szFileName, 0, sizeof(szFileName));
	}
	BOOL IsInvalid;//是否有效
	BOOL IsDirectory;//是否为目录 0 否 1 是
	BOOL HasNext;//是否还有后续 0 没有 1有
	char szFileName[256];//文件名

}FILEINFO, * PFILEINFO;