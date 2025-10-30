#pragma once
#include "pch.h"

class CSockaddrIn {
public:
	CSockaddrIn() :m_addr{}, m_ip("0.0.0.0"), m_port(0) {
		m_addr.sin_family = AF_INET;
	}

	CSockaddrIn(sockaddr_in addr) {
		memcpy(&m_addr, &addr, sizeof(addr));
		m_ip = inet_ntoa(m_addr.sin_addr);
		m_port = ntohs(m_addr.sin_port);
	}

	// 从原始 uint32_t IP（主机字节序）和端口（主机字节序）构造
	CSockaddrIn(uint32_t nIP, uint16_t nPort) : m_addr{}, m_ip(), m_port(nPort) {
		m_addr.sin_family = AF_INET;
		m_addr.sin_port = htons(nPort);
		m_addr.sin_addr.s_addr = htonl(nIP);
		// 将IP转换为字符串形式存储
		struct in_addr addr;
		addr.s_addr = htonl(nIP);
		m_ip = inet_ntoa(addr);
	}

	// 从点分字符串 IP 和端口（主机字节序）构造
	CSockaddrIn(const std::string& strIP, short nPort) :m_ip(strIP), m_port(nPort) {
		m_addr.sin_family = AF_INET;
		m_addr.sin_port = htons(nPort);
		m_addr.sin_addr.s_addr = inet_addr(strIP.c_str());
	}

	// 拷贝构造与赋值
	CSockaddrIn(const CSockaddrIn& other) = default;
	CSockaddrIn& operator=(const CSockaddrIn& other) = default;
	// 转换运算符，允许传递给 socket API
	operator const sockaddr* () const { return reinterpret_cast<const sockaddr*>(&m_addr); }
	operator sockaddr* () { return reinterpret_cast<sockaddr*>(&m_addr); }

	// 更新缓存的字符串和端口（如果直接修改了 m_addr）
	void update() {
		m_ip = inet_ntoa(m_addr.sin_addr);
		// inet_ntoa返回静态缓冲区指针，线程不安全
		//char buf[INET_ADDRSTRLEN];
		//m_ip = inet_ntop(AF_INET, &m_addr.sin_addr, buf, sizeof(buf));
		m_port = ntohs(m_addr.sin_port);
	}
	std::string GetIP() const { return m_ip; }
	uint16_t GetPort() const { return m_port; }
	inline int size() const { return sizeof(sockaddr_in); }
private:
	sockaddr_in m_addr;
	std::string m_ip;
	uint16_t m_port;
};

class CBuffer {
public:
	CBuffer() = default;

	explicit CBuffer(const char* str) {
		if (str) m_str.assign(str, std::strlen(str));
	}

	explicit CBuffer(size_t size) {
		m_str.resize(size);
	}

	CBuffer(const void* buffer, size_t size) {
		if (buffer && size) m_str.assign(static_cast<const char*>(buffer), size);
	}

	~CBuffer() = default;

	const char* c_str() {
		// 若需要 null-terminated 字符串，确保最后一个字节为 '\0'
		if (m_str.empty() || m_str.back() != '\0') m_str.push_back('\0');
		return m_str.c_str();
	}

	size_t size() const { return m_str.size(); }
	void resize(size_t n) { m_str.resize(n); }

	operator char* () { return (char*)m_str.c_str(); }
	operator const char* () const { return m_str.c_str(); }

	operator BYTE* () { return (BYTE*)c_str(); }
	operator const BYTE* () const { return (const BYTE*)m_str.c_str(); }

private:
	std::string m_str;
};

enum class SockType { TCP, UDP };
enum class RoleType { SERVER, CLIENT };

class CSocket {
public:
	CSocket(SockType nType = SockType::TCP, RoleType role= RoleType::SERVER) : m_type(nType), m_role(role) {	
	
	}

	~CSocket() {
		close();
	}

	bool InitEnv() {
		#ifdef _WIN32
				WSADATA WSAData;
				if (WSAStartup(MAKEWORD(2, 2), &WSAData) != 0) {
					printf("Failed. Error Code: %d\n", WSAGetLastError());
					return false;
				}
		#endif
		int socktype = (m_type == SockType::TCP) ? SOCK_STREAM : SOCK_DGRAM;
		m_socket = socket(AF_INET, socktype, 0);
		if (m_socket == -1) {
			perror("socket");
			return false;
		}
		if (m_role == RoleType::SERVER&& m_type == SockType::TCP) {//如果是TCP且是客户端,则设置端口复用
			int opt = 1;
			setsockopt(m_socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
			return true;
		}
		return true;
	}

	bool ClearEnv() {

	}

	int Bind(const std::string& ip, const uint16_t port) {
		if (m_role == RoleType::SERVER) {
			m_addr = CSockaddrIn(ip, port);
			return bind(m_socket, m_addr, m_addr.size());
		}
		return -1;
	}

	int Bind(const uint32_t nIP, const uint16_t nPort) {
		if (m_role == RoleType::SERVER) {
			m_addr = CSockaddrIn(nIP, nPort);
			return bind(m_socket, m_addr, m_addr.size());
		}
		return -1;
	}

	int Listen(int backlog = 5) {
		if (m_type == SockType::TCP && m_role == RoleType::SERVER)
			return listen(m_socket, backlog);
		return -1;
	}
	
	int Accept(sockaddr_in* cliAddr = nullptr) {
		if (m_type == SockType::TCP && m_role == RoleType::SERVER) {
			socklen_t len = sizeof(sockaddr_in);
			int conn = accept(m_socket, (sockaddr*)cliAddr, &len);
			if (conn < 0)
				perror("accept");
			return conn;
		}
		return -1;
	}

	int Connect(const std::string& ip, const uint16_t port) {
		return connect(m_socket, m_addr,sizeof(sockaddr));
	}
	int Send(const char* buffer, size_t size) {
		return send(m_socket, buffer, size, 0);
	}

	int Recv(CBuffer& buffer) {
		return recv(m_socket, buffer, buffer.size(), 0);
	}

	int Sendto(const CBuffer& buffer,const CSockaddrIn& to) {
		return sendto(m_socket, buffer, buffer.size(), 0, to, to.size());
	}

	int Recvfrom(CBuffer& buffer,CSockaddrIn& from) {
		int len = from.size();
		int ret = ::recvfrom(m_socket, buffer, buffer.size(), 0, from, &len);
		if (ret > 0) {
			from.update();
			return ret;
		}
		return -1;
	}

	operator SOCKET() const { return m_socket; } // 可用于 const 对象
	//operator SOCKET() { return m_socket; } // 仅可用于非 const 对象
	bool operator==(SOCKET sock) const {
		return m_socket == sock;
	}

	CSocket(const CSocket&) = delete;
	CSocket& operator=(const CSocket&) = delete;

	CSocket(CSocket&& other) noexcept : m_socket(other.m_socket), m_type(other.m_type), m_role(other.m_role), m_addr(other.m_addr) {
		other.m_socket = INVALID_SOCKET;
	}
	CSocket& operator=(CSocket&& other) noexcept {
		if (this != &other) {
			closesocket(m_socket);
			m_socket = other.m_socket;
			other.m_socket = INVALID_SOCKET;
		}
		return *this;
	}

	void close() {
		if (m_socket != INVALID_SOCKET) {
			closesocket(m_socket);
			m_socket = INVALID_SOCKET;
		}
	}

private:
	int m_socket = -1;
	SockType m_type;
	RoleType m_role;
	CSockaddrIn m_addr{};        // 本地地址
	CSockaddrIn m_peeraddr{};    // 对端地址
};

//typedef std::shared_ptr<CSocket> CSOCKET;
using CSOCKET = std::shared_ptr<CSocket>;