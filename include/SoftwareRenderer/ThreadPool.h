#pragma once

#include <array>
#include <queue>

#include <functional>

#include <thread>
#include <mutex>
#include <condition_variable>

namespace sr {

	template<size_t count>
	class ThreadPool {
	private:
		std::array<std::thread, count> threads;
		std::queue<std::function<void()>> jobs;

		mutable std::mutex queueLock;
		std::condition_variable resumeCondition;
		std::condition_variable idleCondition;

		size_t activeWorkers = 0;
		bool terminated = false;
		bool active = true;

		void ThreadProc();

	public:

		ThreadPool();
		~ThreadPool();

		ThreadPool(const ThreadPool& pool) = delete;

		ThreadPool& operator=(const ThreadPool& pool) = delete;

		void addJob(const std::function<void()>& job);

		void activate();
		void deactivate();

		bool isBusy() const;
		void waitIdle();

	};


	template<size_t count>
	void ThreadPool<count>::ThreadProc() {
		while (true) {
			std::function<void()> job;
			{
				std::unique_lock<std::mutex> lock(this->queueLock);
				this->resumeCondition.wait(lock, [this] {
					return (!this->jobs.empty() && this->active) || this->terminated;
				});

				if (this->terminated) {
					return;
				}

				++this->activeWorkers;
				job = std::move(this->jobs.front());
				this->jobs.pop();
			}
			job();
			{
				std::unique_lock<std::mutex> lock(this->queueLock);
				--this->activeWorkers;
				if (this->activeWorkers == 0 && this->jobs.empty()) {
					this->idleCondition.notify_all();
				}
			}
		}
	}

	template<size_t count>
	ThreadPool<count>::ThreadPool() {
		for (size_t i = 0; i < count; ++i) this->threads[i] = std::thread(&ThreadPool<count>::ThreadProc, this);
	}

	template<size_t count>
	ThreadPool<count>::~ThreadPool() {
		{
			std::unique_lock<std::mutex> lock(this->queueLock);
			this->terminated = true;
		}
		this->resumeCondition.notify_all();
		for (auto& t : this->threads) t.join();
	}

	template<size_t count>
	void ThreadPool<count>::addJob(const std::function<void()>& job) {
		{
			std::unique_lock<std::mutex> lock(this->queueLock);
			this->jobs.push(job);
		}
		this->resumeCondition.notify_one();
	}

	template<size_t count>
	void ThreadPool<count>::activate() {
		{
			std::unique_lock<std::mutex> lock(this->queueLock);
			this->active = true;
		}
		this->resumeCondition.notify_all();
	}

	template<size_t count>
	void ThreadPool<count>::deactivate() {
		std::unique_lock<std::mutex> lock(this->queueLock);
		this->active = false;
	}

	template<size_t count>
	bool ThreadPool<count>::isBusy() const {
		std::unique_lock<std::mutex> lock(this->queueLock);
		return !this->jobs.empty() || this->activeWorkers > 0;
	}

	template<size_t count>
	void ThreadPool<count>::waitIdle() {
		std::unique_lock<std::mutex> lock(this->queueLock);
		this->idleCondition.wait(lock, [this] {
			return this->jobs.empty() && this->activeWorkers == 0;
		});
	}

}
