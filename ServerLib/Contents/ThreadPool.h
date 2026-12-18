#pragma once

#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <memory>

#include "ITask.h"

class ThreadPool {
private:
	std::vector<std::thread> threads;
	std::queue<std::shared_ptr<ITask>> tasks;
	bool closing;
	std::mutex mtx;
	std::condition_variable cv;
public:
	ThreadPool(int initial_thread_num) : closing(false) {
		threads.resize(initial_thread_num);
		for (int i = 0; i < initial_thread_num; i++) {
			threads[i] = std::thread(&ThreadPool::WorkerThread, this);
		}
	}
	~ThreadPool() {

	}

	void CloseThreadPool();

	void WorkerThread();
	void PushTask(std::shared_ptr<ITask> task);
};