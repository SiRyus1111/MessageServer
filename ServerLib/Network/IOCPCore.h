#pragma once

#include <WinSock2.h>
#include <Windows.h>

#include <memory>
#include <vector>
#include <cstddef>
#include <thread>
#include <unordered_map>

#include "../Utility/Types.h"
#include "../Packet/Packet.h"
#include "../Network/OVERLAPPEDEx.h"
#include "../Utility/LineLogger.h"

class ClientSession;

class IOCPCore {
private:
	HANDLE ComPort;
	std::vector<std::thread> threads;
public:
	IOCPCore(const int& thread_num) {
		ComPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, thread_num);
		threads.resize(thread_num);
		for (int i = 0; i < thread_num; i++) {
			threads[i] = std::thread(&IOCPCore::IoThread, this);
		}
	}

	~IOCPCore() {
		// TODO : 스레드 종료 절차 구현하기
	}

	void IoThread();
};

