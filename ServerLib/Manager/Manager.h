#pragma once

#include <memory>
#include <unordered_map>

#include "../Utility/Types.h"

class ClientSession;

class Manager {
private:
	std::unordered_map<SessionID, std::shared_ptr<ClientSession>> clients;
public:
	Manager() {

	}
	~Manager() {

	}

	bool RegisterClient(std::shared_ptr<ClientSession> client_session, SessionID id);
	bool RemoveClient(SessionID id);


};