#pragma once
template <class T>
class CQueue
{//线程安全的队列(利用IOCP实现)
public:
	CQueue();
	~CQueue();
	bool Push(const T& data);
	bool Pop(T& data);
	size_t Size();
	void Clear();
private:
	static void threadEntry(void* arg);
	void threadMain();
private:
	std::list<T> m_lstData;
	HANDLE m_hCompeletionPort;
	HANDLE m_thread;
public:
	typedef struct IocpParam {
		int nOperator;//操作
		T strData;//数据
		HANDLE hEvent;//pop需要
		IocpParam(int op, const std::string& sData, _beginthread_proc_type cb = NULL) {
			nOperator = op;
			strData = sData;
			cbFunc = cb;
		}
		IocpParam() {
			nOperator = -1;
			strData = "";
			cbFunc = NULL;
		}
	}PPARAM;//Post Parameter 用于投递信息的结构体
	enum {
		CPush,
		CPop,
		CSize,
		CClear
	};
};

