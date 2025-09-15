#include "pch.h"
#include "ClientSocket.h"

CClientSocket* CClientSocket::m_instance = NULL;
CClientSocket::CHelper CClientSocket::m_helper;

CClientSocket* pclient = CClientSocket::getInstance();

bool CClientSocket::InitSocket() {
	if (m_sock != INVALID_SOCKET) CloseSocket();
	m_sock = socket(PF_INET, SOCK_STREAM, 0);
	if (m_sock == -1)return false;
	sockaddr_in serv_adr;
	memset(&serv_adr, 0, sizeof(serv_adr));
	serv_adr.sin_family = AF_INET;
	//TRACE("addr %08X nIP %08X\r\n", inet_addr("127.0.0.1"), m_nIP);
	serv_adr.sin_addr.s_addr = htonl(m_nIP);
	serv_adr.sin_port = htons(m_nPort);
	if (serv_adr.sin_addr.s_addr == INADDR_NONE) {
		AfxMessageBox("指定的IP地址,不存在!");
		return false;
	}
	int ret = connect(m_sock, (sockaddr*)&serv_adr, sizeof(serv_adr));
	if (ret == -1) {
		AfxMessageBox("连接失败");
		TRACE("连接失败:%d %s\r\n", WSAGetLastError(), CCJAYTool::GetErrInfo(WSAGetLastError()).c_str());
		return false;
	}
	TRACE("Socket init done!\r\n");
	return true;
}

bool CClientSocket::SendPacket(const CPacket& pack, std::list<CPacket>& lstPacks, bool isAutoClosed) {
	if (m_sock == INVALID_SOCKET && m_hThread == INVALID_HANDLE_VALUE) {//如果套接字已经关闭
		m_hThread = (HANDLE)_beginthread(&CClientSocket::threadEntry, 0, this);//开一个线程发包,里面会初始化网络
		TRACE("start thread\r\n");
	}
	m_lock.lock();
	m_mapAck.insert(std::pair<HANDLE, std::list<CPacket>&>(pack.hEvent, lstPacks));
	m_mapAutoClosed.insert(std::pair<HANDLE, bool>(pack.hEvent, isAutoClosed));
	m_lstSend.push_back(pack);
	m_lock.unlock();
	TRACE("cmd:%d event [%08X] thread id[%d]\r\n", pack.sCmd, pack.hEvent, GetCurrentThreadId());
	WaitForSingleObject(pack.hEvent, INFINITE);
	TRACE("cmd:%d event [%08X] thread id[%d]\r\n", pack.sCmd, pack.hEvent, GetCurrentThreadId());
	std::map<HANDLE, std::list<CPacket>&>::iterator it = m_mapAck.find(pack.hEvent);
	if (it != m_mapAck.end()) { //!=m_mapAck.end()表示有应答结果,收包完的时候设置的
		m_lock.lock();
		m_mapAck.erase(it);
		m_lock.unlock();
		return true;
	}
	return false; //没有应答结果,返回错误
}

void CClientSocket::threadEntry(void* arg) {
	TRACE("Client发包线程开启\r\n");
	CClientSocket* thiz = (CClientSocket*)arg;
	thiz->threadFunc();
	//_endthread();//不加更好,可能会双重释放
}

void CClientSocket::threadFunc() { 
	std::string strBuffer;
	strBuffer.resize(BUFFER_SIZE);
	char* pBuffer = (char*)strBuffer.c_str();
	int index{};
	InitSocket();
	while (m_sock != INVALID_SOCKET) {
		if (m_lstSend.size() > 0) {
			InitSocket();
			TRACE("Sendlist size: %d\r\n", m_lstSend.size());
			m_lock.lock();
			CPacket& head = m_lstSend.front();
			m_lock.unlock();
			if (Send(head) == false) {
				TRACE("发送失败!!!\r\n");
				continue;
			}
			std::map<HANDLE, std::list<CPacket>&>::iterator it = m_mapAck.find(head.hEvent);
			//返回一个 std::pair<iterator, bool>：iterator：指向插入元素的位置。bool：如果插入成功(map中不存在)返回 true，如果键已存在则返回false。
			//if (it != m_mapAck.end()) {//1.如果找到了指定的键，则返回指向该键值对的迭代器2.如果没有找到指定的键，则返回 map.end()（即指向容器末尾的迭代器）
				std::map<HANDLE, bool>::iterator it0 = m_mapAutoClosed.find(head.hEvent);
				do {
					int length = recv(m_sock, pBuffer + index, BUFFER_SIZE - index, 0);
					TRACE("recv lengtgh: %d index: %d\r\n", length, index);
					if (length > 0 || (index > 0)) {
						index += length;
						size_t size = (size_t)index;
						CPacket pack((BYTE*)pBuffer, size); //解包
						if (size > 0) { //等待应答
							//TODO:通知对应的事件
							pack.hEvent = head.hEvent;
							//m_lock.lock();
							it->second.push_back(pack);//it->second是接收队列
							//m_lock.unlock();
							memmove(pBuffer, pBuffer + size, index - size);
							//memmove(pBuffer, pBuffer + size, BUFFER_SIZE - size);
							index -= size;
							TRACE("SetEvent %d %d\r\n", pack.sCmd, it0->second);
							if (it0->second) {
								SetEvent(head.hEvent);
								break;
							}
						}
					}
					else if (length <= 0 || index <= 0) {
						CloseSocket();//等到服务器关闭命令之后,再通知事情完成
						SetEvent(head.hEvent);
						if (it0 != m_mapAutoClosed.end()) {
							TRACE("SetEvent %d %d\r\n", head.sCmd, it0->second);
							
						}
						else {
							TRACE("异常情况,没有对应的pair\r\n");
						}
						break;
					}
				} while (it0->second == false || index > 0);// 非自动关闭则继续
			//}
			//if (!m_lstSend.empty()) {
				m_lock.lock();
				m_lstSend.pop_front();//发送完毕pop CPacket
				m_mapAutoClosed.erase(head.hEvent);
				m_lock.unlock();
				if (InitSocket() == false)InitSocket();
			//}
		}
		Sleep(1);
	}
	CloseSocket();//线程结束
	TRACE("客户端Socket关闭\r\n");
	TRACE("Client发包线程结束\r\n");
}

void CClientSocket::threadFunc2() {
	MSG msg;
	while (::GetMessage(&msg, NULL, 0, 0)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
		if (m_mapFunc.find(msg.message)!=m_mapFunc.end()) {
			(this->*m_mapFunc[msg.message])(msg.message,msg.wParam,msg.lParam);
		}
	}
}

bool CClientSocket::Send(const CPacket& pack) {
	TRACE("m_sock = %d\r\n", m_sock);
	if (m_sock == -1) return false;
	std::string strOut;
	pack.Data(strOut);//strOut是传出参数
	return send(m_sock, strOut.c_str(), strOut.size(), 0) > 0;
}

void CClientSocket::SendPack(UINT nMsg, WPARAM wParam, LPARAM lParam) {
	//TODO:定义一个消息的数据结构(数据和数据长度,模式(短连接还是长连接)) 回调消息的数据结构(HWND MESSAGE)
	if (InitSocket() == true) {
		int ret = send(m_sock, (char*)wParam, (int)lParam, 0);
		if (ret>0) {

		}
		else {
			CloseSocket();
			//网络终止处理
		}
	}
	else {

	}
	
}
