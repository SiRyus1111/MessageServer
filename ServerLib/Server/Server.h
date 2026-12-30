#pragma once

#include <iostream>
#include <winsock2.h>
#include <windows.h>
#include <memory>
#include <thread>

#include "../Packet/Packet.h"
#include "../Utility/LineLogger.h"
#include "../Network/IOCPCore.h"

class Server {
private:

public:
	Server() {
	
	}
	~Server() {

	}

	void CloseServer(SOCKET server_sock);

	void ServerRun();
};