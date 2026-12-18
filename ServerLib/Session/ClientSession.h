#pragma once

#include <memory>
#include <queue>
#include <mutex>
#include <atomic>
#include <condition_variable>

#include "../Network/SocketWrapper.h"
#include "../Contents/ITask.h"
#include "../Packet/Packet.h"

struct OVERLAPPEDEx;

struct POST_IO_RESULT {
	int io_res;
	bool io_finish_res;

	POST_IO_RESULT() : io_res(0), io_finish_res(false) {

	}
};
class ClientSession {
	SOCKET sock;

	bool is_sending;
	std::queue<std::vector<std::byte>> send_queue;
	std::mutex send_mutex;

	OVERLAPPEDEx* recv_overlapped_ex;
	OVERLAPPEDEx* send_overlapped_ex;

	size_t io_pending_num;

	std::atomic<bool> closing;

	std::mutex io_lifecycle_mutex;
	std::condition_variable io_lifecycle_cv;
public:
	ClientSession(const SOCKET& _sock) 
	: is_sending(false), sock(_sock), io_pending_num(0) {
		recv_overlapped_ex = new OVERLAPPEDEx;
		send_overlapped_ex = new OVERLAPPEDEx;
	}

	const SOCKET& GetSock() {
		return sock;
	}

	std::shared_ptr<Packet> GeneratePacket(std::vector<std::byte> byte_array) const;
	std::shared_ptr<ITask> HandlePacket(std::shared_ptr<Packet> packet) const;

	bool FinishIoIfClosing();
	POST_IO_RESULT PostSend(OVERLAPPEDEx*& ex);
	POST_IO_RESULT PostRecv(OVERLAPPEDEx*& ex);

	bool TryToClose();
};

