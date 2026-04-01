#include<iostream>
#include<thread>
#include<windows.h>
#include<memory>
#include<mutex>
#include<vector>
#include<functional>
#include<queue>
#include<condition_variable>
#include<chrono>
#include<utility>

class ThreadPool {
public:
	//初始把stop设置为false
	ThreadPool(int numThreads) :stop(false) {
		for (int i = 0; i < numThreads; i++) {
			threads.emplace_back([this] {//lambda不知道自己在类中
				while (1) {
					std::unique_lock<std::mutex> lk(mtx);
					cv.wait(lk, [this] {
						return stop || !tasks.empty();
					});

					// 只有在 stop 已设置且任务队列为空时才退出，
					// 否则继续处理队列中的任务。
					if (stop && tasks.empty()) return;
					// 从任务队列中取出一个任务
					std::function<void()> task(std::move(tasks.front()));
					tasks.pop();

					lk.unlock();
					task();
				}
			});
		}
	}

	~ThreadPool() {
		{
			std::unique_lock<std::mutex> lk(mtx);
			stop = true;
		}
		cv.notify_all();

		for (auto& thread : threads) {
			if (thread.joinable()) {
				thread.join();
			}
		}
	}

	// 禁止拷贝构造和赋值
	ThreadPool(const ThreadPool& other) = delete;
	ThreadPool& operator=(const ThreadPool& other) = delete;
	//F是函数类型，Args是若干个参数类型
	template<typename F, typename... Args>
	void enqueue(F&& f, Args&&... args) {//万能引用，保持左值右值特征
		std::function<void()> task = std::bind(std::forward<F>(f), std::forward<Args>(args)...);
		
		{
			std::unique_lock<std::mutex> lk(mtx);
			tasks.emplace(task);
		}

		cv.notify_one();
	}

private:
	std::vector<std::thread> threads;
	std::queue<std::function<void()>> tasks;

	std::mutex mtx;
	std::condition_variable cv;

	bool stop;
};

int main() {
	ThreadPool pool(4);

	for (int i = 0; i < 10; i++) {
		pool.enqueue([i] {
			std::cout << "Task " << i << " is running in thread " << std::this_thread::get_id() << std::endl;
			std::this_thread::sleep_for(std::chrono::seconds(1));
			std::cout << "Task " << i << " is completed in thread " << std::this_thread::get_id() << std::endl;
		});
	}
	return 0;
}