#include "ThreadPool.h"

void ThreadPool::WorkerThread() {

	std::shared_ptr<ITask> task;
	while (true) {
		{
			std::unique_lock<std::mutex> lock(mtx);
			while (tasks.empty() && !closing) { // predicate 일부러 안씀, 이게 편함
				cv.wait(lock);
			}

			if (closing == true) {
				break;
			}

			task = tasks.front();
			tasks.pop();
		}

		task->Execute();
	}

	return;
}

void ThreadPool::PushTask(std::shared_ptr<ITask> task) {

	{
		std::lock_guard<std::mutex> lock(mtx);
		if (closing == true) {
			return;
		}
		tasks.push(task);
	}
	cv.notify_one();

	return;
}

ThreadPool::~ThreadPool() {
	{
		std::lock_guard<std::mutex> lock(mtx);
		closing = true;
	}
	cv.notify_all();

	for (auto& thread : threads) {
		if (thread.joinable()) {
			thread.join();
		}
	}

	return;
}