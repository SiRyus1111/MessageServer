#pragma once

// 이 헤더에서는 ITask만 둠.
// ITask를 상속받는 다른 Task 클래스들은 .cpp파일에 둠.

class ITask {
protected:

public:
	virtual void Execute() = 0;
	virtual ~ITask() = 0;
};