#pragma once
#include "pch.h"
#include "framework.h"
#include "Packet.h"
#include <list>

typedef void (*SOCK_CALLBACK)(void*, int, std::list<CPacket>&, CPacket&);

class CServerSocket {
public:
	static CServerSocket* getInstance() {
		if (m_instance == NULL)
		{
			m_instance = new CServerSocket();
		}
		return m_instance;
	}
	
	int Run(SOCK_CALLBACK callback, void* arg, short port = 9527) {
		//1 进度的可控性 2 对接的方便性 3 可行性评估,提早暴露风险
			// TODO: socket \ bind \ listen \ accept \ read \ write \ close
			// 套接字初始化
		bool ret=InitSocket(port);
		if (ret == false)return -1;
		std::list<CPacket> lstPackets;
		m_callback = callback;
		m_arg = arg;
		int count = 0;
		while (true) {
			if (AcceptClient()==false) {
				if (count >= 3) return -2;
			}
			count++;
			int ret = DealCommand();
			if (ret > 0) {
				m_callback(m_arg, ret, lstPackets, m_packet);//调用函数指针
				while (lstPackets.size() > 0) {
					Send(lstPackets.front());
					lstPackets.pop_front();
				}
			}
			CloseClient();
		}
	}

protected:
	bool InitSocket(short port) {
		if (m_sock == -1)return false;
		sockaddr_in serv_adr;
		memset(&serv_adr, 0, sizeof(serv_adr));
		serv_adr.sin_family = AF_INET;
		serv_adr.sin_addr.s_addr = INADDR_ANY;
		serv_adr.sin_port = htons(port);
		//绑定
		if (bind(m_sock, (sockaddr*)&serv_adr, sizeof(serv_adr)) == -1) {
			return false;
		}
		if (listen(m_sock, 1) == -1) {
			return false;
		}
		return true;
	}

	bool AcceptClient() {
		TRACE("enter AcceptClient\r\n");
		sockaddr_in client_adr{};
		int cli_sz = sizeof(client_adr);
		m_client = accept(m_sock, (sockaddr*)&client_adr, &cli_sz);
		TRACE("m_client = %d\r\n", m_client);
		if (m_client == -1) return false;
		return true;
	}
	int DealCommand() {
		if (m_client == -1)return -1;
		char* buffer = new char[BUFFER_SIZE];
		if (buffer == NULL) {
			TRACE("内存不足!\r\n");
			return -2;
		}
		memset(buffer, 0, BUFFER_SIZE);
		size_t index = 0; //累计的未处理数据长度,解析失败累计数据
		while (true) {
			size_t len = recv(m_client, buffer + index, BUFFER_SIZE - index, 0);
			if ((len < 0)&&(index==0)) {// len==0 连接断开但不退出,继续处理buffer中未处理的数据
				delete[] buffer;
				return -1;
			}
			TRACE("recv : %d\r\n", len);  // debug接收数据正常
			index += len;// 更新总未处理数据长度
			len = index;
			m_packet = CPacket((BYTE*)buffer, len); //问题在这
			if (len > 0) {
				memmove(buffer, buffer + len, BUFFER_SIZE - len);//将后面解析到的有用数据移动到前面(删除废数据,如果有的话)*dest**​：目标内存地址（拷贝到哪）。​** src** ​：源内存地址（从哪拷贝）。​** count** ​：要拷贝的字节数。
				index -= len;
				delete[] buffer;
				return m_packet.sCmd;
			}
		}
		delete[] buffer;
		return -1;
	}
	bool Send(const char* pData, size_t nSize) {
		if (m_client == -1) return false;
		return send(m_client, pData, nSize, 0) > 0;
	}
	bool Send(CPacket& pack) {
		if (m_client == -1) return false;
		//Dump((BYTE*)pack.Data(), pack.Size());
		int ret = send(m_client, pack.Data(), pack.Size(), 0);
		return ret> 0;
	}
	bool GetFilePath(std::string& strPath) {
		//if ((m_packet.sCmd == 2) || (m_packet.sCmd == 3) || (m_packet.sCmd == 4))
		if (((m_packet.sCmd >= 2) && (m_packet.sCmd <= 4))||(m_packet.sCmd == 9)) 
		{
			strPath = m_packet.strData;
			return true;
		}
		return false;
	}
	bool GetMouseEvent(MOUSEEV& mouse) {
		if (m_packet.sCmd == 5) {
			memcpy((void*)&mouse, m_packet.strData.c_str(), sizeof(MOUSEEV));//??
			return true;
		}
		return false;
	}
	CPacket& GetPacket() {
		return m_packet;
	}
	void CloseClient() {
		if (m_client != INVALID_SOCKET) {
			closesocket(m_client);
			m_client = INVALID_SOCKET;
		}
	}
private:
	SOCK_CALLBACK m_callback;
	void* m_arg;
	static CServerSocket* m_instance;
	SOCKET m_client;
	SOCKET m_sock;
	CPacket m_packet;
	CServerSocket& operator=(const CServerSocket& ss) {}
	CServerSocket(const CServerSocket& ss) {
		m_sock = ss.m_sock;
		m_client = ss.m_client;
	}
	CServerSocket() {
		m_client = INVALID_SOCKET;
		if (InitSockEnv() == false) {
			MessageBox(NULL, _T("无法初始化套接字环境,请检查网络设置"), _T("初始化错误!"), MB_OK | MB_ICONERROR);
			exit(0);
		}
		m_sock = socket(PF_INET, SOCK_STREAM, 0);
	}
	~CServerSocket() {
		WSACleanup();
		closesocket(m_sock);
	}
	bool InitSockEnv() {
		WSADATA data;
		if (WSAStartup(MAKEWORD(1, 1), &data) != 0) {
			return false;
		}
		return true;
	}
	static void releaseInstance() {//为什么要加临时变量
		if (m_instance != NULL) {
			CServerSocket* tmp = m_instance;
			m_instance = NULL;
			delete tmp;
		}
	}
	
	class CHelper {
	public:
		CHelper() {
			CServerSocket::getInstance();
		}
		~CHelper() {
			CServerSocket::releaseInstance();
		}
	};
	static CHelper m_helper;
};

//extern CServerSocket server;