#pragma once

#include <thread>
#include <vector>
#include <cstddef>
#include <queue>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <stop_token>
#include <future>
#include <memory>
#include <type_traits>
#include <stdexcept>
#include <utility>

namespace IceCream::Core::Concurrency
{
	/// <summary>
	/// Пул потоков, который управляет количеством потоков и их выполнением.
	/// </summary>
	class ThreadPool
	{
	private:
		std::queue<std::function<void()>> tasks; // Очередь задач
		std::mutex mutex;                        // Мьютекс для синхронизации доступа к очереди задач (простыми словами, защитить от попытки 2 потоков одновременно взять задачу из очереди) 
		std::condition_variable_any condition;   // ожидание задач
		bool stopping = false;                   // флаг остановки пула потоков

		std::vector<std::jthread> workers;       // Вектор потоков

		inline static thread_local ThreadPool* currentPool = nullptr; // указатель на текущий пул потоков, в котором выполняется задача. у каждого потока своя локальная копия указателя этого 

		/// <summary>
		/// Функция, которая выполняется в каждом потоке пула. 
		/// Она извлекает задачи из очереди и выполняет их до тех пор,
		/// пока не будет установлен флаг остановки.
		/// </summary>
		/// <param name="stopToken"> Токен остановки </param>
		void WorkerLoop(std::stop_token stopToken);
	public:
		/// <summary>
		/// Создает пул потоков с указанным количеством потоков.
		/// </summary>
		/// <param name="threadCount"> Количество потоков в пуле </param>
		explicit ThreadPool(std::size_t threadCount = std::thread::hardware_concurrency());
		~ThreadPool();

		ThreadPool(const ThreadPool&) = delete;
		ThreadPool& operator=(const ThreadPool&) = delete;

		ThreadPool(ThreadPool&&) = delete;
		ThreadPool& operator=(ThreadPool&&) = delete;

		/// <summary>
		/// Добавляет задачу в пул потоков и возвращает future, который будет содержать результат выполнения задачи.
		/// </summary>
		/// <typeparam name="F"> Тип функции </typeparam>
		/// <param name="function"> Функция, которую нужно выполнить </param>
		/// <returns> Future, который будет содержать результат выполнения задачи </returns>
		template<class F, class... Args> // Функция(аргумент1, ..., аргументN)
		auto Submit(F&& function, Args&&... args) -> std::future<std::invoke_result_t<std::decay_t<F>&, std::decay_t<Args>... >>  // такой синтаксис не обязателен конкретно тут, просто выглядит легче для чтения, чем template<class F> std::future<std::invoke_result_t<std::decay_t<F>>> Submit(F&& function)
		{
			using ResultType = std::invoke_result_t<std::decay_t<F>&, std::decay_t<Args>...>;

			// forward для безусловной передачи rvalue и lvalue ссылок, чтобы не потерять их типы при передаче в лямбду
			auto boundFunction = [callable = std::forward<F>(function),
							   ...argument = std::forward<Args>(args)]() mutable -> ResultType
			{
				return std::invoke(callable, std::move(argument)...); // вызываем функцию с переданными аргументами
			};

			auto task = std::make_shared<std::packaged_task<ResultType()>>
			(
				std::move(boundFunction) // передаем функцию в конструктор packaged_task
			);

			std::future< ResultType> result = task->get_future(); // получаем future, который будет содержать результат выполнения задачи

			bool executeInline = IsWorkerThread(); // проверяем, принадлежит ли текущий поток данному пулу

			{
				std::scoped_lock lock(mutex);
				if (stopping)
				{
					throw std::runtime_error("Пул потоков заверзает работу");
				}

				if (!executeInline)
				{
					tasks.emplace([task]()
					{
						(*task)(); // закидываем задачу в очередь
					});
				}
			}
			
			// Вложенную задачу выполняем непосредственно в текущем потоке
			if (executeInline)
			{
				(*task)();
			}
			else
			{
				condition.notify_one();
			}

			return result;
		}

		/// <summary>
		/// Возвращает количество рабочих потоков в пуле.
		/// </summary>
		std::size_t GetThreadCount() const noexcept;

		/// <summary>
		/// Проверяет, принадлежит ли текущий поток данному пулу.
		/// </summary>
		bool IsWorkerThread() const noexcept;
	};
}