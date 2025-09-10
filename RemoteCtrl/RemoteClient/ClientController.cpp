#include "pch.h"
#include "ClientController.h"
#include "ClientSocket.h"

std::map <UINT, CClientController::MSGFUNC> CClientController::m_mapFunc;
CClientController* CClientController::m_instance = nullptr;
CClientController::CHelper CClientController::m_helper;

CClientController* CClientController::getInstance() {
	if (m_instance == nullptr) {
		m_instance = new CClientController();
		TRACE("CClientController size is %zu\r\n", sizeof(*m_instance));
		struct { UINT nMsg; MSGFUNC func; } MsgFuncs[] = {
			{WM_SHOW_STATUS,	&CClientController::OnShowStatus},
			{WM_SHOW_WATCH,		&CClientController::OnShowWatcher},
			{(UINT)-1,				NULL}
		};
		for (int i = 0; MsgFuncs[i].func != NULL; i++) {
			// 传统写法
			m_instance->m_mapFunc.insert(std::pair<UINT, MSGFUNC>(MsgFuncs[i].nMsg, MsgFuncs[i].func));
			//m_instance->m_mapFunc.insert(std::make_pair(MsgFuncs[i].nMsg, MsgFuncs[i].func));//make_pair自动推导类型
			//// 现代C++推荐写法
			//m_instance->m_mapFunc.insert({ MsgFuncs[i].nMsg, MsgFuncs[i].func });//更简洁
			//m_instance->m_mapFunc.emplace(MsgFuncs[i].nMsg, MsgFuncs[i].func);;//更高效,用于在容器中“原地构造”元素。它接受构造元素所需的参数，容器在内部直接用这些参数构造元素对象，避免了额外的拷贝或移动
		}
	}
	return m_instance;
}

int CClientController::Invoke(CWnd*& m_pMainWnd) {//Invoke调用的意思
	m_pMainWnd = &m_remoteDlg;// m_remoteDlg设置为主窗口
	return m_remoteDlg.DoModal();
}

LRESULT CClientController::SendMessage(MSG msg) {
	HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);//唯一的,可以替代uuid
	MSGINFO info(msg);
	PostThreadMessage(m_nThreadID, WM_SEND_MESSAGE, (WPARAM)&info, (LPARAM)&hEvent);//将消息放入目标线程的消息队列，调用线程非阻塞
	WaitForSingleObject(hEvent, INFINITE);//等待hevent事件
	CloseHandle(hEvent);
	return info.result;
}

int CClientController::InitController() {
	m_hThread = (HANDLE)_beginthreadex(NULL, 0, &CClientController::threadEntry, this, 0, &m_nThreadID);//基于CreateThread,_beginthread成功创建线程，返回线程句柄（可转换为 HANDLE 用于系统API）
	m_statusDlg.Create(IDD_DLG_STATUS, &m_remoteDlg);
	return 0;
}

unsigned __stdcall CClientController::threadEntry(void* arg) {
	CClientController* thiz = (CClientController*)arg;
	TRACE("消息循环线程开始执行.....\r\n");
	thiz->threadFunc();
	_endthreadex(0);
	return 0;
}

void CClientController::threadFunc() {
	MSG msg;
	while (::GetMessage(&msg, NULL, 0, 0)) {//消息循环
		TRACE("消息循环线程执行中.....\r\n");
		::TranslateMessage(&msg);// 消息转换-转换键盘消息为字符格式（WM_KEYDOWN→ WM_CHAR）
		::DispatchMessage(&msg);//消息分发	调用目标窗口的 WndProc处理消息。将消息发送到窗口过程以进行处理。
		if (msg.message == WM_SEND_MESSAGE) {
			MSGINFO* pmsg = (MSGINFO*)msg.wParam;
			HANDLE hEvent = (HANDLE)msg.lParam;
			std::map<UINT, MSGFUNC>::iterator it = m_mapFunc.find(pmsg->msg.message);
			if (it != m_mapFunc.end()) {
				//查询到则执行对应的消息函数
				pmsg->result = (this->*(it->second))(msg.message, pmsg->msg.wParam, pmsg->msg.lParam);//加*成员函数指针解引用符号
			}
			else {
				pmsg->result = -1;
			}
			SetEvent(hEvent);//通知外面有一个包可以收
		}
		else {
			std::map<UINT, MSGFUNC>::iterator it = m_mapFunc.find(msg.message);
			if (it != m_mapFunc.end()) {
				(this->*(it->second))(msg.message, msg.wParam, msg.lParam);
			}
		}
	}
}

int CClientController::SendCommandPacket(int nCmd, bool bAutoClose, BYTE* pData, size_t nLength, std::list<CPacket>* plstPacks) {//pData = nullptr, nLength = 0, plstPacks=nullptr
	TRACE("客户端发送命令: nCmd = %d %s start %lld\r\n", nCmd, __FUNCTION__, GetTickCount64());
	CClientSocket* pClient = CClientSocket::getInstance();
	//TODO:不应该直接发送,而是投入队列
	std::list<CPacket> lstPacks;//应答结果包,外部传进来的
	if (plstPacks == nullptr) {//外部关心应答就是传进来的plstPacks,不关心就是这个函数里的局部变量
		plstPacks = &lstPacks;
	}
	HANDLE hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);//安全属性,手动重置标志(BOOL),初始状态(BOOL),事件名称
	pClient->SendPacket(CPacket(nCmd, pData, nLength, hEvent), *plstPacks, bAutoClose);
	CloseHandle(hEvent);//回收事件句柄,防止资源耗尽
	if (plstPacks->size() > 0) {
		TRACE("客户端收到返回命令: nCmd = %d %s end %lld\r\n", nCmd, __FUNCTION__, GetTickCount64());
		return plstPacks->front().sCmd;
	}
	TRACE("Client: nCmd = %d %s end %lld\r\n", nCmd, __FUNCTION__, GetTickCount64());
	return -1;
}



LRESULT CClientController::OnShowStatus(UINT nMsg, WPARAM wParam, LPARAM lParam)
{
	return m_statusDlg.ShowWindow(SW_SHOW);
}

LRESULT CClientController::OnShowWatcher(UINT nMsg, WPARAM wParam, LPARAM lParam) {
	return m_watchDlg.DoModal();
}

int CClientController::DownFile(CString strPath) {
	CFileDialog dlg(FALSE, NULL,
		strPath, OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY, NULL, &m_remoteDlg);// 创建文件对话框以选择保存路径
	int result = dlg.DoModal();
	if (result == IDOK) {//返回值是 IDOK 或 IDCANCEL，表示用户是点击了“确定”还是“取消”按钮。
		m_strRemote = dlg.GetPathName();
		m_strLocal = dlg.GetPathName();
		m_hThreadDownload = (HANDLE)_beginthread(&CClientController::threadEntryForDownFile, 0, this);//参数1:线程的入口函数，必须是一个接受 void* 参数并返回 void 的函数
		if (WaitForSingleObject(m_hThreadDownload, 0) == WAIT_TIMEOUT) {
			return -1;
		}
		m_statusDlg.BeginWaitCursor();//光标设置为沙漏状态
		m_statusDlg.m_info.SetWindowText(_T("命令正在执行中!"));
		m_statusDlg.ShowWindow(SW_SHOW);// 显示状态对话框
		m_statusDlg.CenterWindow(&m_remoteDlg);// 将对话框居中
		m_statusDlg.SetActiveWindow();// 设置为活动窗口
	}
	else if (result == IDCANCEL) {
		m_statusDlg.ShowWindow(SW_HIDE);
		::MessageBox(NULL, _T("已取消下载文件!"), _T("提示!"), MB_OK);
	}
	m_statusDlg.EndWaitCursor();
	return 0;
}

void CClientController::threadEntryForDownFile(void* arg) {
	CClientController* thiz = (CClientController*)arg;
	thiz->threadDownloadFile();
	//_endthread();
}

void CClientController::threadDownloadFile() {
	FILE* pFile = fopen(m_strLocal, "wb+");
	if (pFile == NULL) {
		AfxMessageBox("本地没有权限保存该文件,或者文件无法创建!!!");
		m_statusDlg.ShowWindow(SW_HIDE);
		m_statusDlg.EndWaitCursor();
		return;
	}
	CClientSocket* pClient = CClientSocket::getInstance();
	do {
		int ret = SendCommandPacket(4, false, (BYTE*)(LPCSTR)m_strRemote, m_strRemote.GetLength());
		long long nLength = *(long long*)pClient->GetPacket().strData.c_str();//先收到文件长度
		//TRACE("nLength=%d\r\n", nLength);
		if (nLength == 0) {
			AfxMessageBox(_T("文件长度为零或者无法读取文件,或者文件无法创建"));
			break;
		}
		long long nCount = 0;
		while (nCount < nLength) {
			ret = pClient->DealCommand();
			if (ret < 0) {
				AfxMessageBox("传输失败!!");
				TRACE("传输失败: ret =%d\r\n", ret);
				break;
			}
			CPacket packet(pClient->GetPacket());
			size_t t = fwrite(pClient->GetPacket().strData.c_str(), 1, pClient->GetPacket().strData.size(), pFile);
			nCount += pClient->GetPacket().strData.size();
		}
	} while (false);
	fclose(pFile);
	pClient->CloseSocket();
	m_statusDlg.ShowWindow(SW_HIDE);
	m_remoteDlg.EndWaitCursor();
	m_remoteDlg.MessageBox(_T("文件下载完成!"), _T("完成"));
}

void CClientController::StartWatchScreen() {
	m_isClosed = false;
	//m_watchDlg.SetParent(&m_remoteDlg);
	m_hThreadWatch = (HANDLE)_beginthread(&CClientController::threadEntryForWatchData, 0, this);
	// GetDlgItem(IDC_BTN_START_WATCH)->EnableWindow(FALSE);//点击之后按钮禁用
	m_watchDlg.DoModal();
	m_isClosed = true;
	WaitForSingleObject(m_hThreadWatch, 500);
	// 等待线程结束（需将 uintptr_t 转换为 HANDLE）
	//??为什么要等待线程结束
}

void CClientController::threadEntryForWatchData(void* arg) {
	CClientController* thiz = (CClientController*)arg;
	thiz->threadWatchScreen();
	_endthread();
}

void CClientController::threadWatchScreen() {//可能存在异步问题,导致程序崩溃
	Sleep(50);
	while (!m_isClosed) {
		if (m_watchDlg.isFull() == false) {
			std::list<CPacket> lstPacks;
			int ret = SendCommandPacket(6, false, NULL, 0, &lstPacks);
			TRACE("开始监控\r\n");
			if (ret == 6) {
				if (CCJAYTool::Byte2Image(m_watchDlg.GetImage(), lstPacks.front().strData) == 0) {
					m_watchDlg.SetImageStatus(true);
					TRACE("成功设置图片 %08X\r\n", (HBITMAP)m_watchDlg.GetImage());
					//TRACE("和校验%: %04X\r\n", lstPacks.front().sSum);
				}
				else {
					TRACE("获取图片失败! ret = %d\r\n", ret);
				}
			}
			else {
				TRACE("获取图片失败! ret = %d\r\n", ret);
			}
		}
		Sleep(1);
	}
	TRACE("Client: thread end %d\r\n",m_isClosed);
}

//LRESULT CClientController::OnSendPack(UINT nMsg, WPARAM wParam, LPARAM lParam)
//{
//	CClientSocket* pClient = CClientSocket::getInstance();
//	CPacket* pPacket = (CPacket*)wParam;
//	return pClient->Send(*pPacket);
//}

//LRESULT CClientController::OnSendData(UINT nMsg, WPARAM wParam, LPARAM lParam)
//{
//	CClientSocket* pClient = CClientSocket::getInstance();
//	char* pBuffer = (char*)wParam;
//	return pClient->Send(pBuffer, (size_t)lParam);
//}