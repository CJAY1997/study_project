#include "pch.h"
#include "Command.h"

CCommand::CCommand() : threadID(0) {
	struct {
		int nCmd;
		CMDFUNC func;
	}data[] = {
		{1,		&CCommand::MakeDriverInfo},
		{2,		&CCommand::MakeDirectoryInfo},
		{3,		&CCommand::RunFile},
		{4,		&CCommand::DownloadFile},
		{5,		&CCommand::MouseEvent},
		{6,		&CCommand::SendScreen},
		{7,		&CCommand::LockMachine},
		{8,		&CCommand::UnlockMachine},
		{9,		&CCommand::DeletelocalFile},
		{1981,	&CCommand::TestConnect},
		{-1,    NULL}
	};
	for (int i = 0; data[i].nCmd != -1; i++) {
		m_mapFunction.insert(std::pair<int, CMDFUNC>(data[i].nCmd, data[i].func));
		//m_mapFunction.insert(std::make_pair(data[i].nCmd, data[i].func));//方法2(简洁)
		//m_mapFunction[data[i].nCmd] = data[i].func;//方法3
	}
}

int CCommand::ExcuteCommand(int nCmd, std::list<CPacket>& lstPacket, CPacket& inPacket)
{
	std::map<int, CMDFUNC>::iterator it = m_mapFunction.find(nCmd);
	if (it == m_mapFunction.end()) {
		return -1;
	}
	TRACE("服务器执行命令: nCmd=%d, 函数指针=0x%p\r\n", nCmd, it->second);
	//成员指针解引用运算符
	return (this->*(it->second))(lstPacket, inPacket);
	// 获取迭代器指向的键值对
	//auto pair = *it;
	// 获取函数指针
	//CMD_FUNC function = pair.second;
	// 调用函数
	//return (this->*function)();
}
