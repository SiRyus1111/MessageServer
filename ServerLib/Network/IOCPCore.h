#pragma once

#include <WinSock2.h>
#include <Windows.h>

#include <memory>
#include <vector>
#include <cstddef>

#include "../Session/ClientSession.h"
#include "../Utility/Types.h"

class IOCPCore {
private:
	HANDLE ComPort;
public:
	IOCPCore(int thread_num) {
		ComPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, thread_num);
		// TODO : 스레드 생성하는 코드 짜기
	}

	void IoThread();
};

struct OVERLAPPEDEx : public OVERLAPPED {
	uint32_t SR_check;
	WSABUF wsa_buf;
	std::vector<std::byte> buf;
	size_t done = 0; // 누적 송수신량
	std::shared_ptr<ClientSession> owner;
	
	OVERLAPPEDEx() : OVERLAPPED{} {

	}
};