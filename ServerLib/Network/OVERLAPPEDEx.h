#pragma once

#include <Winsock2.h>
#include <Windows.h>
#include <vector>
#include <memory>

class ClientSession;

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