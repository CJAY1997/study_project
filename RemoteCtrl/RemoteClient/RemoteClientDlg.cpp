
// RemoteClientDlg.cpp: 实现文件
//

#include "pch.h"
#include "framework.h"
#include "RemoteClient.h"
#include "RemoteClientDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
#include "CWatchDialog.h"

// 用于应用程序“关于”菜单项的 CAboutDlg 对话框

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

	// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

// 实现
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {

}

void CAboutDlg::DoDataExchange(CDataExchange* pDX) {
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

// CRemoteClientDlg 对话框

CRemoteClientDlg::CRemoteClientDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_REMOTECLIENT_DIALOG, pParent)
	, m_server_address(0)
	, m_nPort(_T(""))
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CRemoteClientDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_IPAddress(pDX, IDC_IPADDRESS_SERV, m_server_address);
	DDX_Text(pDX, IDC_EDIT_PORT, m_nPort);
	DDX_Control(pDX, IDC_TREE_DIR, m_Tree);
	DDX_Control(pDX, IDC_LIST_FILE, m_List);
}

int CRemoteClientDlg::SendCommandPacket(int nCmd, bool bAutoClose, BYTE* pData, size_t nLength) {
	UpdateData();//用于在对话框与关联的控件之间进行数据交换。调用它可以将控件的内容更新到成员变量，或将成员变量的值更新到控件。
	CClientSocket* pClient = CClientSocket::getInstance();
	bool ret = pClient->InitSocket(m_server_address, atoi((LPCTSTR)m_nPort));
	if (!ret) {
		AfxMessageBox("网络初始化失败!");
		return -1;
	}
	CPacket pack(nCmd, pData, nLength);
	ret = pClient->Send(pack);
	TRACE("Send Result = %d\r\n", ret);
	int cmd = pClient->DealCommand();
	TRACE("Ack Cmd = %d\r\n", cmd);
	if (bAutoClose) {
		pClient->CloseSocket();
	}
	return cmd;
}

BEGIN_MESSAGE_MAP(CRemoteClientDlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_BN_CLICKED(IDC_BTN_TEST, &CRemoteClientDlg::OnBnClickedBtnTest) //WM_COMMAND
	ON_BN_CLICKED(IDC_BTN_FILEINFO, &CRemoteClientDlg::OnBnClickedBtnFileinfo) //WM_COMMAND
	ON_NOTIFY(NM_DBLCLK, IDC_TREE_DIR, &CRemoteClientDlg::OnNMDblclkTreeDir) //WM_NOTIFY
	ON_NOTIFY(NM_CLICK, IDC_TREE_DIR, &CRemoteClientDlg::OnNMClickTreeDir) //WM_NOTIFY
	ON_NOTIFY(NM_RCLICK, IDC_LIST_FILE, &CRemoteClientDlg::OnNMRClickListFile) //WM_NOTIFY
	ON_COMMAND(ID_DOWNLOAD_FILE, &CRemoteClientDlg::OnDownloadFile) //WM_COMMAND
	ON_COMMAND(ID_DELETE_FILE, &CRemoteClientDlg::OnDeleteFile) //WM_COMMAND
	ON_COMMAND(ID_RUN_FILE, &CRemoteClientDlg::OnRunFile) //WM_COMMAND
	ON_MESSAGE(WM_SEND_PACKET, &CRemoteClientDlg::OnSendPacket) //注册消息③,WM_SEND_PACKET对应的处理函数是OnSendPacket()
	ON_BN_CLICKED(IDC_BTN_START_WATCH, &CRemoteClientDlg::OnBnClickedBtnStartWatch) //WM_COMMAND
	ON_WM_TIMER()
END_MESSAGE_MAP()

// CRemoteClientDlg 消息处理程序

BOOL CRemoteClientDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 将“关于...”菜单项添加到系统菜单中。

	// IDM_ABOUTBOX 必须在系统命令范围内。
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}
	// 设置此对话框的图标。  当应用程序主窗口不是对话框时，框架将自动
	//  执行此操作
	SetIcon(m_hIcon, TRUE);			// 设置大图标
	SetIcon(m_hIcon, FALSE);		// 设置小图标

	// TODO: 在此添加额外的初始化代码
	UpdateData();//将控件中的数据更新到成员变量
	m_server_address = 0x7F000001;//127.0.0.1
	//m_server_address = 0xC0A8021E;//192.168.2.30
	//m_server_address = 0xC0A8026A;//192.168.2.106
	m_nPort = _T("9527");
	UpdateData(FALSE);//更新控件可以让用户看到他们输入或选择的信息，确保界面与数据的一致性
	m_dlgStatus.Create(IDD_DLG_STATUS, this);
	m_dlgStatus.ShowWindow(SW_HIDE);
	m_isFull = false;
	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

void CRemoteClientDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialogEx::OnSysCommand(nID, lParam);
	}
}

// 如果向对话框添加最小化按钮，则需要下面的代码
//  来绘制该图标。  对于使用文档/视图模型的 MFC 应用程序，
//  这将由框架自动完成。

void CRemoteClientDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // 用于绘制的设备上下文

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// 使图标在工作区矩形中居中
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// 绘制图标
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

//当用户拖动最小化窗口时系统调用此函数取得光标
//显示。
HCURSOR CRemoteClientDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

void CRemoteClientDlg::OnBnClickedBtnTest()
{
	UpdateData();
	//m_server_address;
	CClientSocket* pClient = CClientSocket::getInstance();
	bool ret = pClient->InitSocket(m_server_address, atoi((LPCTSTR)m_nPort));
	if (!ret) {
		AfxMessageBox("网络初始化失败!");
		return;
	}
	CPacket pack(1981, NULL, 0);
	ret = pClient->Send(pack);
	TRACE("Send ret = %d\r\n", ret);
	int cmd = pClient->DealCommand();
	TRACE("ack=%d\r\n", cmd);
	pClient->CloseSocket();
	SendCommandPacket(1981);
}

void CRemoteClientDlg::OnBnClickedBtnFileinfo()
{
	int ret = SendCommandPacket(1);
	if (ret == -1) {
		AfxMessageBox(_T("命令处理失败!!!"));
		return;
	}
	CClientSocket* pClient = CClientSocket::getInstance();
	std::string drivers = pClient->GetPacket().strData;
	std::string dr{};
	m_Tree.DeleteAllItems();
	for (size_t i{}; i < drivers.size(); i++) {
		if (drivers[i] == ',') {
			dr += ':';
			HTREEITEM hTemp = m_Tree.InsertItem(dr.c_str(), TVI_ROOT, TVI_LAST);
			m_Tree.InsertItem(NULL, hTemp, TVI_LAST);
			dr.clear();
			continue;
		}
		dr += drivers[i];
	}
}

CString CRemoteClientDlg::GetPath(HTREEITEM hTree) {
	CString strRet, strTmp;
	do {
		strTmp = m_Tree.GetItemText(hTree);
		strRet = strTmp + "\\" + strRet;
		hTree = m_Tree.GetParentItem(hTree);
	} while (hTree != NULL);
	TRACE("[PATH]= %s \r\n", strRet);
	return strRet;
}

void CRemoteClientDlg::DeleteTreeChildrenItem(HTREEITEM hTree) {
	HTREEITEM hSub = NULL;
	do {
		hSub = m_Tree.GetChildItem(hTree);//返回该树项的第一个子项的句柄
		if (hSub != NULL) {//如果子节点不为空则删除
			m_Tree.DeleteItem(hSub);
		}
	} while (hSub != NULL);
}

void CRemoteClientDlg::LoadFileFinfo() {
	TRACE("加载文件信息\r\n");
	CPoint ptMouse;//声明一个 CPoint 对象 ptMouse，用于存储鼠标的坐标
	GetCursorPos(&ptMouse);//用于获取当前鼠标光标的位置,将ptMouse的地址传递给该函数，鼠标的当前坐标将被存储在ptMouse中
	m_Tree.ScreenToClient(&ptMouse);//将 ptMouse 中的屏幕坐标转换为树控件的坐标
	HTREEITEM hTreeSelected = m_Tree.HitTest(ptMouse, 0);//检测在指定坐标处是否有树项被点击,返回一个HTREEITEM类型的值，表示在该鼠标位置上所对应的树项。如果该位置没有任何树项，返回值将为NULL
	if (hTreeSelected == NULL)//如果啥也没点到,直接返回
		return;
	if (m_Tree.GetChildItem(hTreeSelected) == NULL)//如果点击的是文件,返回
		return;
	DeleteTreeChildrenItem(hTreeSelected);//每次点击都要删除所有子节点
	m_List.DeleteAllItems();
	CString strPath = GetPath(hTreeSelected);

	int nCmd = SendCommandPacket(2, false, (BYTE*)(LPCSTR)strPath, strPath.GetLength());
	PFILEINFO pInfo = (PFILEINFO)CClientSocket::getInstance()->GetPacket().strData.c_str();
	CClientSocket* pClient = CClientSocket::getInstance();
	int Count = 0;
	while (pInfo->HasNext) {
		TRACE("文件名:[%s] isdir:%d\r\n", pInfo->szFileName, pInfo->IsDirectory);
		if (pInfo->IsDirectory) {
			if (CString(pInfo->szFileName) == "." || CString(pInfo->szFileName) == "..") {
				int cmd = pClient->DealCommand();
				TRACE("ack: %d\r\n", cmd);
				if (cmd < 0) break;
				pInfo = (PFILEINFO)CClientSocket::getInstance()->GetPacket().strData.c_str();
				continue;
			}
			HTREEITEM hTemp = m_Tree.InsertItem(pInfo->szFileName, hTreeSelected, TVI_LAST);
			m_Tree.InsertItem("", hTemp, TVI_LAST);
		}
		else {
			m_List.InsertItem(0, pInfo->szFileName);
		}
		Count++;
		int cmd = pClient->DealCommand();
		TRACE("ack: %d\r\n", cmd);
		if (cmd < 0) break;
		pInfo = (PFILEINFO)CClientSocket::getInstance()->GetPacket().strData.c_str();
	}
	pClient->CloseSocket();
	TRACE("Client: 目录%s文件数为 = [%d]\r\n", strPath, Count);
}

void CRemoteClientDlg::LoadFileCurrent() {//刷新文件
	TRACE("刷新文件信息\r\n");
	HTREEITEM hTree = m_Tree.GetSelectedItem();
	CString strPath = GetPath(hTree);
	m_List.DeleteAllItems();
	int nCmd = SendCommandPacket(2, false, (BYTE*)(LPCSTR)strPath, strPath.GetLength());
	PFILEINFO pInfo = (PFILEINFO)CClientSocket::getInstance()->GetPacket().strData.c_str();
	CClientSocket* pClient = CClientSocket::getInstance();
	while (pInfo->HasNext) {
		TRACE("[%s] isdir %d\r\n", pInfo->szFileName, pInfo->IsDirectory);
		if (!pInfo->IsDirectory) {
			m_List.InsertItem(0, pInfo->szFileName);
		}
		int cmd = pClient->DealCommand();
		if (cmd < 0) break;
		pInfo = (PFILEINFO)CClientSocket::getInstance()->GetPacket().strData.c_str();
		continue;
	}
	pClient->CloseSocket();
}

void CRemoteClientDlg::OnNMClickTreeDir(NMHDR* pNMHDR, LRESULT* pResult) {//左键单击
	*pResult = 0;
	LoadFileFinfo();
}

void CRemoteClientDlg::OnNMDblclkTreeDir(NMHDR* pNMHDR, LRESULT* pResult) {//左键双击
	*pResult = 0;
	LoadFileFinfo();
}

void CRemoteClientDlg::OnNMRClickListFile(NMHDR* pNMHDR, LRESULT* pResult) {
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	*pResult = 0;
	CPoint ptMouse, ptList;//ptMouse多余?
	GetCursorPos(&ptMouse);
	ptList = ptMouse;
	m_List.ScreenToClient(&ptList);
	int ListSelected = m_List.HitTest(ptList);
	if (ListSelected < 0) return;
	CMenu menu;
	menu.LoadMenu(IDR_MENU_RCLICK);
	CMenu* pPupup = menu.GetSubMenu(0);
	if (pPupup != NULL) { //如果子菜单存在，使用 TrackPopupMenu 方法在鼠标点击的位置显示菜单。TPM_LEFTALIGN 表示菜单左对齐，TPM_RIGHTBUTTON 表示这是由右键点击触发的菜单。
		pPupup->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, ptMouse.x, ptMouse.y, this);
	}
}

void CRemoteClientDlg::OnDeleteFile() {
	HTREEITEM hSelected = m_Tree.GetSelectedItem();
	CString strPath = GetPath(hSelected);
	int nSelected = m_List.GetSelectionMark();
	CString strFile = m_List.GetItemText(nSelected, 0);
	strFile = strPath + strFile;
	int ret = SendCommandPacket(9, true, (BYTE*)(LPCSTR)strFile, strFile.GetLength());
	if (ret < 0) {
		AfxMessageBox("删除文件命令执行失败!!");
	}
	LoadFileCurrent();//TODO:文件夹中文件显示有BUG,会缺漏文件
}

void CRemoteClientDlg::OnRunFile() {
	HTREEITEM hSelected = m_Tree.GetSelectedItem();
	CString strPath = GetPath(hSelected);
	int nSelected = m_List.GetSelectionMark();
	CString strFile = m_List.GetItemText(nSelected, 0);
	strFile = strPath + strFile;
	int ret = SendCommandPacket(3, true, (BYTE*)(LPCSTR)strFile, strFile.GetLength());
	if (ret < 0) {
		AfxMessageBox("打开文件命令执行失败!!");
	}
}

LRESULT CRemoteClientDlg::OnSendPacket(WPARAM wParam, LPARAM lParam) {// ④ 实现消息处理函数
	int ret{ 0 };
	int cmd = wParam >> 1;
	switch (cmd) {
	case 4: {
		CString strFile = (LPCSTR)lParam;
		ret = SendCommandPacket(cmd, wParam & 1, (BYTE*)(LPCSTR)strFile, strFile.GetLength());
		break;
	}
	case 5: {//鼠标操作
		ret = SendCommandPacket(cmd, wParam & 1, (BYTE*)lParam, sizeof(MOUSEEV));
		break;
	}
	case 6: {
		ret = SendCommandPacket(cmd, wParam & 1);
		break;
	}
	case 7: {
		ret = SendCommandPacket(cmd, wParam & 1);
		break;
	}
	case 8: {
		ret = SendCommandPacket(cmd, wParam & 1);
		break;
	}
	default:
		ret = -1;
	}
	return ret;
}

void CRemoteClientDlg::OnDownloadFile() {
	////////添加线程函数
	_beginthread(CRemoteClientDlg::threadEntryForDownFile, 0, this);//参数1:线程的入口函数，必须是一个接受 void* 参数并返回 void 的函数
	BeginWaitCursor();//光标设置为沙漏状态
	m_dlgStatus.m_info.SetWindowText(_T("命令正在执行中!"));
	m_dlgStatus.ShowWindow(SW_SHOW);// 显示状态对话框
	m_dlgStatus.CenterWindow(this);// 将对话框居中
	m_dlgStatus.SetActiveWindow();// 设置为活动窗口
	//TODO: 大文件传输需要额外的处理
}

void CRemoteClientDlg::threadEntryForWatchData(void* arg) {
	CRemoteClientDlg* thiz = (CRemoteClientDlg*)arg;
	thiz->threadWatchData();
	_endthread();
}

void CRemoteClientDlg::threadDownFile() {
	int nListSelected = m_List.GetSelectionMark();
	CString strFile = m_List.GetItemText(nListSelected, 0);
	CFileDialog dlg(FALSE, NULL,
		m_List.GetItemText(nListSelected, 0),
		OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY, NULL, this);// 创建文件对话框以选择保存路径
	int result = dlg.DoModal();
	if (result == IDOK) {//返回值是 IDOK 或 IDCANCEL，表示用户是点击了“确定”还是“取消”按钮。
		FILE* pFile = fopen(dlg.GetPathName(), "wb+");
		if (pFile == NULL) {
			AfxMessageBox("没有权限保存该文件!!!");
			m_dlgStatus.ShowWindow(SW_HIDE);
			EndWaitCursor();
			return;
		}
		HTREEITEM hSelected = m_Tree.GetSelectedItem();
		strFile = GetPath(hSelected) + strFile;
		TRACE("[%s]\r\n", (LPCSTR)strFile);
		CClientSocket* pClient = CClientSocket::getInstance();
		do {
			//int ret = SendCommandPacket(4, false, (BYTE*)(LPCSTR)strFile, strFile.GetLength());
			int ret = SendMessage(WM_SEND_PACKET, 4 << 1 | 0, (LPARAM)(LPCSTR)strFile);
			if (ret < 0) {
				AfxMessageBox("执行下载命令失败!!!");
				TRACE("执行下载失败: ret =%d\r\n", ret);
				break;
			}
			long long nLength = *(long long*)pClient->GetPacket().strData.c_str();//先收到文件长度
			//TRACE("nLength=%d\r\n", nLength);
			if (nLength == 0) {
				AfxMessageBox(_T("文件长度为零或者无法读取文件,或者文件无法创建"));
				break;
			}
			long long nCount = 0;
			while (nCount < nLength)
			{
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
	}
	else if (result == IDCANCEL) {
		m_dlgStatus.ShowWindow(SW_HIDE);
		EndWaitCursor();
		MessageBox(_T("已取消下载文件!"), _T("提示!"), MB_OK);
		return;
	}
	m_dlgStatus.ShowWindow(SW_HIDE);
	EndWaitCursor();
	MessageBox(_T("文件下载完成!"), _T("完成"));
}

void CRemoteClientDlg::threadWatchData() {//可能存在异步问题,导致程序崩溃
	Sleep(50);
	CClientSocket* pClient = nullptr;
	do {
		pClient = CClientSocket::getInstance();
	} while (pClient == nullptr);
	while (!m_isClosed) {
		if (!m_isFull) {//更新数据到缓存
			int ret = SendMessage(WM_SEND_PACKET, 6 << 1 | 1);
			if (ret == 6) {
				BYTE* pData = (BYTE*)pClient->GetPacket().strData.c_str();
				HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, 0);//申请全局内存
				if (hMem == nullptr) {
					TRACE("内存不足了!");
					Sleep(1);
					continue;
				}
				IStream* pStream = nullptr;
				HRESULT hRet = CreateStreamOnHGlobal(hMem, TRUE, &pStream);
				if (hRet == S_OK) {
					ULONG length{ 0 };
					pStream->Write(pData, pClient->GetPacket().strData.size(), &length);
					LARGE_INTEGER bg = { 0 };
					pStream->Seek(bg, STREAM_SEEK_SET, NULL);//跳转到流的开头
					if ((HBITMAP)m_image != NULL) m_image.Destroy();
					m_image.Load(pStream);
					m_isFull = true;
				}
			}
			else {
				Sleep(1);
			}
		}
		else Sleep(1);
	}
}

void CRemoteClientDlg::threadEntryForDownFile(void* arg) {
	CRemoteClientDlg* thiz = (CRemoteClientDlg*)arg;
	thiz->threadDownFile();// 调用实际的下载逻辑
	_endthread();
}

void CRemoteClientDlg::OnBnClickedBtnStartWatch() {
	m_isClosed = false;
	CWatchDialog dlg(this);//先显示CWatchDialog这个框
	HANDLE hThread = (HANDLE)_beginthread(CRemoteClientDlg::threadEntryForWatchData, 0, this);//_beginthread成功创建线程，返回线程句柄（可转换为 HANDLE 用于系统API）
	// GetDlgItem(IDC_BTN_START_WATCH)->EnableWindow(FALSE);//点击之后按钮禁用
	dlg.DoModal();
	m_isClosed = true;
	WaitForSingleObject(hThread, 500);// 等待线程结束（需将 uintptr_t 转换为 HANDLE）
	//??为什么要等待线程结束
}

void CRemoteClientDlg::OnTimer(UINT_PTR nIDEvent) {
	CDialogEx::OnTimer(nIDEvent);
}