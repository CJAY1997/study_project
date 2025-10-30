#pragma once
#include"CSocket.hpp"
#include "CThread.h"

/*
* 1 核心功能到底是什么?
* 2 业务逻辑是什么?

*/
class CNetWork {


};
using AcceptFunc = int(*)(void* arg, CSOCKET addr);
using RecvFunc = int(*)(void* arg, const CBuffer& buffer);
using SendFunc = int(*)(void* arg, CSOCKET& client, int ret);
using RecvFromFunc = int(*)(void* arg, const CBuffer& buffer, CSockaddrIn& addr);
using SendToFunc = int(*)(void* arg, const CSockaddrIn& addr, int ret);

class CServerParameter {
public:
	CServerParameter(
		const std::string& ip = "0.0.0.0",
		const short port = 9527,
		SockType nType = SockType::TCP,
		AcceptFunc acceptf = nullptr,
		RecvFunc recvf = nullptr,
		SendFunc sendf = nullptr,
		RecvFromFunc recvfromf = nullptr,
		SendToFunc sendtof = nullptr);
	//拷贝构造函数,重载 = 用于同类型的赋值
	CServerParameter(const CServerParameter& other);
	CServerParameter& operator=(const CServerParameter& other);

	CServerParameter& operator<<(AcceptFunc func);
	CServerParameter& operator<<(RecvFunc func);
	CServerParameter& operator<<(SendFunc func);
	CServerParameter& operator<<(RecvFromFunc func);
	CServerParameter& operator<<(SendToFunc func);
	CServerParameter& operator<<(const std::string& ip);
	CServerParameter& operator<<(short port);
	CServerParameter& operator<<(SockType type);
	//输出
	CServerParameter& operator>>(AcceptFunc& func);
	CServerParameter& operator>>(RecvFunc& func);
	CServerParameter& operator>>(SendFunc& func);
	CServerParameter& operator>>(RecvFromFunc& func);
	CServerParameter& operator>>(SendToFunc& func);
	CServerParameter& operator>>(std::string& ip);
	CServerParameter& operator>>(short& port);
	CServerParameter& operator>>(SockType& type);
	
	std::string m_ip;
	short m_port;
	SockType m_type;
	AcceptFunc m_accept;
	RecvFunc m_recv;
	SendFunc m_send;
	RecvFromFunc m_recvfrom;
	SendToFunc m_sendto;
};


class CNetServer : public ThreadFuncBase{
public:
	CNetServer(const CServerParameter& param);//何时设置关键参数,是需要依据个人开发经验和实际需求去调整的
	~CNetServer();
	int Invoke(void* arg);
	int Send(CSOCKET& client, const CBuffer& buffer);
	int Sendto(CSockaddrIn& addr, const CBuffer& buffer);
	int Stop();
private:
	int threadFunc();
	int threadUDPFunc();
	int threadTCPFunc();
private:
	CServerParameter m_params;
	void* m_args;
	CThread m_thread;
	CSOCKET m_sock;
	std::atomic<bool> m_stop;
};

