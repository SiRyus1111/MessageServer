#pragma once

#include <memory>
#include <unordered_map>
#include <mutex>

#include "../Utility/Types.h"
#include "../Utility/LineLogger.h"

class ClientSession;

class Manager {
private:
	std::unordered_map<SessionID, std::shared_ptr<ClientSession>> clients;
	std::mutex clients_mutex;
public:
	Manager() {

	}
	~Manager() {

	}

	bool RegisterClient(std::shared_ptr<ClientSession> client_session, SessionID id);
	bool RemoveClient(SessionID id);


};