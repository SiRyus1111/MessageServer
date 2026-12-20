#pragma once

#include <memory>
#include <queue>
#include <mutex>
#include <atomic>
#include <condition_variable>

#include "../Network/SocketWrapper.h"
#include "../Contents/ITask.h"
#include "../Packet/Packet.h"
#include "../Network/OVERLAPPEDEx.h"


class ClientSession : std::enable_shared_from_this<ClientSession> {
	SOCKET sock;

	bool is_sending;
	std::queue<std::vector<std::byte>> send_queue;
	std::mutex send_mutex;

	OVERLAPPEDEx recv_overlapped_ex;
	OVERLAPPEDEx send_overlapped_ex;

	std::atomic<bool> closing;

	std::mutex io_lifecycle_mutex;

public:
	ClientSession(const SOCKET& _sock) 
	: is_sending(false), sock(_sock), closing(false), recv_overlapped_ex{}, send_overlapped_ex{} {

	}

	const SOCKET& GetSock() {
		return sock;
	}

	std::shared_ptr<Packet> GeneratePacket(std::vector<std::byte> byte_array) const;
	std::shared_ptr<ITask> HandlePacket(std::shared_ptr<Packet> packet) const;

	bool PostSend(OVERLAPPEDEx& ex);
	bool PostRecv(OVERLAPPEDEx& ex);

	bool TryToClose();
};