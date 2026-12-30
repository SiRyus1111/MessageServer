#pragma once

#include <memory>
#include <queue>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <cstddef>

#include "../Network/SocketWrapper.h"
#include "../Contents/ITask.h"
#include "../Packet/Packet.h"
#include "../Network/OVERLAPPEDEx.h"
#include "../Utility/LineLogger.h"
#include "../Utility/Stream.h"

class Manager;

class ClientSession : public std::enable_shared_from_this<ClientSession> {
	SOCKET sock;

	std::weak_ptr<Manager> manager_wp;

	bool is_sending;
	std::queue<std::vector<std::byte>> send_queue;
	std::mutex send_mutex;

	OVERLAPPEDEx recv_overlapped_ex;
	OVERLAPPEDEx send_overlapped_ex;

	std::atomic<bool> closing;

	SessionID id;

	std::mutex io_lifecycle_mutex;

	// 락 잡는 순서 : send_mutex -> io_lifecycle_mutex

public:
	ClientSession(const SOCKET& _sock, SessionID _id) 
	: id(_id), is_sending(false), sock(_sock), closing(false), recv_overlapped_ex{}, send_overlapped_ex{} {

	}

	const SOCKET& GetSock() {
		return sock;
	}
	
	bool SendPacket(std::shared_ptr<Packet> packet); // ThreadPool 전용
	bool TryGetNextSendPacket(std::vector<std::byte>& buffer);

	// 첫 PostRecv()에 필요함
	OVERLAPPEDEx& GetOriginalRecvOverlappedEx() {
		return recv_overlapped_ex;
	}

	std::shared_ptr<Packet> GeneratePacket(std::vector<std::byte>& byte_array) const;
	std::shared_ptr<ITask> HandlePacket(std::shared_ptr<Packet> packet) const;
	bool PostSend(OVERLAPPEDEx& ex); // IoThread 전용
	bool PostRecv(OVERLAPPEDEx& ex); // IoThread 전용

	bool TryToClose();

	void RegisterToManager(std::shared_ptr<Manager> manager_sp);

	// Getter 함수들
	SessionID GetID() const {
		return id;
	}
};