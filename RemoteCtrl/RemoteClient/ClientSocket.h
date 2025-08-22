#pragma once
#include "pch.h"
#include "framework.h"
#include <string>
#include <vector>
#include <map>
#include <list>
//#define BUFFER_SIZE 2048000
constexpr size_t BUFFER_SIZE = 2048000;

std::string GetErrInfo(int wsaErrCode);

typedef struct MouseEvent {
	MouseEvent() {
		nAction = 0;
		nButton = -1;
		ptXY.x = 0;
		ptXY.y = 0;
	}
	WORD nAction;//点击\移动\双击
	WORD nButton;//左键\右键\中键
	POINT ptXY;//坐标 是Win32 Api, CPoint是MFC类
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

#pragma pack(push) // 保存对齐状态
#pragma pack(1) //强制1字节对齐（无填充)//类似于字符串,方便解析

class CPacket {
public:
	CPacket() :sHead(0), nLength(0), sCmd(0), sSum(0), hEvent() {}
	CPacket(WORD nCmd, const BYTE* pData, size_t nSize, HANDLE hEvent) {//打包
		sHead = 0xFEFF;
		nLength = nSize + 4; // 
		sCmd = nCmd;
		if (nSize > 0) {
			strData.resize(nSize);
			memcpy(&strData[0], pData, nSize);
		}
		else {
			strData.clear();
		}
		sSum = 0;
		for (size_t j = 0; j < strData.size(); j++) {
			sSum += BYTE(strData[j]) & 0xFF;
		}
		this->hEvent = hEvent;
	}
	//拷贝构造函数
	CPacket(const CPacket& other) {
		sHead = other.sHead;
		nLength = other.nLength;
		sCmd = other.sCmd;
		strData = other.strData;
		sSum = other.sSum;
		hEvent = other.hEvent;
	}
	//解包
	CPacket(const BYTE* pData, size_t& nSize) :hEvent(INVALID_HANDLE_VALUE) {//解包 nSize:如果成功，变为实际包长；如果失败，变为 0。
		size_t i = 0;
		for (; i < nSize; i++) {
			if (*(WORD*)(pData + i) == 0xFEFF) {
				sHead = *(WORD*)(pData + i);
				i += 2;
				break;
			}
		}
		if (i + 4 + 2 + 2 > nSize) {
			nSize = 0;
			return;
		}
		nLength = *(DWORD*)(pData + i); i += 4;
		if (nLength + i > nSize) {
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
		WORD sum = 0;
		for (size_t j = 0; j < strData.size(); j++) {
			sum += BYTE(strData[j]) & 0xFF;
		}
		if (sum == sSum) {
			nSize = i;
			return;
		}
		nSize = 0;
	}
	CPacket& operator=(const CPacket& other) {//重载=运算符
		if (this != &other) {
			sHead = other.sHead;
			nLength = other.nLength;
			sCmd = other.sCmd;
			strData = other.strData;
			sSum = other.sSum;
			hEvent = other.hEvent;
		}
		return *this;
	}
	int Size() { return nLength + 6; }
	const char* Data(std::string& strOut) const {
		strOut.resize(nLength + 6);
		BYTE* pData = (BYTE*)strOut.c_str();
		*(WORD*)pData = sHead; pData += 2;
		*(DWORD*)(pData) = nLength; pData += 4;
		*(WORD*)pData = sCmd; pData += 2;
		memcpy(pData, strData.c_str(), strData.size()); pData += strData.size();
		*(WORD*)pData = sSum;
		return strOut.c_str();
	}
	~CPacket() {}
public:
	WORD sHead;//固定位0xFEFF   2
	DWORD nLength;//包长度(从控制命令开始,到和校验结束) 4 + nLength
	WORD sCmd;//控制命令  2 最大2^16-1=65535
	std::string strData;//包数据
	WORD sSum;//和校验  2
	//std::string strOut;//整个包的数据
	HANDLE hEvent;
};
#pragma pack(pop)

class CClientSocket {
public:
	static CClientSocket* getInstance() {
		if (m_instance == NULL)
		{
			m_instance = new CClientSocket();
			TRACE("CClientSocket size is %zu\r\n", sizeof(*m_instance));
		}
		return m_instance;
	}
	bool InitSocket() {
		if (m_sock != INVALID_SOCKET) CloseSocket();
		m_sock = socket(PF_INET, SOCK_STREAM, 0);
		if (m_sock == -1)return false;
		sockaddr_in serv_adr;
		memset(&serv_adr, 0, sizeof(serv_adr));
		serv_adr.sin_family = AF_INET;
		TRACE("addr %08X nIP %08X\r\n", inet_addr("127.0.0.1"), m_nIP);
		serv_adr.sin_addr.s_addr = htonl(m_nIP);
		serv_adr.sin_port = htons(m_nPort);
		if (serv_adr.sin_addr.s_addr == INADDR_NONE) {
			AfxMessageBox("指定的IP地址,不存在!");
			return false;
		}
		int ret = connect(m_sock, (sockaddr*)&serv_adr, sizeof(serv_adr));
		if (ret == -1) {
			AfxMessageBox("连接失败");
			TRACE("连接失败:%d %s\r\n", WSAGetLastError(), GetErrInfo(WSAGetLastError()).c_str());
			return false;
		}
		return true;
	}

	int DealCommand() {//接收服务端发来的数据，并且将数据放入缓冲区m_packet
		if (m_sock == -1)return -1;

		char* buffer = m_buffer.data();
		static size_t index = 0; //累计的未处理数据长度,解析失败累计数据

		while (true) {//无丢包, 一边接收一边解析
			TRACE(" index = %d(0x%08X)\r\n", index);
			size_t len = recv(m_sock, buffer + index, BUFFER_SIZE - index, 0);
			if (((int)len <= 0) && ((int)index <= 0)) {
				return -1;
			}
			TRACE("client recv len = %d(0x%08X) index = %d(0x%08X)\r\n", len, len, index, index);
			index += len;// 更新总未处理数据长度
			len = index;
			TRACE("client recv len = %d(0x%08X) index = %d(0x%08X)\r\n", len, len, index, index);
			m_packet = CPacket((BYTE*)buffer, len);
			TRACE("Client recv Command %d\r\n", m_packet.sCmd);
			if (len > 0) {
				memmove(buffer, buffer + len, index - len);
				index -= len;
				return m_packet.sCmd;
			}
		}
		return -1;
	}

	bool SendPacket(const CPacket& pack, std::list<CPacket>& lstPacks) {
		if (m_sock == INVALID_SOCKET) {
			if (InitSocket() == false) return false;
			_beginthread(&CClientSocket::threadEntry, 0, this);
		}
		m_lstSend.push_back(pack);
		WaitForSingleObject(pack.hEvent, INFINITE);//阻塞在这了
		std::map<HANDLE, std::list<CPacket>>::iterator it = m_mapAck.find(pack.hEvent);
		if (it != m_mapAck.end()) {
			std::list<CPacket>::iterator i;
			for (i = it->second.begin(); i != it->second.end(); i++) {
				lstPacks.push_back(*i);
			}
			m_mapAck.erase(it);
			return true;
		}
		return false;
	}

	bool GetFilePath(std::string& strPath) {
		//if ((m_packet.sCmd == 2) || (m_packet.sCmd == 3) || (m_packet.sCmd == 4))
		if ((m_packet.sCmd >= 2) && (m_packet.sCmd <= 4)) {
			strPath = m_packet.strData;
			return true;
		}
		return false;
	}

	bool GetMouseEvent(MOUSEEV& mouse) {
		if (m_packet.sCmd == 5) {
			memcpy(&mouse, m_packet.strData.c_str(), sizeof(MOUSEEV));//??
			return true;
		}
		return false;
	}

	CPacket& GetPacket() { return m_packet; }

	void CloseSocket() {
		closesocket(m_sock);
		m_sock = INVALID_SOCKET;
	}

	void UpdateAddress(int nIP, int nPort) {
		if ((m_nIP != nIP) || (m_nPort = nPort)) {
			m_nIP = nIP;
			m_nPort = nPort;
		}
	}
private:
	static CClientSocket* m_instance;
	std::list<CPacket> m_lstSend;//发送列表
	std::map<HANDLE, std::list<CPacket>> m_mapAck;//不用vector:list不会因为Cpaket数量变多消耗时间变大,list时间差不多
	//std::vector在末尾插入和删除操作非常快（摊销 O(1)），但在中间或开头插入和删除会导致大量元素搬移，性能较差（O(n)）。
	//std::list在任何位置插入和删除操作都是 O(1)，只需调整指针，但需要先找到插入或删除位置（O(n)）。
	//如果需要快速随机访问：选择 std::vector 或数组。如果需要频繁插入和删除：选择 std::list，但注意其随机访问性能较差。O(n)
	int m_nIP;//地址
	int m_nPort;//端口
	std::vector<char> m_buffer;
	SOCKET m_sock;
	CPacket m_packet;
	static void threadEntry(void* arg);
	void threadFunc();
	bool Send(const char* pData, size_t nSize) {
		if (m_sock == -1) return false;
		return send(m_sock, pData, nSize, 0) > 0;
	}

	bool Send(const CPacket& pack) {
		TRACE("m_sock = %d\r\n", m_sock);
		if (m_sock == -1) return false;
		std::string strOut;
		pack.Data(strOut);//strOut是传出参数
		return send(m_sock, strOut.c_str(), strOut.size(), 0) > 0;
	}

	CClientSocket& operator=(const CClientSocket& other) {}
	CClientSocket(const CClientSocket& other) {
		m_sock = other.m_sock;
		m_nIP = other.m_nIP;
		m_nPort = other.m_nPort;
	}
	CClientSocket() : m_nIP(INADDR_ANY), m_nPort(0), m_sock(INVALID_SOCKET)
	{
		if (InitSockEnv() == FALSE) {
			MessageBox(NULL, _T("无法初始化套接字环境,请检查网络设置"), _T("初始化错误!"), MB_OK | MB_ICONERROR);
			exit(0);
		}
		m_buffer.resize(BUFFER_SIZE);
		memset(m_buffer.data(), 0, BUFFER_SIZE);
	}
	~CClientSocket() {
		WSACleanup();
		m_sock = INVALID_SOCKET;
		closesocket(m_sock);
	}
	bool InitSockEnv() {
		WSADATA data;
		if (WSAStartup(MAKEWORD(1, 1), &data) != 0) {
			return false;
		}
		return true;
	}
	static void releaseInstance() {//为什么不直接delete m_instance
		TRACE("CClientSocketr releaseInstance() had been called!\r\n");
		if (m_instance != NULL) {
			CClientSocket* tmp = m_instance;
			m_instance = NULL;
			delete tmp;
			TRACE("CClientSocket had been deleted!\r\n");
		}
	}
	class CHelper {
	public:
		CHelper() {
			CClientSocket::getInstance();
		}
		~CHelper() {
			CClientSocket::releaseInstance();
		}
	};
	static CHelper m_helper;
};