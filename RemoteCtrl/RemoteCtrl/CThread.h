#pragma once
#include "pch.h"

class ThreadFuncBase {};

typedef int (ThreadFuncBase::* FUNCTYPE)();

class ThreadWorker {
public:
	ThreadWorker() :thiz(nullptr), func(nullptr) {}

	ThreadWorker(void* obj, FUNCTYPE f) :thiz((ThreadFuncBase*)obj), func(f) {}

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

	bool IsValid() const {
		return (thiz != nullptr) && (func != nullptr);
	}
private:
	ThreadFuncBase* thiz;
	FUNCTYPE func;
};

class CThread {
public:
	CThread() : m_hThread(NULL), m_bStatus(false) {}

	virtual ~CThread() {
		StopThread();
		if (m_worker.load() != nullptr) {
			delete m_worker.load();
			m_worker.store(nullptr);
		}
		if (m_hThread) {
			CloseHandle(m_hThread);
			m_hThread = NULL; // 防止重复析构时再次关
		}
	}
	//true表示线程开启成功 false表示线程开启失败
	bool Start() {
		m_bStatus = true;
		m_hThread = (HANDLE)_beginthreadex(NULL, 0, &CThread::ThreadMain, this, 0, NULL);
		if (!IsValid()) {
			m_bStatus.store(false);
			//m_bStatus.store(false, std::memory_order_seq_cst);
			return false;
		}
		return true;
	}
	//该函数用于判断当前线程对象是否处于有效运行状态，即线程是否还在运行，没有异常终止或已经结束。
	//bool IsRunning() const{//语义更明确
	//	if (m_hThread == NULL || m_hThread == INVALID_HANDLE_VALUE) return false;
	//	DWORD exitCode = 0;
	//	if (!GetExitCodeThread(m_hThread, &exitCode)) return false;
	//	return exitCode == STILL_ACTIVE;
	//}
	bool IsValid() const {//返回true表示有效 返回false表示线程异常或者已经终止
		if (m_hThread == NULL || m_hThread == INVALID_HANDLE_VALUE)
			return false;
		return WaitForSingleObject(m_hThread, 0) == WAIT_TIMEOUT;//1 如果线程句柄不存在,返回false,如果等待超时,说明线程还在运行,
	}

	bool StopThread() {
		if (m_bStatus == false) return true;
		m_bStatus = false;
		DWORD ret = WaitForSingleObject(m_hThread, 1000);
		if (ret == WAIT_TIMEOUT) {
			TerminateThread(m_hThread, -1);//立即杀死目标线程，不经过任何清理过程。
		}
		UpdateWorker();
		return ret == WAIT_OBJECT_0;//WAIT_OBJECT_0，表示你等待的对象（如线程、事件、互斥体等）已经被“激发”或“有信号”，即等待成功，可以继续后续操作。
	}
	//安全地更新线程对象的工作任务（即回调函数和目标对象），并释放之前分配的 ThreadWorker 实例，防止内存泄漏。
	void UpdateWorker(const ::ThreadWorker& worker = ::ThreadWorker()) {
		/*if (m_worker.load() != NULL && (m_worker.load() != &worker)) {
			::ThreadWorker* pWorker = m_worker.load();
			TRACE("delete pWorker = %08X m_worker = %08X\r\n", pWorker, m_worker.load());
			m_worker.store(NULL);
			delete pWorker;
		}
		if (m_worker.load() == &worker) return;
		if (!worker.IsValid()) {
			m_worker.store(nullptr);
			return;
		}
		::ThreadWorker* pWorker = new ::ThreadWorker(worker);
		TRACE("new pWorker = %08X m_worker = %08X\r\n", pWorker, m_worker.load());
		m_worker.store(new ::ThreadWorker(worker));*/
		::ThreadWorker* oldWorker = m_worker.load();
		TRACE("old m_worker = %08X\r\n", oldWorker);
		if (oldWorker != nullptr) {
			delete oldWorker;
			m_worker.store(nullptr);
		}
		if (!worker.IsValid()) {
			return;
		}
		::ThreadWorker* newWorker = new ::ThreadWorker(worker);
		m_worker.store(newWorker);
		TRACE("new m_worker = %08X\r\n", newWorker);
	}

	//是否空闲,true表示空闲,false表示已经分配了工作
	bool IsIdle() {// 线程必须有效且没有分配任务才算空闲
		if (m_worker.load() == nullptr) return true;
		return !m_worker.load()->IsValid();
		//return IsValid() && (m_worker.load() == nullptr || !m_worker.load()->IsValid());//两句合并成这一句更严谨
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
			if (m_worker.load() == nullptr) {
				Sleep(1);
				continue;
			}
			::ThreadWorker worker = *m_worker.load();
			if (worker.IsValid()) {
				if (WaitForSingleObject(m_hThread, 0) == WAIT_TIMEOUT) {
					int ret = worker();
					if (ret != 0) {
						CString str;
						str.Format(_T("ThreadWorker 仿函数 ret = %d\r\n"), ret);
						TRACE("%s", str);
					}
					if (ret < 0) {
						::ThreadWorker* pWorker = m_worker.load();
						delete pWorker;
						m_worker.store(nullptr);
					}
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
	HANDLE m_hThread;//线程句柄
	std::atomic<bool> m_bStatus;//false表示线程要关闭 true表示线程正在运行
	std::atomic<::ThreadWorker*> m_worker;//false表示线程要关闭 true表示线程正在运行
};

class CThreadPool {
public:
	CThreadPool() = delete;
	// 创建N个线程,只初始化线程,并没有创建
	CThreadPool(size_t size) {
		m_threads.resize(size);
		for (size_t i = 0; i < size; ++i) {
			m_threads[i] = new CThread();
		}
	}
	~CThreadPool() {
		StopThreadPool();
		for (size_t i = 0; i < m_threads.size(); ++i) {
			delete m_threads[i];
			//m_threads[i] = nullptr;//不要加
		}
		m_threads.clear();
	}
	//创建所有线程
	bool Invoke() {
		bool ret = true;
		for (size_t i = 0; i < m_threads.size(); i++) {
			//判断线程是否创建成功
			if (m_threads[i]->Start() == false) {
				ret = false;
				break;
			}
		}
		if (!ret) {//如果启动失败,关闭其他所有线程
			for (size_t i = 0; i < m_threads.size(); i++) {
				m_threads[i]->StopThread();
			}
		}
		return ret;
	}

	void StopThreadPool() {
		for (size_t i = 0; i < m_threads.size(); i++) {
			m_threads[i]->StopThread();
		}
	}

	//返回-1表示分配失败,所有线程都在忙,>=0表示分配第I个线程来执行
	int DispatchWorker(const ThreadWorker& worker) {//优化思路:将空闲的编号放入一个列表中去,用一个从列表中移除,这样只需要看列表的size,size>0表示有空闲
		int index = -1;
		m_lock.lock();
		for (size_t i = 0; i < m_threads.size(); i++) {
			if (m_threads[i]->IsIdle()) {
				m_threads[i]->UpdateWorker(worker);
				index = i;
				break;
			}
		}
		m_lock.unlock();
		return index;
	}

	bool CheckThreadValid(size_t index) {
		if (index < m_threads.size()) {
			return m_threads[index]->IsValid();
		}
		return false;
	}
private:
	std::mutex m_lock;
	std::vector<CThread*> m_threads;
};
