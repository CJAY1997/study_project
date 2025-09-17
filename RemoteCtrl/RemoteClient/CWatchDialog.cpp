// CWatchDialog.cpp: 实现文件
//

#include "pch.h"
#include "RemoteClient.h"
#include "CWatchDialog.h"
#include "afxdialogex.h"
#include "RemoteClientDlg.h"
#include "ClientController.h"
#include "CJAYTool.h"

// CWatchDialog 对话框

IMPLEMENT_DYNAMIC(CWatchDialog, CDialog)

CWatchDialog::CWatchDialog(CWnd* pParent /*=nullptr*/)
	: CDialog(IDD_DLG_WATCH, pParent) {
	m_isFull = false;
	m_nObjWidth = -1;
	m_nObjHeight = -1;
}

CWatchDialog::~CWatchDialog(){}

void CWatchDialog::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_WATCH, m_picture);
}


BEGIN_MESSAGE_MAP(CWatchDialog, CDialog)
	ON_WM_TIMER()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_RBUTTONDBLCLK()
	ON_WM_RBUTTONDOWN()
	ON_WM_RBUTTONUP()
	ON_WM_MOUSEMOVE()
	//注册消息函数
	ON_STN_CLICKED(IDC_WATCH, &CWatchDialog::OnStnClickedWatch)
	ON_BN_CLICKED(IDC_BTN_LOCK, &CWatchDialog::OnBnClickedBtnLock)
	ON_BN_CLICKED(IDC_BTN_UNLOCK, &CWatchDialog::OnBnClickedBtnUnlock)
	ON_MESSAGE(WM_SEND_PACK_ACK,&CWatchDialog::OnSendPacketAck)
END_MESSAGE_MAP()

// CWatchDialog 消息处理程序

BOOL CWatchDialog::OnInitDialog()
{
	CDialog::OnInitDialog();

	// TODO:  在此添加额外的初始化
	//SetTimer(0, 45, NULL);
	return TRUE;  // return TRUE unless you set the focus to a control
				  // 异常: OCX 属性页应返回 FALSE
}

void CWatchDialog::OnTimer(UINT_PTR nIDEvent)//控件消息添加WM_TIMER, OnInitDialog()设置时间间隔
{
	//if (nIDEvent == 0) {//只处理 ID 为 0 的定时器
	//	if (m_isFull) {
	//		CRect rect;
	//		m_picture.GetClientRect(rect);
	//		//显示图片  设备上下文DC:DeviceContext:文字\图形\绘制\背景
	//		//pParent->GetImage().BitBlt(m_picture.GetDC()->GetSafeHdc(), 0, 0, SRCCOPY);//绘制
	//		m_nObjHeight = m_image.GetHeight();
	//		m_nObjWidth = m_image.GetWidth();
	//		m_image.StretchBlt(
	//			m_picture.GetDC()->GetSafeHdc(), 0, 0, rect.Width(), rect.Height(), SRCCOPY);//缩放绘制
	//		m_picture.InvalidateRect(NULL);// 刷新控件，触发重绘
	//		TRACE("更新图片完成 (%d)*(%d) %08X\r\n", m_nObjWidth, m_nObjHeight, (HBITMAP)m_image);
	//		m_image.Destroy();//绘制完销毁
	//		m_isFull = false;
	//	}
	//}
	CDialog::OnTimer(nIDEvent);
}

//屏幕坐标（Screen Coordinates）​​
//​定义​：相对于整个屏幕左上角的坐标（(0, 0)是屏幕的左上角）。
//​特点​：
//全局坐标系，不受窗口位置影响。
//例如，GetCursorPos(&point)获取的是屏幕坐标。
//窗口的 GetWindowRect()返回的也是屏幕坐标。

CPoint CWatchDialog::UserPoint2ScreenPoint(CPoint& point, bool isScreen) {// isScreen默认false
	CRect clientRect;
	if (isScreen)ClientToScreen(&point);//转换为相对屏幕左上角的坐标(屏幕内的绝对坐标)
		m_picture.ScreenToClient(&point);//全局坐标到客户区域坐标
	TRACE("Screen坐标转换为Client坐标 X=%d Y=%d\r\n", point.x, point.y);
	//本地坐标,到远程坐标
	m_picture.GetWindowRect(clientRect);//获取 m_picture图片控件相对于屏幕的整个窗口矩形​
	TRACE("监控控件的 X = %d Y = %d\r\n", clientRect.Width(), clientRect.Height());
	return CPoint(point.x * m_nObjWidth / clientRect.Width(),
		point.y * m_nObjHeight / clientRect.Height());
}

LRESULT CWatchDialog::OnSendPacketAck(WPARAM wParam, LPARAM lParam) {
	TRACE("CWatchDialog threadId = %d\r\n", GetCurrentThreadId());
	if (lParam == -1 || (lParam == -2)) {
		//TODO:错误处理
	}
	else if (lParam == 1) {
		//对方关闭了套接字
	} else {
		CPacket* pPacket = (CPacket*)wParam;
		if (pPacket != NULL) {
			CPacket head = *(CPacket*)wParam;
			delete (CPacket*)wParam;
			switch (head.sCmd) {
			case 6:
			{
				CCJAYTool::Byte2Image(m_image, head.strData);
				CRect rect;
				m_picture.GetClientRect(rect);
				m_nObjHeight = m_image.GetHeight();
				m_nObjWidth = m_image.GetWidth();
				m_image.StretchBlt(
					m_picture.GetDC()->GetSafeHdc(), 0, 0, rect.Width(), rect.Height(), SRCCOPY);//缩放绘制
				m_picture.InvalidateRect(NULL);// 刷新控件，触发重绘
				TRACE("更新图片完成 (%d)*(%d) %08X\r\n", m_nObjWidth, m_nObjHeight, (HBITMAP)m_image);
				m_image.Destroy();//绘制完销毁
				break;
			}
			case 5:
				TRACE("远程端应答了鼠标操作\r\n");
				break;
			case 7:
				break;
			case 8:
				break;
			default:
				break;
			}
		}
	}
	return 0;
}

void CWatchDialog::OnLButtonDblClk(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		//坐标转换
		CPoint remote = UserPoint2ScreenPoint(point);
		//封装
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 0;//左键
		event.nAction = 2;//双击
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(),5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnLButtonDblClk(nFlags, point);
}
//左键单击按下
void CWatchDialog::OnLButtonDown(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		TRACE("客户端捕获坐标X=%d Y=%d\r\n", point.x, point.y);
		CPoint remote = UserPoint2ScreenPoint(point);
		TRACE("转换后的坐标X=%d Y=%d\r\n", point.x, point.y);
		TRACE("发送的远程坐标X=%d Y=%d\r\n", remote.x, remote.y);
		MOUSEEV event;
		event.ptXY = remote;//ptXY是Point类 remote是CPoint类
		event.nButton = 0;//左键
		event.nAction = 2;//按下
		bool ret = CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
		TRACE("鼠标事件发送结果");
	}
	CDialog::OnLButtonDown(nFlags, point);
}
//左键单击抬起
void CWatchDialog::OnLButtonUp(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 0;//左键
		event.nAction = 3;//弹起
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnLButtonUp(nFlags, point);
}
//右键双击
void CWatchDialog::OnRButtonDblClk(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 1;//左键
		event.nAction = 1;//双击
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnRButtonDblClk(nFlags, point);
}
//右键单击按下
void CWatchDialog::OnRButtonDown(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 1;//右键
		event.nAction = 2;//按下 TODO:服务端做对应的修改
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnRButtonDown(nFlags, point);
}
//右键单击抬起
void CWatchDialog::OnRButtonUp(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 1;//右键
		event.nAction = 0;//弹起
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnRButtonUp(nFlags, point);
}
//鼠标移动
void CWatchDialog::OnMouseMove(UINT nFlags, CPoint point) {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 8;//没有按键
		event.nAction = 0;
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
	CDialog::OnMouseMove(nFlags, point);
}

void CWatchDialog::OnStnClickedWatch() {
	if (m_nObjWidth != -1 && m_nObjHeight != -1) {
		CPoint point;
		GetCursorPos(&point);
		CPoint remote = UserPoint2ScreenPoint(point);
		MOUSEEV event;
		event.ptXY = remote;
		event.nButton = 0;//左键
		event.nAction = 0;//单击
		CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 5, true, (BYTE*)&event, sizeof(event));
	}
}

void CWatchDialog::OnOK()//类视图-重写类里的OnOK()
{
	//CDialog::OnOK();//注释后窗口按回车键不会关闭
}
//锁机
void CWatchDialog::OnBnClickedBtnLock() {
	CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 7);
}
//解锁
void CWatchDialog::OnBnClickedBtnUnlock() {
	CClientController::getInstance()->SendCommandPacket(GetSafeHwnd(), 8);
}
