#pragma once
#include "pch.h"
#include "CThread.h"

#pragma warning(disable:4407)

template <class T>
class CQueue
{//线程安全的队列(利用IOCP实现)
public:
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
		IocpParam() : nOperator(CNone), Data{}, hEvent(NULL) {}
	}PPARAM; //Post Parameter 用于投递信息的结构体
public:
	CQueue() : m_lstData(), m_hCompletionPort(NULL), m_hThread(NULL), m_hThreadId(0), m_isDestructing(false) {
		// Input/Output Completion Port
		m_hCompletionPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, NULL, 1);//epoll的区别点1,因为是队列,多线程会导致不安全,所以只能一个线程
		//最后一个参数NumberOfConcurrentThreads:并发线程数​核心参数。指定系统允许在此端口上同时运行的线程数量。• ​如果为 0​：系统默认为允许与 CPU 数量相等的线程并发运行。这是最常用的设置，以获得最佳性能。• ​如果为 N​：系统将确保最多只有 N 个线程处理完成包。
		m_hThread = INVALID_HANDLE_VALUE;
		if (m_hCompletionPort != NULL) {
			m_hThread = (HANDLE)_beginthreadex(NULL, 0, &threadMain, this, 0, &m_hThreadId);
		}
	}

	virtual ~CQueue() {
		if (m_isDestructing) return;
		m_isDestructing = true;
		PostQueuedCompletionStatus(m_hCompletionPort, 0, NULL, NULL);
		WaitForSingleObject(m_hThread, INFINITE);
		if (m_hCompletionPort && m_hCompletionPort != INVALID_HANDLE_VALUE) {
			//HANDLE hTemp = (HANDLE)InterlockedExchangePointer((PVOID*)&m_hCompletionPort, NULL);
			HANDLE hTemp = m_hCompletionPort;
			m_hCompletionPort = NULL;
			CloseHandle(hTemp);
		}
	}

	bool PushBack(const T& data) {
		IocpParam* pParam = new IocpParam(CPush, data);
		if (m_isDestructing) {
			delete pParam;
			pParam = nullptr;
			return false;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);

		if (!ret) {
			//printf("Line:%d push back done %d %08p\r\n", __LINE__, ret, (void*)pParam);
			delete pParam;
			pParam = nullptr;
		}
		return ret;
	}

	virtual bool PopFront(T& data) {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(CPop, data, hEvent);
		if (m_isDestructing) {
			if (hEvent) CloseHandle(hEvent);
			return false;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (!ret) {
			if (hEvent != NULL && hEvent != INVALID_HANDLE_VALUE) {
				CloseHandle(hEvent);
				hEvent = NULL;
				return false;
			}
		}

		if (hEvent != NULL && hEvent != INVALID_HANDLE_VALUE)
		{
			ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		}
		if (ret) {
			data = Param.Data;
		}
		if (hEvent != NULL && hEvent != INVALID_HANDLE_VALUE)
		{
			CloseHandle(hEvent);
			hEvent = NULL; // 关闭后置空，防止重复关闭
		}
		return ret;
	}

	size_t Size() {
		HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
		IocpParam Param(CSize, T{}, hEvent);
		if (m_isDestructing) {
			if (hEvent)CloseHandle(hEvent);
			return -1;
		}
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)&Param, NULL);
		if (ret == false) {
			if (hEvent) {
				CloseHandle(hEvent);
			}
			return -1;
		}
		if (hEvent) {
			ret = WaitForSingleObject(hEvent, INFINITE) == WAIT_OBJECT_0;
		}
		else {
			return -1;
		}
		int size = -1;
		if (ret) {
			size = (int)(m_lstData.size());
		}
		CloseHandle(hEvent);
		return size;
	}

	bool Clear() {
		if (m_isDestructing) return false;
		IocpParam* pParam = new IocpParam(CClear, T{});
		bool ret = PostQueuedCompletionStatus(m_hCompletionPort, sizeof(PPARAM), (ULONG_PTR)pParam, NULL);
		if (ret == false)delete pParam; pParam = nullptr;
		return ret;
	}
	// 删除拷贝构造函数和赋值运算符
	CQueue(const CQueue&) = delete;
	CQueue& operator=(const CQueue&) = delete;

protected:
	virtual void DealParam(PPARAM* pParam) {
		switch (pParam->nOperator) {
		case CPush:
			m_lstData.push_back(pParam->Data);
			//printf("Line:%d delete %08p\r\n", __LINE__, (void*)pParam);
			delete pParam;
			pParam = nullptr;
			break;
		case CPop:
			if (!m_lstData.empty()) {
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
			pParam = nullptr;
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
protected:
	std::list<T> m_lstData;
	HANDLE m_hCompletionPort;
	HANDLE m_hThread;
	unsigned m_hThreadId;
	std::atomic<bool> m_isDestructing; //队列正在析构,析构时设为true
};

template<typename T>
class CSendQueue :public CQueue<T>, public ThreadFuncBase {
public:
	using CCALLBACK = int (ThreadFuncBase::*)(T& data);
	CSendQueue(ThreadFuncBase* obj, CCALLBACK callback) : CQueue<T>(), m_base(obj), m_callback(callback) {
		m_thread.Start();
		m_thread.UpdateWorker(::ThreadWorker(this, (FUNCTYPE)&CSendQueue<T>::threadTick));
	}
	virtual ~CSendQueue() {
		/*if (m_base != nullptr) {//CSendQueue构造时,将Client传了进来初始化m_base,而Client应该由它自己来析构
			delete m_base;
		}*/
		m_base = nullptr;
		m_callback = NULL;//应该不需要
		m_thread.StopThread();
	}
protected:
	virtual bool PopFront(T& data) { return false; }
	//投递至IOCP句柄
	bool PopFront() {
		typename CQueue<T>::IocpParam* Param = new typename CQueue<T>::IocpParam(CQueue<T>::CPop, T());
		if (CQueue<T>::m_isDestructing) {
			delete Param;
			Param = nullptr;
			return false;
		}
		bool ret = PostQueuedCompletionStatus(CQueue<T>::m_hCompletionPort, sizeof(*Param), (ULONG_PTR)&Param, NULL);
		if (!ret) {
			delete Param;
			Param = nullptr;
			return false;
		}
		return ret;
	}
protected:
	int threadTick() {
		if (WaitForSingleObject(CQueue<T>::m_hThread, 0) != WAIT_TIMEOUT)
			return 0;
		if (!CQueue<T>::m_lstData.empty()) {
			PopFront();
		}
		//Sleep(1);
		return 0;
	}

	virtual void DealParam(CQueue<T>::PPARAM* pParam) {
		switch (pParam->nOperator) {
		case CQueue<T>::CPush:
			CQueue<T>::m_lstData.push_back(pParam->Data);
			//printf("Line:%d delete %08p\r\n", __LINE__, (void*)pParam);
			delete pParam;
			pParam = nullptr;
			break;
		case CQueue<T>::CPop:
			if (!CQueue<T>::m_lstData.empty()) {
				pParam->Data = CQueue<T>::m_lstData.front();
				if ((m_base->*m_callback)(pParam->Data) == 0)
					CQueue<T>::m_lstData.pop_front();
			}
			delete pParam;
			break;
		case CQueue<T>::CSize:
			pParam->nOperator = CQueue<T>::m_lstData.size();
			if (pParam->hEvent != NULL) {
				SetEvent(pParam->hEvent);
			}
			break;
		case CQueue<T>::CClear:
			CQueue<T>::m_lstData.clear();
			delete pParam;
			pParam = nullptr;
			break;
		default:
			OutputDebugString("unkown operator!\r\n");
			break;
		}
	}
private:
	ThreadFuncBase* m_base;
	CCALLBACK m_callback;
	CThread m_thread;
};

using SENDCALLBACK = CSendQueue<std::vector<char>>::CCALLBACK;