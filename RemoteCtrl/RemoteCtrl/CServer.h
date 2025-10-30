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
	CClient* m_client;//对应的客户端
	WSABUF m_wsabuffer;
	virtual ~COverlapped() {
		m_buffer.clear();
	}
};

template<COperator op> class AcceptOverlapped;
typedef AcceptOverlapped<CAccept> ACCEPTOVERLAPPED;//模板实例化并typedef
template<COperator op>class RecvOverlapped;
typedef RecvOverlapped<CRecv> RECVOVERLAPPED;
template<COperator op>class SendOverlapped;
typedef SendOverlapped<CSend> SENDOVERLAPPED;
template<COperator op>class ErrorOverlapped;
using ERROROVERLAPPED = ErrorOverlapped<CError>;
//typedef ErrorOverlapped<CError> ERROROVERLAPPED;

class CClient :public ThreadFuncBase {
public:
	CClient();
	~CClient() {
		if (m_sock != INVALID_SOCKET) {
			closesocket(m_sock);
			m_sock = INVALID_SOCKET;
		}
		m_accept.reset();//m_overlapped
		m_recv.reset();
		m_send.reset();
		m_buffer.clear();
	}

	void SetOverlapped(CClient* ptr);

	operator SOCKET() {//CClient转换成SOCKET
		return m_sock;
	}

	operator PVOID() {//CClient转换成PVOID
		return &m_buffer[0];
	}
	
	operator LPDWORD() {
		return &m_received;
	}

	operator LPOVERLAPPED(); //CClient转换成LPOVERLAPPED

	LPWSABUF RecvWSABuffer();
	LPWSAOVERLAPPED RecvOverlapped();
	LPWSABUF SendWSABuffer();
	LPWSAOVERLAPPED SendOverlapped();
	DWORD& flags() { return m_flags; }
	size_t GetBufferSize() const { return m_buffer.size(); }
	sockaddr_in* GetLocalAddr() { return &m_localaddr; }
	sockaddr_in* GetRemoteAddr() { return &m_remoteaddr; }
	int Recv();
	int Send(void* buffer, size_t nSize);//只负责投递到一个队列中
	int SendData(std::vector<char>& data);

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
	CSendQueue<std::vector<char>> m_vecsend;//发送数据队列
};

template<COperator op>
class AcceptOverlapped : public COverlapped, ThreadFuncBase {
public:
	AcceptOverlapped();
	int AcceptWorker();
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
	ErrorOverlapped() : m_operator(CError), m_worker(this, &ErrorOverlapped::ErrorWorker) {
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
		m_addr.sin_port = htons(port);
		m_addr.sin_addr.s_addr = inet_addr(ip.c_str());//老版本可能warning INADDR_ANY
		//InetPtonA(AF_INET, ip.c_str(), &m_addr.sin_addr);//新版本
		
	}
	~CServer();

	bool StartServer();
	bool NewAccept();
	void BindNewSocket(SOCKET sock);
private:
	void CreateSocket();
	int threadIocp();

	CThreadPool m_pool;
	HANDLE m_hIOCP;
	SOCKET m_sock;
	sockaddr_in m_addr;
	std::map<SOCKET, std::shared_ptr<CClient> > m_client;
	static const char* COperatorNames[5];
};
