#include "ITask.h"

#include "../Session/ClientSession.h"

CloseClientTask::CloseClientTask(std::shared_ptr<ClientSession> _client) {
    client = _client;
}

void CloseClientTask::Execute() {
    if (auto client_sptr = client.lock()) {
        client_sptr->TryToClose();
    }
    
    return;
}