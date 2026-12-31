#pragma once

#include <WinSock2.h>
#include <Windows.h>

#include <memory>
#include <vector>
#include <cstddef>
#include <thread>
#include <atomic>
#include <stdexcept>

#include "../Utility/Types.h"
#include "../Packet/Packet.h"
#include "../Network/OVERLAPPEDEx.h"
#include "../Utility/LineLogger.h"

class ClientSession;

class IOCPCore {
private:
	HANDLE ComPort;
	std::vector<std::thread> threads;
	std::atomic<bool> closing;
public:
	IOCPCore(const size_t& thread_num) : closing(false) {
		ComPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, thread_num); // 이거 thread_num으로 해야할까? 싶다..
		if (ComPort == NULL) {
			int err = GetLastError();
			LineLogger::GetInstance().WriteLog("[IOCP Error] IOCP Object construct Failed. ErrorCode : ", err);
			throw std::runtime_error("IOCP Object construct Failed. IOCPCore.");
		}

		threads.resize(thread_num);
		for (int i = 0; i < thread_num; i++) {
			threads[i] = std::thread(&IOCPCore::IoThread, this);
		}
	}

	bool RegisterSocket(SOCKET sock) {
		HANDLE res = CreateIoCompletionPort(reinterpret_cast<HANDLE>(sock), ComPort, 0, 0);
		if (res == NULL) {
			int err = GetLastError();
			LineLogger::GetInstance().WriteLog("[IOCP Error] RegisterSocket() Failed. HANDLE : ", sock);
			return false;
		}
		return true;
	}

	~IOCPCore() {
		closing.store(true);

		// TODO : 여기에 모든 스레드들을 종료시키는 트리거를 놓아야 함..
		for (int i = 0; i < threads.size(); i++) {
			PostQueuedCompletionStatus(ComPort, 0, 0, nullptr);
		}

		for (std::thread& thread : threads) {
			if (thread.joinable()) {
				thread.join();
			}
		}
	}

	void IoThread();
};

