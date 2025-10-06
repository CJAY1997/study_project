#pragma once
#include "CThread.h"
#include "CQueue.h"

enum COperator {
	CNone,
	CAccept,
	CRecv,
	CSend,
	CError
};

class CServer;
class CClient;
typedef std::shared_ptr<CClient> PCLIENT;

class COverlapped {
public:
	OVERLAPPED m_overlapped;
	DWORD m_operator;//操作 参见COperator
	std::vector<char> m_buffer;//缓冲区
	ThreadWorker m_worker;//处理函数
	CServer* m_server;//服务器对象
	PCLIENT m_client;//对应的客户端
	WSABUF m_wsabuffer;
	virtual ~COverlapped() = default;
};

template<COperator op> class AcceptOverlapped;
typedef AcceptOverlapped<CAccept> ACCEPTOVERLAPPED;//模板实例化并typedef
template<COperator op>class RecvOverlapped;
typedef RecvOverlapped<CRecv> RECVOVERLAPPED;
template<COperator op>class SendOverlapped;
typedef SendOverlapped<CSend> SENDOVERLAPPED;
template<COperator op>class ErrorOverlapped;
typedef ErrorOverlapped<CError> ERROROVERLAPPED;

class CClient {
public:
	CClient();
	~CClient() {
		if (m_sock != INVALID_SOCKET) {
			closesocket(m_sock);
			m_sock = INVALID_SOCKET;
		}
		/*m_recv.reset();
		m_send.reset();*/
		m_accept.reset();
		m_buffer.clear();
	}

	void SetOverlapped(std::shared_ptr<CClient> ptr);

	operator SOCKET() {//CClient转换成SOCKET
		return m_sock;
	}
	operator PVOID() {//CClient转换成PVOID
		return &m_buffer[0];
	}
	operator LPOVERLAPPED(); //CClient转换成LPOVERLAPPED

	operator LPDWORD() {
		return &m_received;
	}
	LPWSABUF RecvWSABuffer();
	LPWSABUF SendWSABuffer();
	DWORD& flags() { return m_flags; }
	size_t GetBufferSize() const { return m_buffer.size(); }
	sockaddr_in* GetLocalAddr() { return &m_localaddr; }
	sockaddr_in* GetRemoteAddr() { return &m_remoteaddr; }
	int Recv() {
		int ret = recv(m_sock, m_buffer.data() + m_used, m_buffer.size() - m_used, 0);
		if (ret <= 0) return -1;
		m_used += (size_t)ret;
		//TODO:解析数据
		return 0;
	}
private:
	SOCKET m_sock;
	DWORD m_received;
	DWORD m_flags;
	std::shared_ptr<ACCEPTOVERLAPPED> m_accept;
	std::shared_ptr<RECVOVERLAPPED> m_recv;
	std::shared_ptr<SENDOVERLAPPED> m_send;
	std::vector<char> m_buffer;
	size_t m_used;//已经使用的缓冲区大小
	sockaddr_in m_localaddr;
	sockaddr_in m_remoteaddr;
	bool m_isbusy;
};

template<COperator op>
class AcceptOverlapped : public COverlapped, ThreadFuncBase {
public:
	AcceptOverlapped();
	int AcceptWorker();
	//PCLIENT m_client;//CClient类型的智能指针
	//std::weak_ptr<CClient> m_client;
};

template<COperator op>
class RecvOverlapped :public COverlapped, ThreadFuncBase {
public:
	RecvOverlapped();
	int RecvWorker() {
		int ret = m_client->Recv();
		return ret;
	}
};

template<COperator op>
class SendOverlapped :public COverlapped, ThreadFuncBase {
public:
	SendOverlapped();
	int SendWorker() {
		//TODO:
		//1 Send可能不会立即完成
		return -1;
	}
};

template<COperator op>
class ErrorOverlapped : public COverlapped, ThreadFuncBase {
public:
	ErrorOverlapped() :m_operator(CError), m_worker(this, &ErrorOverlapped::ErrorWorker) {
		memset(&m_overlapped, 0, sizeof(OVERLAPPED));
		m_buffer.resize(1024);
	}
	int ErrorWorker() {
	}
};

class CServer : public ThreadFuncBase {
public:
	CServer(const std::string& ip = "0.0.0.0", short port = 9527) : m_pool(10) {
		m_hIOCP = INVALID_HANDLE_VALUE;
		m_sock = INVALID_SOCKET;
		m_addr.sin_family = AF_INET;
		//addr.sin_addr.s_addr = inet_addr(ip.c_str());//老版本可能warning
		InetPtonA(AF_INET, ip.c_str(), &m_addr.sin_addr);//新版本
		m_addr.sin_port = htons(port);
	}
	~CServer() {}

	bool StartServer();

	bool NewAccept() {
		PCLIENT pClient = std::make_shared<CClient>();
		pClient->SetOverlapped(pClient);
		m_client.emplace(std::make_pair(*pClient, pClient));
		if (!AcceptEx(m_sock,        // 监听套接字
			*pClient,      // 接受连接的空套接字 (利用了 operator SOCKET())
			*pClient,      // 输出缓冲区 (利用了 operator PVOID())
			0,             // 不希望预先接收数据
			sizeof(sockaddr_in) + 16,// 本地地址缓冲区大小 (正确),满足内部对齐要求​,微软官方规定的、必须遵守的调用约定
			sizeof(sockaddr) + 16,// 远程地址缓冲区大小 (正确)
			*pClient, //接收字节数输出(利用了 operator LPDWORD())
			*pClient)//重叠结构(利用了operator LPOVERLAPPED())
			)
		{
			closesocket(m_sock);
			m_sock = INVALID_SOCKET;
			m_hIOCP = INVALID_HANDLE_VALUE;
			return false;
		}
		return true;
	}
private:
	void CreateSocket() {
		m_sock = WSASocketW(PF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);//WSA_FLAG_OVERLAPPED:指定套接字支持重叠I/O操作
		int opt = 1;//SOL_SOCKET:选项所在的层级(SOL_SOCKET 表示套接字层)/SO_REUSEADDR选项名字，表示 允许端口复用（reuse address）opt=1 表示启用该功能
		setsockopt(m_sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
	}

	int threadIocp();
	CThreadPool m_pool;
	HANDLE m_hIOCP;
	SOCKET m_sock;
	sockaddr_in m_addr;
	std::map<SOCKET, std::shared_ptr<CClient> > m_client;
};
