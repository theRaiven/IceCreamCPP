#include "ThreadPool.h"

#include <utility>

using namespace std;

namespace IceCream::Core::Concurrency
{
	ThreadPool::ThreadPool(size_t threadCount)
	{
		// если hardware_concurrency не определил количество и выдал 0, либо пользователь передал 0, то делает хотя бы 1 поток
		if (threadCount == 0)
		{
			threadCount = 1;
		}

		workers.reserve(threadCount);

		for (size_t i = 0; i < threadCount; i++)
		{
			workers.emplace_back([this](stop_token stopToken) // не очевидно, но тут emplace_back создает std::jthread непосредственно внутри вектора, передавая лямбда функцию в его конструктор
			{
				WorkerLoop(stopToken); // запуск цикла рабочего потока
			});
			// "да-да я знаю, знаю, что это звучит дико" - c. Эго, Стражи галактики 
			// но тут все просто, представь, что заполняет обычный вектор,
			// только вместо чисел и строк кидаем туда поток.
			// при обращении к workers[i] мы получаем ссылку на поток, который был создан в векторе, и можем с ним работать.
		}
	}

	ThreadPool::~ThreadPool()
	{
		{
			scoped_lock lock(mutex);
			stopping = true;
		}

		condition.notify_all(); // уведомляем все потоки, что пора завершаться

		for (jthread& worker : workers)
		{
			if (worker.joinable())
			{
				worker.join(); // ждем завершения потока
			}
		}
	}

	void ThreadPool::WorkerLoop(std::stop_token stopToken)
	{
		currentPool = this; 
		while (true)
		{
			function<void()> task;

			{ // для жизни lock
				unique_lock lock(mutex);

				condition.wait(lock, stopToken, [this]() // лямбда функция, которая проверяет, нужно ли продолжать ждать
				{
					return stopping || !tasks.empty();
				});

				if (tasks.empty())
				{
					return;
				}

				task = move(tasks.front());
				tasks.pop();
			}

			task();
		}
	}

	size_t ThreadPool::GetThreadCount() const noexcept
	{
		return workers.size();
	}
	bool ThreadPool::IsWorkerThread() const noexcept
	{
		return currentPool == this;
	}
}
