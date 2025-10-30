#include "pch.h"
#include "CServer.h"
#include "CJAYTool.h"
#include "CNetWork.h"
#pragma warning(disable:4407)

template<COperator op>
AcceptOverlapped<op> ::AcceptOverlapped(){
	m_worker = ThreadWorker(this, (FUNCTYPE)&AcceptOverlapped<op>::AcceptWorker);
	m_operator = CAccept;
	memset(&m_overlapped, 0, sizeof(m_overlapped));
	m_buffer.resize(1024);
	m_server = nullptr;
}
//AcceptOverlapped(PCLIENT& client) : m_operator(CAccept), m_worker(this, &AcceptOverlapped::AcceptWorker) {
//	memset(&m_overlapped, 0, sizeof(m_overlapped));
//	//memset(&m_buffer, 0, sizeof(OVERLAPPED));
///*	m_buffer 是 std::vector<char>，不能对 vector 做 memset。应改为 m_buffer.assign(n, 0); 或 std::fill。目前的写法会破坏 std::vector 的内部结构，导致 UB。*/
//	m_buffer.resize(1024);
//	m_server = nullptr;
//}

template<COperator op>
int AcceptOverlapped<op>::AcceptWorker() {
	INT localLen = 0, remoteLen = 0;
	if (m_client->GetBufferSize() > 0) {
		sockaddr_in* pLocal = m_client->GetLocalAddr();
		sockaddr_in* pRemote = m_client->GetRemoteAddr();
		GetAcceptExSockaddrs(static_cast<PVOID>(*m_client), 0, sizeof(sockaddr_in) + 16, sizeof(sockaddr_in) + 16,
			reinterpret_cast<sockaddr**>(&pLocal), &localLen,//本地地址
			reinterpret_cast<sockaddr**>(&pRemote), &remoteLen);//远程地址
		/*memcpy(m_client->GetLocalAddr(), pLocal,sizeof(sockaddr_in));
		memcpy(m_client->GetRemoteAddr(), pRemote,sizeof(sockaddr_in));*/
		m_server->BindNewSocket(*m_client);
		int ret = WSARecv((SOCKET)*m_client, m_client->RecvWSABuffer(), 1, *m_client, &m_client->flags(), m_client->RecvOverlapped(), NULL);
		if (ret == SOCKET_ERROR && (WSAGetLastError() != WSA_IO_PENDING)) { //排除第二个错误
			TRACE("ret = %d error %d\r\n", ret, WSAGetLastError());
		}
		if (!m_server->NewAccept()) {
			return -2;
		}
		//PCLIENT pClient = std::make_shared<CClient>();
		//pClient->SetOverlapped(pClient);
		//m_server->m_client.emplace(std::make_pair(*pClient, pClient));
		//if (!AcceptEx(m_server->m_sock,        // 监听套接字
		//	*pClient,      // 接受连接的空套接字 (利用了 operator SOCKET())
		//	*pClient,      // 输出缓冲区 (利用了 operator PVOID())
		//	0,             // 不希望预先接收数据
		//	sizeof(sockaddr_in) + 16,// 本地地址缓冲区大小 (正确),满足内部对齐要求​,微软官方规定的、必须遵守的调用约定
		//	sizeof(sockaddr) + 16,// 远程地址缓冲区大小 (正确)
		//	*pClient, //接收字节数输出(利用了 operator LPDWORD())
		//	*pClient)//重叠结构(利用了operator LPOVERLAPPED())
		//	)
		//{
		//	closesocket(m_sock);
		//	m_sock = INVALID_SOCKET;
		//	m_hIOCP = INVALID_HANDLE_VALUE;
		//	return -2;
		//}
	}
	return -1;
}

template<COperator op>
inline SendOverlapped<op>::SendOverlapped() {
	m_operator = op;
	m_worker = ::ThreadWorker(this, (FUNCTYPE)&SendOverlapped<op>::SendWorker);
	memset(&m_overlapped, 0, sizeof(m_overlapped));
	m_buffer.resize(1024 * 256);
}

template<COperator op>
inline RecvOverlapped<op>::RecvOverlapped() {
	m_operator = op;
	m_worker = ::ThreadWorker(this, (FUNCTYPE)&RecvOverlapped<op>::RecvWorker);
	memset(&m_overlapped, 0, sizeof(m_overlapped));
	m_buffer.resize(1024 * 256);
}

//CClient构造函数
CClient::CClient() :m_isbusy(false), m_flags{ 0 },
					m_accept(new ACCEPTOVERLAPPED()),
					m_recv(new RECVOVERLAPPED()),
					m_send(new SENDOVERLAPPED()),
					m_sock(WSASocketW(PF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED)),
					m_received(0), m_localaddr{}, m_remoteaddr{},
					m_vecsend(this, (SENDCALLBACK)&CClient::SendData),
					m_used {0}
{
	//m_sock = WSASocket(PF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);
	m_buffer.resize(1024);
	//memset(&m_localaddr, 0, sizeof(m_localaddr));
	//memset(&m_remoteaddr, 0, sizeof(m_remoteaddr));
}

void CClient::SetOverlapped(CClient* ptr) {
	m_accept->m_client = ptr;
	m_recv->m_client = ptr;
	m_send->m_client = ptr;
}

CClient::operator LPOVERLAPPED() {
	return &m_accept->m_overlapped;
}

LPWSABUF CClient::RecvWSABuffer() {
	return &m_recv->m_wsabuffer;
}

LPWSAOVERLAPPED CClient::RecvOverlapped() {
	return &m_recv->m_overlapped;
}

LPWSABUF CClient::SendWSABuffer() {
	return &m_send->m_wsabuffer;
}

LPWSAOVERLAPPED CClient::SendOverlapped() {
	return &m_send->m_overlapped;
}

int CClient::Recv() {
	int ret = recv(m_sock, m_buffer.data() + m_used, m_buffer.size() - m_used, 0);
	if (ret <= 0) return -1;
	m_used += (size_t)ret;
	//TODO:解析数据
	CCJAYTool::Dump((BYTE*)m_buffer.data(), (size_t)ret,"CClient Recv");
	return 0;
}

//插入到队列,并不是由这个函数发送
int CClient::Send(void* buffer, size_t nSize) {
	std::vector<char> Data(nSize);
	memcpy(Data.data(), buffer, nSize);
	if (m_vecsend.PushBack(Data)) {
		return 0;
	}
	return -1;
}

int CClient::SendData(std::vector<char>& data) {
	if (m_vecsend.Size() > 0) {
		int ret = WSASend(m_sock, SendWSABuffer(), 1, &m_received, m_flags, &m_send->m_overlapped, NULL);
		if (ret != 0 && (WSAGetLastError() != WSA_IO_PENDING)) {
			CCJAYTool::ShowError();
			return ret;
		}
	}
	return 0;
}

CServer::~CServer() {
	if (m_sock != INVALID_SOCKET)
	{
		closesocket(m_sock);
	}
	auto it = m_client.begin();
	for (; it != m_client.end(); it++) {
		it->second.reset();//应该也不要需要
	}
	m_client.clear();//应该不需要手动删除,std::map在析构时会自动调用其包含的所有元素的析构函数，包括智能指针。你通常不需要手动调用 .clear()来避免内存泄漏。​
	if (m_hIOCP != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_hIOCP);
		m_hIOCP = NULL;
	}
	m_pool.StopThreadPool();
	WSACleanup();
	closesocket(m_sock);
	m_sock = INVALID_SOCKET;
}

void CServer::CreateSocket() {
	WSADATA WSAData;
	if (WSAStartup(MAKEWORD(2, 2), &WSAData) != 0) {
		printf("Failed. Error Code: %d\n", WSAGetLastError());
		return;
	}
	m_sock = WSASocketW(PF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);//WSA_FLAG_OVERLAPPED:指定套接字支持重叠I/O操作
	int opt = 1;//SOL_SOCKET:选项所在的层级(SOL_SOCKET 表示套接字层)/SO_REUSEADDR选项名字，表示 允许端口复用（reuse address）opt=1 表示启用该功能
	setsockopt(m_sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
}

void CServer::BindNewSocket(SOCKET sock) {
	CreateIoCompletionPort((HANDLE)sock, m_hIOCP, (ULONG_PTR)this, 0);
}

bool CServer::StartServer() {
	//1.创建套接字
	CreateSocket();
	if (bind(m_sock, (sockaddr*)&m_addr, sizeof(sockaddr_in))==-1) {
		int err = WSAGetLastError();
		TRACE("bind failed, error=%d\r\n", err);
		closesocket(m_sock);
		m_sock = INVALID_SOCKET;
		WSACleanup();
		return false;
	}
	if (listen(m_sock, 3) == -1) {
		int err = WSAGetLastError();
		TRACE("listen failed, error=%d\r\n", err);
		closesocket(m_sock);
		m_sock = INVALID_SOCKET;
		WSACleanup();
		return false;
	}
	//创建IOCP
	m_hIOCP = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);//1.创建IOCP句柄
	if (m_hIOCP == NULL) {
		closesocket(m_sock);
		m_sock = INVALID_SOCKET;
		//m_hIOCP = INVALID_HANDLE_VALUE;
		return false;
	}
	// 绑定socket到IOCP
	CreateIoCompletionPort((HANDLE)m_sock, m_hIOCP, (ULONG_PTR)this, 0);//将IO绑定到IOCP句柄
	m_pool.Invoke();//创建所有线程
	m_pool.DispatchWorker(ThreadWorker(this, (FUNCTYPE)&CServer::threadIocp));
	if (!NewAccept()) return false;
	/*m_pool.DispatchWorker(ThreadWorker(this, (FUNCTYPE)&CServer::threadIocp));//可以多次调用增加效率
	m_pool.DispatchWorker(ThreadWorker(this, (FUNCTYPE)&CServer::threadIocp));*/
	return true;
}

bool CServer::NewAccept() {
	PCLIENT pClient = std::make_shared<CClient>();
	pClient->SetOverlapped(pClient.get());
	m_client.emplace(std::make_pair((SOCKET)*pClient, pClient));
	BOOL bRet = AcceptEx(m_sock,        // 监听套接字,必须已绑定且处于listen阶段,而且是流式socket(TCP)
						*pClient,      // 接受连接的空套接字 (利用了 operator SOCKET())
						*pClient,      // 输出缓冲区 (利用了 operator PVOID())
						0,             // 不希望预先接收数据
						sizeof(sockaddr_in) + 16,// 本地地址缓冲区大小 (正确),满足内部对齐要求​,微软官方规定的、必须遵守的调用约定
						sizeof(sockaddr) + 16,// 远程地址缓冲区大小 (正确)
						*pClient, //接收字节数输出(利用了 operator LPDWORD())
						*pClient);//重叠结构(利用了operator LPOVERLAPPED())
	if(!bRet){
		int err = WSAGetLastError();
		TRACE("%d\r\n", err);
		if (err != WSA_IO_PENDING && err != ERROR_IO_PENDING) {
			closesocket(m_sock);
			m_sock = INVALID_SOCKET;
			m_hIOCP = NULL;
			return false;
		}
	}
	return true;
}

const char* CServer::COperatorNames[5] = { "CNone", "CAccept", "CRecv", "CSend", "CError" };
int CServer::threadIocp() {
	DWORD transfered = 0;;
	ULONG_PTR CompletionKey;
	OVERLAPPED* lpOverlapped = nullptr;
	BOOL ok = GetQueuedCompletionStatus(m_hIOCP, &transfered, &CompletionKey, &lpOverlapped, INFINITE);
	if (!ok) {
		// 系统或IO错误
		DWORD err = GetLastError();
		TRACE("IOCP failed, error=%lu\r\n", err);
		return -1;
	}
	//if (transfered == 0) {
	//	// ⚠️ 客户端断开连接当客户端主动关闭连接时，transfered == 0，但这并不是“系统错误”。
	//	TRACE("client disconnected\r\n");
	//	// 这里可以安全关闭套接字并移除client
	//	return 0; // 不算错误
	//}
	// 正常数据
	if ( CompletionKey != 0) {
		COverlapped* pOverlapped = CONTAINING_RECORD(lpOverlapped, COverlapped, m_overlapped);//用来从结构体成员指针推回到结构体本身指针  参数(pOverlapped→指向成员的指针,COverlapped→父类类型,m_overlapped→成员名)
		
		int op = static_cast<int>(pOverlapped->m_operator);
		const char* opName = (op >= 0 && op <= CError) ? COperatorNames[op] : "Unknown";
		TRACE("pOverlapped->m_operator %s : %d \r\n", opName, pOverlapped->m_operator);
		pOverlapped->m_server = this;
		switch (pOverlapped->m_operator) {
		case CAccept:
		{
			ACCEPTOVERLAPPED* pAccept = (ACCEPTOVERLAPPED*)pOverlapped;
			m_pool.DispatchWorker(pAccept->m_worker);
			break;
		}
		case CRecv:
		{
			RECVOVERLAPPED* pRecv = (RECVOVERLAPPED*)pOverlapped;
			m_pool.DispatchWorker(pRecv->m_worker);
			break;
		}
		case CSend:
		{
			SENDOVERLAPPED* pSend = (SENDOVERLAPPED*)pOverlapped;
			m_pool.DispatchWorker(pSend->m_worker);
			break;
		}
		case CError:
		{
			ERROROVERLAPPED* pError = (ERROROVERLAPPED*)pOverlapped;
			m_pool.DispatchWorker(pError->m_worker);
			break;
		}
		}
	}
	else { return -1; }
	return 0;
}