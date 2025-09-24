#pragma once
#include "pch.h"
#include <atomic>

template <class T>
class CQueue
{//线程安全的队列(利用IOCP实现)
public:
	enum class Operator {
		None,
		Push,
		Pop,
		Size,
		Clear
	};
	/*enum {
		CNone,
		CPush,
		CPop,
		CSize,
		CClear
	};*/

	typedef struct IocpParam {
		Operator nOperator;//操作
		T Data;//数据
		HANDLE hEvent;//pop需要
		IocpParam(Operator op, const T& data, HANDLE hEve = NULL) {
			nOperator = op;
			Data = data;
			hEvent = hEve;
		}
		IocpParam() {
			nOperator = Operator::None;
		}
	}PPARAM; //Post Parameter 用于投递信息的结构体
public:
	CQueue() {
		m_lock = false;
		m_hCompeletionPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, NULL, 1);
		m_hThread = INVALID_HANDLE_VALUE;
		if (m_hCompeletionPort != NULL) {
			m_hThread = (HANDLE)_beginthreadex(NULL, 0, &threadMain, this, 0, &m_hThreadId);
		}
	}
	~CQueue() {
		if (m_lock)return;
		m_lock = true;
		HANDLE hTemp = m_hCompeletionPort;
		PostQueuedCompletionStatus(m_hCompeletionPort, 0, NULL, NULL);
		WaitForSingleObject(m_hThread, INFINITE);
		m_hCompeletionPort = NULL;
		CloseHandle(hTemp);
	}

	bool PushBack(const T& data) {
		if (m_lock)return false;
		IocpParam* pParam = new IocpParam(Operator::Push, data);
		bool ret = PostQueuedCompletionStatus(m_hCompeletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);
		if (ret == false)delete pParam;
		return ret;
	}

	bool PopFront(T& data) {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(Operator::Pop, data, hEvent);
		if (m_lock) {
			if (hEvent)CloseHandle(hEvent);
			return -1;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompeletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (ret == false) {
			CloseHandle(hEvent);
			return false;
		}
		ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		if (ret) {
			data = pParam->Data;
		}
		CloseHandle(hEvent);
		return ret;
	}

	int Size() {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(Operator::Size, T{}, hEvent);
		if (m_lock) {
			if (hEvent)CloseHandle(hEvent);
			return -1;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompeletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (ret == false) {
			CloseHandle(hEvent);
			return -1;
		}
		ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		if (ret) {
			CloseHandle(hEvent);
			return Param.nOperator;
		}
		return -1;
	}

	void Clear() {
		if (m_lock)return false;
		IocpParam* pParam = new IocpParam(Operator::Clear, T{});
		bool ret = PostQueuedCompletionStatus(m_hCompeletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);
		if (ret == false)delete pParam;
		return ret;
	}
	// 删除拷贝构造函数和赋值运算符
	CQueue(const CQueue&) = delete;
	CQueue& operator=(const CQueue&) = delete;

private:
	static unsigned __stdcall threadMain(void* arg) {
		CQueue<T>* thiz = (CQueue<T>*)arg;
		HANDLE hIOCP = thiz->m_hCompeletionPort;
		PPARAM* pParam = nullptr;
		DWORD dwTransferred = 0;
		ULONG_PTR CompletionKey = 0;
		OVERLAPPED* pOVerlapped = nullptr;
		while (GetQueuedCompletionStatus(hIOCP, &dwTransferred, &CompletionKey, &Overlapped, INFINITE)) {
			if ((dwTransferred == 0) || (CompletionKey == NULL)) {
				printf("thread is prepare to exit\r\n");
				break;
			}
			pParam = (PPARAM*)CompletionKey;
			switch (pParam->nOperator) {
			case Operator::Push:
				thiz->m_lstData.push_back(pParam->Data);
				delete pParam;
				break;
			case Operator::Pop:
				if (thiz->m_lstData.size() > 0) {
					pParam->Data = thiz->m_lstData.front();
					thiz->m_lstData.pop_front();
				}
				if (pParam->hEvent != NULL) {
					SetEvent(pParam->hEvent);
				}
				break;
			case Operator::Size:
				pParam->nOperator = thiz->m_lstData.size();
				if (pParam->hEvent != NULL) {
					SetEvent(pParam->hEvent);
				}
				break;
			case Operator::Clear:
				thiz->m_lstData.clear();
				delete pParam;
				break;
			default:
				OutputDebugString("unkown operator!\r\n");
				break;
			}
		}
		CloseHandle(hIOCP);
	}
	//static unsigned __stdcall threadEntry(void* arg);
	//void threadMain();
private:
	std::list<T> m_lstData;
	HANDLE m_hCompeletionPort;
	HANDLE m_hThread;
	unsigned m_hThreadId;
	std::atomic<bool> m_lock; //队列正在析构
};
