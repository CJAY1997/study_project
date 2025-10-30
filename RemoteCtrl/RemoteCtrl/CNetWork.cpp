#include "pch.h"
#include "CNetWork.h"

CNetServer::CNetServer(const CServerParameter& param) : m_stop(false), m_args(nullptr) {
	m_params = param;
	m_thread.UpdateWorker(ThreadWorker(this, (FUNCTYPE)&CNetServer::threadFunc));
}

CNetServer::~CNetServer() {
	Stop();
}

int CNetServer::Invoke(void* arg) {
	m_sock.reset(new CSocket(m_params.m_type));
	while (*m_sock == INVALID_SOCKET) {
		printf("Server: %s(%d):%s Create sock ERROR (%d)!!!\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError());
		return -1;
	}
	if (m_params.m_type == SockType::TCP) {
		if (m_sock->Listen() == -1) {
			return -2;
		}
	}
	CSockaddrIn serveraddrin{}, clientaddrin{};
	if (m_sock->Bind(m_params.m_ip, m_params.m_port) == -1) {
		printf("Server: %s(%d):%s Bind sock ERROR!!!\r\n", __FILE__, __LINE__, __FUNCTION__);
		return -3;
	}
	if (m_thread.Start() == false) return -4;
	m_args = arg;
	return 0;
}

int CNetServer::Send(CSOCKET& client, const CBuffer& buffer) {
	int ret = m_sock->Send(buffer, buffer.size());//TODO:待优化,发送虽然成功,但是不完整
	if (m_params.m_send != nullptr) m_params.m_send(m_args, client, ret);
	return ret;
}

int CNetServer::Sendto(CSockaddrIn& addr, const CBuffer& buffer) {
	int ret = m_sock->Sendto(buffer, addr);
	if (m_params.m_sendto != nullptr) m_params.m_sendto(m_args, addr, ret);
	return ret;
}

int CNetServer::Stop() {
	if (m_stop.load() == false) {
		m_sock->close();
		m_stop.store(true);
		m_thread.StopThread();
	}
	return 0;
}

int CNetServer::threadFunc() {
	if (m_params.m_type == SockType::TCP) {
		return threadTCPFunc();
	}
	else {
		return threadUDPFunc();
	}
}

int CNetServer::threadUDPFunc()
{
	CBuffer buf(1024 * 256);
	CSockaddrIn clientaddrin;
	int ret = 0;
	while (!m_stop.load()) {//用来检测键盘是否有按键被按下
		m_sock->Recvfrom(buf, clientaddrin);
		//ret = recvfrom(*sockptr, (char*)buf.c_str(), buf.size(), 0, client, &len);//recvfrom()- 用于UDP,recv()- 用于TCP
		if (ret > 0) {
			clientaddrin.update();
			if (m_params.m_recvfrom != nullptr) {
				m_params.m_recvfrom(m_args, buf, clientaddrin);
			}
		}
		else {
			printf("Server: %s(%d):%s  ERROR (%d)!!! ret = %d\r\n", __FILE__, __LINE__, __FUNCTION__, WSAGetLastError(), ret);
			break;
		}
	}
	if (m_stop.load() == false) m_stop.store(true);
	m_sock->close();
	printf("Server: %s(%d):%s\r\n", __FILE__, __LINE__, __FUNCTION__);
	return 0;
}

int CNetServer::threadTCPFunc()
{
	return 0;
}

CServerParameter::CServerParameter(const std::string& ip, const short port, SockType nType, AcceptFunc acceptf, RecvFunc recvf, SendFunc sendf, RecvFromFunc recvfromf, SendToFunc sendtof) {
	m_ip = ip;
	m_port = port;
	m_type = nType;
	m_accept = acceptf;
	m_recv = recvf;
	m_send = sendf;
	m_recvfrom = recvfromf;
	m_sendto = sendtof;
}

CServerParameter& CServerParameter::operator<<(AcceptFunc func) {
	m_accept = func;
	return *this;
}

CServerParameter& CServerParameter::operator<<(RecvFunc func) {
	m_recv = func;
	return *this;
}

CServerParameter& CServerParameter::operator<<(SendFunc func) {
	m_send = func;
	return *this;
}

CServerParameter& CServerParameter::operator<<(RecvFromFunc func) {
	m_recvfrom = func;
	return *this;
}

CServerParameter& CServerParameter::operator<<(SendToFunc func)
{
	m_sendto = func;
	return *this;
}

CServerParameter& CServerParameter::operator<<(const std::string& ip) {
	m_ip = ip;
	return *this;
}

CServerParameter& CServerParameter::operator<<(short port) {
	m_port = port;
	return *this;
}

CServerParameter& CServerParameter::operator<<(SockType type) {
	m_type = type;
	return *this;
}

CServerParameter& CServerParameter::operator>>(AcceptFunc& func) {
	return *this;
}

CServerParameter& CServerParameter::operator>>(RecvFunc& func) {
	return *this;
}

CServerParameter& CServerParameter::operator>>(SendFunc& func) {
	return *this;
}

CServerParameter& CServerParameter::operator>>(RecvFromFunc& func) {
	return *this;
}

CServerParameter& CServerParameter::operator>>(SendToFunc& func) {
	return *this;
}

CServerParameter& CServerParameter::operator>>(std::string& ip) {
	ip = m_ip;
	return *this;
}
CServerParameter& CServerParameter::operator>>(short& port) {
	port = m_port;
	return *this;
}

CServerParameter& CServerParameter::operator>>(SockType& type) {
	type = m_type;
	return *this;
}

CServerParameter::CServerParameter(const CServerParameter& other) {
	if (this != &other) {
		m_ip = other.m_ip;
		m_port = other.m_port;
		m_type = other.m_type;
		m_accept = other.m_accept;
		m_recv = other.m_recv;
		m_send = other.m_send;
		m_recvfrom = other.m_recvfrom;
		m_sendto = other.m_sendto;
	}
}

CServerParameter& CServerParameter::operator=(const CServerParameter& other)
{
	if (this != &other) {
		m_ip = other.m_ip;
		m_port = other.m_port;
		m_type = other.m_type;
		m_accept = other.m_accept;
		m_recv = other.m_recv;
		m_send = other.m_send;
		m_recvfrom = other.m_recvfrom;
		m_sendto = other.m_sendto;
	}
	return *this;
}
