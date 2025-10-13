#pragma once

#ifdef _DEBUG
//#include <vld.h>      // 必须放最前面,至少在<afxwin.h>之前
#endif

#include "targetver.h"
#include <stdio.h>
#include <tchar.h>
#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS      // 部分 CString 构造函数将是显式的
#define _AFX_NO_MFC_CONTROLS_IN_DIALOGS         // 移除对话框中的 MFC 控件支持

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN            // 从 Windows 头文件中排除极少使用的内容
#endif

#include <afx.h>
#include <afxwin.h>         // MFC 核心组件和标准组件
#include <afxext.h>         // MFC 扩展
#ifndef _AFX_NO_OLE_SUPPORT
#include <afxdtctl.h>           // MFC 对 Internet Explorer 4 公共控件的支持
#endif
#ifndef _AFX_NO_AFXCMN_SUPPORT
#include <afxcmn.h>                     // MFC 对 Windows 公共控件的支持
#endif // _AFX_NO_AFXCMN_SUPPORT

#include <iostream>
#include <list>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <mutex>
#include <conio.h>
#include <WS2tcpip.h>
#include <map>
#include <memory>
#include <winsock2.h>    // 主要Winsock头文件
#include <mswsock.h>     // 包含AcceptEx等扩展函数的定义

