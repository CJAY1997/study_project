#pragma once
#include "pch.h"
#include <atomic>

template <class T>
class CQueue
{//线程安全的队列(利用IOCP实现)
public:
	/*enum class Operator {
		None,
		Push,
		Pop,
		Size,
		Clear
	};*/
	enum {
		CNone,
		CPush,
		CPop,
		CSize,
		CClear
	};

	typedef struct IocpParam {
		size_t nOperator;//操作
		T Data;//数据
		HANDLE hEvent;//pop需要
		IocpParam(int op, const T& data, HANDLE hEve = NULL) {
			nOperator = op;
			Data = data;
			hEvent = hEve;
		}
		IocpParam() {
			nOperator = CNone;
		}
	}PPARAM; //Post Parameter 用于投递信息的结构体
public:
	CQueue() {// Input/Output Completion Port
		m_lock = false;
		m_hCompletionPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, NULL, 1);//epoll的区别点1,因为是队列,多线程会导致不安全,所以只能一个线程
		//最后一个参数NumberOfConcurrentThreads:并发线程数​核心参数。指定系统允许在此端口上同时运行的线程数量。• ​如果为 0​：系统默认为允许与 CPU 数量相等的线程并发运行。这是最常用的设置，以获得最佳性能。• ​如果为 N​：系统将确保最多只有 N 个线程处理完成包。
		m_hThread = INVALID_HANDLE_VALUE;
		if (m_hCompletionPort != NULL) {
			m_hThread = (HANDLE)_beginthreadex(NULL, 0, &threadMain, this, 0, &m_hThreadId);
		}
	}
	virtual ~CQueue() {
		if (m_lock)return;
		m_lock = true;
		HANDLE hTemp = m_hCompletionPort;
		PostQueuedCompletionStatus(m_hCompletionPort, 0, NULL, NULL);
		WaitForSingleObject(m_hThread, INFINITE);
		m_hCompletionPort = NULL;
		CloseHandle(hTemp);
	}

	bool PushBack(const T& data) {
		IocpParam* pParam = new IocpParam(CPush, data);
		if (m_lock) {
			delete pParam;
			return false;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);
		if (!ret) delete pParam;
		//printf("push back done %d %08p\r\n", ret, (void*)pParam);
		return ret;
	}

	virtual bool PopFront(T& data) {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(CPop, data, hEvent);
		if (m_lock) {
			if (hEvent)CloseHandle(hEvent);
			return false;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (!ret) {
			CloseHandle(hEvent);
			return false;
		}
		ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		if (ret) {
			data = Param.Data;
		}
		CloseHandle(hEvent);
		return ret;
	}

	size_t Size() {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(CSize, T{}, hEvent);
		if (m_lock) {
			if (hEvent)CloseHandle(hEvent);
			return -1;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (ret == false) {
			CloseHandle(hEvent);
			return -1;
		}
		ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		int size = -1;
		if (ret) {
			size = (int)(m_lstData.size());
		}
		CloseHandle(hEvent);
		return size;
	}

	bool Clear() {
		if (m_lock)return false;
		IocpParam* pParam = new IocpParam(CClear, T{});
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);
		if (ret == false)delete pParam;
		return ret;
	}
	// 删除拷贝构造函数和赋值运算符
	CQueue(const CQueue&) = delete;
	CQueue& operator=(const CQueue&) = delete;

private:
	void DealParam(PPARAM* pParam) {
		switch (pParam->nOperator) {
		case CPush:
			m_lstData.push_back(pParam->Data);
			delete pParam;
			break;
		case CPop:
			if (m_lstData.size() > 0) {
				pParam->Data = m_lstData.front();
				m_lstData.pop_front();
			}
			if (pParam->hEvent != NULL) {
				SetEvent(pParam->hEvent);
			}
			break;
		case CSize:
			pParam->nOperator = m_lstData.size();
			if (pParam->hEvent != NULL) {
				SetEvent(pParam->hEvent);
			}
			break;
		case CClear:
			m_lstData.clear();
			delete pParam;
			break;
		default:
			OutputDebugString("unkown operator!\r\n");
			break;
		}
	}
	static unsigned __stdcall threadMain(void* arg) {
		CQueue<T>* thiz = (CQueue<T>*)arg;
		HANDLE hIOCP = thiz->m_hCompletionPort;
		PPARAM* pParam = nullptr;
		DWORD dwTransferred = 0;
		ULONG_PTR CompletionKey = 0;
		OVERLAPPED* pOVerlapped = nullptr;
		while (GetQueuedCompletionStatus(hIOCP, &dwTransferred, &CompletionKey, &pOVerlapped, INFINITE)) {
			if ((dwTransferred == 0) || (CompletionKey == NULL)) {
				printf("thread is prepare to exit\r\n");
				break;
			}
			pParam = (PPARAM*)CompletionKey;
			thiz->DealParam(pParam);
		}
		while (GetQueuedCompletionStatus(hIOCP, &dwTransferred, &CompletionKey, &pOVerlapped, 0)) {
			if ((dwTransferred == 0) || (CompletionKey == NULL)) {
				printf("thread is prepare to exit\r\n");
				break;
			}
			pParam = (PPARAM*)CompletionKey;
			thiz->DealParam(pParam);
		}
		//CloseHandle(hIOCP);//析构里关闭,这里就不要了
		return 0;
	}
	//static unsigned __stdcall threadEntry(void* arg);
	//void threadMain();
private:
	std::list<T> m_lstData;
	HANDLE m_hCompletionPort;
	HANDLE m_hThread;
	unsigned m_hThreadId;
	std::atomic<bool> m_lock; //队列正在析构
};
