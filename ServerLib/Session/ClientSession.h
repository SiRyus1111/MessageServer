#pragma once

#include <memory>

#include "../Network/SocketWrapper.h"

class ClientSession {
	SocketWrapper socket_wrap;
	bool is_sending;
public:
	ClientSession() : is_sending(false) {
		
	}

	const SOCKET& GetSock() {
		return socket_wrap.GetSocket();
	}
};