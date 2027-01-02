#pragma once

// 이 헤더에서는 ITask만 둠.
// ITask를 상속받는 다른 Task 클래스들은 .cpp파일에 둠.

#include <memory>

class ITask {
protected:

public:
	virtual void Execute() = 0;
	virtual ~ITask() = 0;
};

class ClientSession;

class CloseClientTask : public ITask {
private:
    std::weak_ptr<ClientSession> client;
public:
	CloseClientTask(std::shared_ptr<ClientSession> _client);
    void Execute() override;
};