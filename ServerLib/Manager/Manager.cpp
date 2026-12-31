#include "Manager.h"

#include "../Session/ClientSession.h"

bool Manager::RegisterClient(std::shared_ptr<ClientSession> client_session, SessionID id) {
	std::lock_guard<std::mutex> lock(clients_mutex);

	if (clients.find(id) == clients.end()) {
		return false;
	}

	clients[id] = client_session;

	return true;
}

bool Manager::RemoveClient(SessionID id) {
	std::lock_guard<std::mutex> lock(clients_mutex);

	if (clients.find(id) == clients.end()) {
		return false;
	}

	clients.erase(id);

	return true;
}