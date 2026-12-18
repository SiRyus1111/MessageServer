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

enum class IO_INFO {
	HEADER_RECV,
	PAYLOAD_RECV,
	PACKET_SEND
};

struct OVERLAPPEDEx { // OVERLAPPED 객체를 초기화하기 힘들어서 상속받지 않고 reinterpret_cast로 그대로 변환.
	OVERLAPPED overlapped;
	IO_INFO io_info; // I/O의 어느 부분을 수행하고 있는지
	WSABUF wsa_buf;
	std::vector<std::byte> buffer;
	std::shared_ptr<ClientSession> owner;
	
	OVERLAPPEDEx() 
	: overlapped{}, io_info(IO_INFO::HEADER_RECV), wsa_buf{}, owner(nullptr) {

	}
};