#pragma once
#include "pch.h"

class ThreadFuncBase {};

typedef int (ThreadFuncBase::* FUNCTYPE)();

class ThreadWorker {
public:
	ThreadWorker() :thiz(nullptr), func(nullptr) {}

	ThreadWorker(ThreadFuncBase* obj, FUNCTYPE f) :thiz(obj), func(f) {}

	ThreadWorker(const ThreadWorker& other) {
		thiz = other.thiz;
		func = other.func;
	}

	ThreadWorker& operator=(const ThreadWorker& other) {
		if (this != &other) {
			thiz = other.thiz;
			func = other.func;
		}
		return *this;
	}
	//仿函数
	int operator()() {
		if (IsValid()) {
			return (thiz->*func)();
		}
		return -1;
	}

	bool IsValid() {
		return (thiz != nullptr) && (func != nullptr);
	}
private:
	ThreadFuncBase* thiz;
	FUNCTYPE func;
};

class CThread {
public:
	CThread() : m_hThread(NULL) {
	}

	virtual ~CThread() {
		Stop();
		if (m_hThread) CloseHandle(m_hThread);
	}
	//true表示线程开启成功 false表示线程开启失败
	bool Start() {
		m_bStatus = true;
		m_hThread = (HANDLE)_beginthreadex(NULL, 0, &CThread::ThreadMain, this, 0, NULL);
		if (!IsValid()) {
			m_bStatus = false;
			return false;
		}
		return true;
	}

	bool IsValid() const {//返回true表示有效 返回false表示线程异常或者已经终止
		if (m_hThread == NULL || m_hThread == INVALID_HANDLE_VALUE) return false;
		return WaitForSingleObject(m_hThread, 0) == WAIT_TIMEOUT;//1 如果线程句柄不存在,返回false
	}

	bool Stop() {
		if (m_bStatus == false) return true;
		m_bStatus = false;
		bool ret =  WaitForSingleObject(m_hThread, INFINITE) == WAIT_OBJECT_0;
		UpdateWorker();
		return ret;
	}
	
	void UpdateWorker(const ::ThreadWorker& worker = ::ThreadWorker()) {
		if (m_worker.load() != nullptr) {
			::ThreadWorker* pWorker = m_worker.load();
			m_worker.store(nullptr);//store():安全的写入一个新值到原子变量
			delete pWorker;
		}
		m_worker.store(new ::ThreadWorker(worker));
	}

	//是否空闲,true表示空闲,false表示已经分配了工作
	bool IsIdle() {
		::ThreadWorker* w = m_worker.load(std::memory_order_acquire);
		return !w->IsValid();
	}

	// 禁止拷贝和赋值，因为线程对象不应该被复制
	CThread(const CThread&) = delete;
	CThread& operator=(const CThread&) = delete;
	CThread(CThread&& other) noexcept
		: m_hThread(other.m_hThread),
		m_bStatus(other.m_bStatus.load()),
		m_worker(other.m_worker.load()) {
		other.m_hThread = NULL;
		other.m_worker.store(nullptr);
	}

	CThread& operator=(CThread&& other) noexcept {
		if (this != &other) {
			m_hThread = other.m_hThread;
			m_bStatus.store(other.m_bStatus.load());
			m_worker.store(other.m_worker.load());
			other.m_hThread = NULL;
			other.m_worker.store(nullptr);
		}
		return *this;
	}
private:
	virtual void ThreadWorker() {
		while (m_bStatus) {
			::ThreadWorker* worker = m_worker.load();
			if (worker->IsValid()) {
				int ret = (*worker)();
				if (ret != 0) {
					CString str;
					str.Format(_T("Thread Found warning code %d\r\n"), ret);
					TRACE("%s", str);
				}
				if (ret < 0) {
					m_worker.store(nullptr);
				}
			}
			else { 
				Sleep(1);
			}
		}
	}

	static unsigned __stdcall ThreadMain(void* arg) {
		CThread* thiz = (CThread*)arg;
		if (thiz) {
			thiz->ThreadWorker();
			return 0;
		}
		return 0;
		//_endthreadex(0);
	}
private:
	HANDLE m_hThread;
	std::atomic<bool> m_bStatus;//false表示线程要关闭 true表示线程正在运行
	std::atomic<::ThreadWorker*> m_worker;//false表示线程要关闭 true表示线程正在运行
};

class CThreadPool {
public:
	CThreadPool(size_t size) {
		m_threads.resize(size);
	}
	CThreadPool() {}
	~CThreadPool(){
		Stop();
		m_threads.clear();
	}

	bool Invoke() {
		bool ret = true;
		for (size_t i = 0; i < m_threads.size(); i++) {
			if (m_threads[i].Start() == false) {
				ret = false;
				break;
			}
		}
		if (!ret) {//如果启动失败,关闭其他所有线程
			for (size_t i = 0; i < m_threads.size(); i++) {
				m_threads[i].Stop();
			}
		}
		return ret;
	}

	void Stop() {
		for (size_t i = 0; i < m_threads.size(); i++) {
			m_threads[i].Stop();
		}
	}

	//返回-1表示分配失败,所有线程都在忙,>=0表示分配第I个线程来执行
	int DispatchWorker(const ThreadWorker& worker) {//优化思路:将空闲的编号放入一个列表中去,用一个从列表中移除,这样只需要看列表的size,size>0表示有空闲
		int index = -1;
		m_lock.lock();
		for (size_t i = 0; i < m_threads.size(); i++) {
			if (m_threads[i].IsIdle()) {
				m_threads[i].UpdateWorker(worker);
				index = i;
				break;
			}
		}
		m_lock.unlock();
		return index;
	}

	bool CheckThreadValid(size_t index) {
		if (index < m_threads.size()) {
			return m_threads[index].IsValid();
		}
		return false;
	}
private:
	std::mutex m_lock;
	std::vector<CThread> m_threads;
};
