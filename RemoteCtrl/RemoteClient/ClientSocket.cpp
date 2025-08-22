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
	while (m_sock != INVALID_SOCKET) {
		if (m_lstSend.size() > 0) {
			TRACE("listSend size:%d\r\n", m_lstSend.size());
			CPacket& head = m_lstSend.front();
			if (Send(head) == false) {
				TRACE("发送失败!!!\r\n");
				continue;
			}
			auto pr = m_mapAck.insert(std::pair<HANDLE, std::list<CPacket>>
										(head.hEvent, std::list<CPacket>()));
			//返回一个 std::pair<iterator, bool>：iterator：指向插入元素的位置。bool：如果插入成功(map中不存在)返回 true，如果键已存在则返回false。
			int length = recv(m_sock, pBuffer + index, BUFFER_SIZE - index, 0);
			if (length > 0 || index > 0) {
				size_t size = (size_t)index;
				CPacket pack((BYTE*)pBuffer, size);
				if (size > 0) { //对于文件夹信息获取,文件信息获取可能产生问题
					//TODO:通知对应的事件
					pack.hEvent = head.hEvent;//?为什么接收的包的HEVENT复制给发过去的包的HEVENT
					pr.first->second.push_back(pack);
					
				}
				SetEvent(head.hEvent);
			}
			else if (length <= 0 || index <= 0) {
				CloseSocket();
			}
			m_lstSend.pop_front();//发送完毕推出
		}
		CloseSocket();
	}
	
}
