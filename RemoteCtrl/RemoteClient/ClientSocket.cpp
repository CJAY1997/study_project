#include "pch.h"
#include "ClientSocket.h"

CClientSocket* CClientSocket::m_instance = NULL;
CClientSocket::CHelper CClientSocket::m_helper;

CClientSocket* pclient = CClientSocket::getInstance();

std::string GetErrInfo(int wsaErrCode) {
	std::string ret;
	LPVOID lpMsgBuf = NULL;//指向一个缓冲区，用于存储系统生成的错误消息。
	FormatMessage(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER,
		NULL,
		wsaErrCode,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPTSTR)&lpMsgBuf, 0, NULL);
	ret = (char*)lpMsgBuf;
	LocalFree(lpMsgBuf);
	return ret;
}

bool CClientSocket::SendPacket(const CPacket& pack, std::list<CPacket>& lstPacks, bool isAutoClosed) {
	if (m_sock == INVALID_SOCKET) {
		//if (InitSocket() == false) return false;
		_beginthread(&CClientSocket::threadEntry, 0, this);//开一个线程发包
	}
	auto pr = m_mapAck.insert(std::pair<HANDLE, std::list<CPacket>>
		(pack.hEvent, lstPacks));
	m_mapAutoClosed.emplace(pack.hEvent, isAutoClosed);
	m_lstSend.push_back(pack);
	WaitForSingleObject(pack.hEvent, INFINITE); //阻塞在这了
	std::map<HANDLE, std::list<CPacket>>::iterator it = m_mapAck.find(pack.hEvent);
	if (it != m_mapAck.end()) {
		
		m_mapAck.erase(it);
		return true;
	}
	return false;
}

void CClientSocket::threadEntry(void* arg)
{
	CClientSocket* thiz = (CClientSocket*)arg;
	thiz->threadFunc();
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
			TRACE("listSend size:%d\r\n", m_lstSend.size());
			CPacket& head = m_lstSend.front();
			if (Send(head) == false) {
				TRACE("发送失败!!!\r\n");
				
				continue;
			}
			std::map<HANDLE, std::list<CPacket>>::iterator it = m_mapAck.find(head.hEvent);
			//返回一个 std::pair<iterator, bool>：iterator：指向插入元素的位置。bool：如果插入成功(map中不存在)返回 true，如果键已存在则返回false。
			std::map<HANDLE, bool>::iterator it0 = m_mapAutoClosed.find(head.hEvent);
			do 
			{
				int length = recv(m_sock, pBuffer + index, BUFFER_SIZE - index, 0);
				if (length > 0 || index > 0) {
					size_t size = (size_t)index;
					CPacket pack((BYTE*)pBuffer, size); //解包
					if (size > 0) { //对于文件夹信息获取,文件信息获取可能产生问题
						//TODO:通知对应的事件
						pack.hEvent = head.hEvent;//?为什么接收的包的HEVENT复制给发过去的包的HEVENT
						it->second.push_back(pack);
						
						memmove(pBuffer, pBuffer + size, index - size);
						index -= size;
						if (it0->second){
							SetEvent(head.hEvent);
						}
					}
				}
				else if (length <= 0 || index <= 0) {
					CloseSocket();//等到服务器关闭命令之后,再通知事情完成
					SetEvent(head.hEvent);
				}
			} while (it0->second==false);
			
			m_lstSend.pop_front();//发送完毕pop CPacket
			InitSocket();
		}
	}
	CloseSocket();
}
