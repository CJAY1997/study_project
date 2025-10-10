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

bool CClientSocket::SendPacket(HWND hwnd, const CPacket& pack, bool isAutoClosed, WPARAM wParam) {
	UINT nMode = isAutoClosed ? CSM_AUTOCLOSE : 0;
	std::string strOut;
	pack.Data(strOut);
	PACKET_DATA* pData = new PACKET_DATA((BYTE*)strOut.c_str(), strOut.size(), nMode, wParam);
	//Post消息到CClientSocket构造函数创建的threadEntry函数线程中去(threadEntry再调用CClientSocket::threadFunc2)//调用哪个?
	bool ret = PostThreadMessage(m_nThreadID, WM_SEND_PACK, (LPARAM)pData, (LPARAM)hwnd);
	if (ret == false) {
		delete pData;
	}
	return ret;
}

/*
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
*/

unsigned CClientSocket::threadEntry(void* arg) {
	TRACE("ClientSocket发包线程开启,线程id为[%d]\r\n", GetCurrentThreadId());
	CClientSocket* thiz = (CClientSocket*)arg;
	thiz->threadFunc2();
	//_endthreadex(0);//__beginthread不加更好,可能会双重释放,__beginthreadex需要加
	return 0;
}
/*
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
*/

void CClientSocket::threadFunc2() {
	TRACE("ClientSocket m_nThreadID=%d\r\n", m_nThreadID);
	SetEvent(m_eventInvoke);
	MSG msg;
	while (::GetMessage(&msg, NULL, 0, 0)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
		if (m_mapFunc.find(msg.message) != m_mapFunc.end()) {
			(this->*m_mapFunc[msg.message])(msg.message, msg.wParam, msg.lParam);
		}
	}
}

CClientSocket::CClientSocket() : m_nIP(INADDR_ANY), m_nPort(0), m_sock(INVALID_SOCKET), m_bAutoClose(true), m_hThread(INVALID_HANDLE_VALUE) {
	TRACE("构造Socket\r\n");
	if (InitSockEnv() == FALSE) {
		MessageBox(NULL, _T("无法初始化套接字环境,请检查网络设置"), _T("初始化错误!"), MB_OK | MB_ICONERROR);
		exit(0);
	}
	m_eventInvoke = CreateEvent(NULL, TRUE, FALSE, NULL);
	m_hThread = (HANDLE)_beginthreadex(NULL, 0, &CClientSocket::threadEntry, this, 0, &m_nThreadID);
	if (WaitForSingleObject(m_eventInvoke, 100) == WAIT_TIMEOUT) {
		TRACE("网络消息处理线程启动失败!\r\n");
	}
	CloseHandle(m_eventInvoke);
	m_buffer.resize(BUFFER_SIZE);
	memset(m_buffer.data(), 0, BUFFER_SIZE);
	struct {
		UINT message;
		MSGFUNC func;
	}funcs[] = {
		{WM_SEND_PACK, &CClientSocket::SendPack},
		{0, NULL}
	};
	for (int i = 0; funcs[i].message != 0; i++) {
		if (m_mapFunc.insert(std::make_pair(funcs[i].message, funcs[i].func)).second == false) {
			TRACE("插入失败, 消息值: %d 函数值:%08X 序号:%d\r\n", funcs[i].message, funcs[i], funcs[i].func, i);
		}
	}
}

CClientSocket::CClientSocket(const CClientSocket& other) {
	m_hThread = INVALID_HANDLE_VALUE;
	m_bAutoClose = other.m_bAutoClose;
	m_sock = other.m_sock;
	m_nIP = other.m_nIP;
	m_nPort = other.m_nPort;
	std::map<UINT, CClientSocket::MSGFUNC>::const_iterator it = other.m_mapFunc.begin();
	for (; it != other.m_mapFunc.end(); it++) {
		m_mapFunc.insert(std::pair<UINT, MSGFUNC>(it->first, it->second));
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
	PACKET_DATA data = *(PACKET_DATA*)wParam;
	delete (PACKET_DATA*)wParam;
	HWND hWnd = (HWND)lParam;
	size_t nTemp = data.strData.size();
	CPacket current((const BYTE*)data.strData.c_str(), nTemp);
	if (InitSocket() == true) {
		int ret = send(m_sock, (char*)data.strData.c_str(), (int)data.strData.size(), 0);
		if (ret > 0) {
			size_t index = 0;
			std::string strBuffer;//这里为什么不直接定义char*类型的缓冲区
			strBuffer.resize(BUFFER_SIZE);
			char* pBuffer = (char*)strBuffer.c_str();
			while (m_sock != INVALID_SOCKET) {
				int length = recv(m_sock, pBuffer + index, BUFFER_SIZE - index, 0);
				if (length > 0 || index > 0) {
					index += (size_t)length;
					size_t nLen = index;
					CPacket pack((BYTE*)pBuffer, nLen);
					if (nLen > 0) {
						TRACE("ack pack cmd=%d to hWnd=%08X index=%d nLen=%d\r\n", pack.sCmd, hWnd, index, nLen);
						TRACE("%04X\r\n", *(WORD*)(pBuffer + nLen));
						::SendMessage(hWnd, WM_SEND_PACK_ACK, (WPARAM)new CPacket(pack), data.wParam);
						if (data.nMode & CSM_AUTOCLOSE) {//按位与:一个数A & 1,如果A是奇数结果则为1,如果是偶数则是0(本质:只关注A的最低位是奇数/偶数) ​一个数与1进行按位与运算的结果就是取它的最低位，从而判断其奇偶性
							//如果是
							CloseSocket();
							return;
						}
						index -= nLen;
						memmove(pBuffer, pBuffer + nLen, index);
						/*memmove(pBuffer, pBuffer + nLen, index-nLen);
						index -= nLen;*/
					}
				}
				else {//len<0对方关闭了套接字,或者网络设备异常
					TRACE("Client Receive failed!Length = %d index = %d cmd=%d\r\n", length, index, current.sCmd);
					CloseSocket();
					::SendMessage(hWnd, WM_SEND_PACK_ACK, (WPARAM)new CPacket(current.sCmd, NULL, 0), 1);
				}
			}
		}
		else {
			CloseSocket();
			//网络终止处理
			::SendMessage(hWnd, WM_SEND_PACK_ACK, NULL, -1);
		}
	}
	else {
		::SendMessage(hWnd, WM_SEND_PACK_ACK, NULL, -2);
	}
}
