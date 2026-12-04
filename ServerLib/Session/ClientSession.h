#pragma once

#include <memory>
#include <queue>
#include <mutex>

#include "../Network/SocketWrapper.h"
#include "../Contents/ITask.h"

struct OVERLAPPEDEx;
class ClientSession {
	SocketWrapper socket_wrap;

	bool is_sending;
	std::queue<std::vector<std::byte>> send_queue;
	std::mutex send_mutex;

	OVERLAPPEDEx recv_overlapped_ex;
	OVERLAPPEDEx send_overlapped_ex;
public:
	ClientSession(const SOCKET& sock) 
	: is_sending(false), socket_wrap(sock) {

	}

	const SOCKET& GetSock() {
		return socket_wrap.GetSocket();
	}

	std::shared_ptr<Packet> GeneratePacket(std::vector<std::byte> byte_array) const;
	std::shared_ptr<ITask> HandlePacket(std::shared_ptr<Packet> packet) const;
};