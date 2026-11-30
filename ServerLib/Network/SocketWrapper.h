#pragma once

// 완료됨.

#include <Winsock2.h>

class SocketWrapper {
private:
	SOCKET sock;
public:
	SocketWrapper(SOCKET _sock) : sock(_sock) {

	}
	~SocketWrapper() {
		if (sock != INVALID_SOCKET) {
			closesocket(sock);
		}
		
	}

	const SOCKET& GetSocket() const {
		return sock;
	}

	SocketWrapper(const SocketWrapper& other) = delete;
	SocketWrapper& operator=(const SocketWrapper& other) = delete;

	// 일단 지금은 이동도 불가능하게 막음. 추후 이동 가능할 수 있음.
	SocketWrapper(SocketWrapper&& other) = delete;
	SocketWrapper& operator=(SocketWrapper&& other) = delete;
};