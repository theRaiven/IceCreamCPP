#pragma once

#include "ThreadPool.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <exception>
#include <functional>
#include <future>
#include <vector>
#include <optional>
#include <utility>

namespace IceCream::Core::Concurrency
{
    inline constexpr std::size_t DefaultMinBlockSize = 1024;

    namespace Detail
    {
        /// <summary>
        /// Определяет оптимальное по заданному минимальному
        /// размеру количество вычислительных блоков.
        /// </summary>
        inline std::size_t GetBlockCount(const ThreadPool& pool, std::size_t count, std::size_t minBlockSize) noexcept
        {
            if (count == 0)
            {
                return 0;
            }

            minBlockSize = std::max(std::size_t{ 1 }, minBlockSize);

            return std::min(pool.GetThreadCount(), std::max(std::size_t{ 1 }, count / minBlockSize));
        }
    }
    /// <summary>
    /// Выполняет итерации цикла параллельно,
    /// распределяя их между рабочими потоками пула.
    /// </summary>
    template<class F>
    void ParallelFor(ThreadPool& pool, std::size_t begin, std::size_t end, F&& function, std::size_t minBlockSize = DefaultMinBlockSize)
    {
        if (begin >= end)
        {
            return;
        }
        const std::size_t count = end - begin;

        const std::size_t blockCount = Detail::GetBlockCount(pool, count, minBlockSize);

        if (blockCount == 1 || pool.IsWorkerThread())
        {
			for (std::size_t i = begin; i < end; i++)
			{
				std::invoke(function, i);
			}
            return;
        }

		const std::size_t blockSize = count / blockCount; // размер блока, который будет обрабатываться каждым потоком
		const std::size_t remainder = count % blockCount; // количество итераций, которые не делятся на блоки, и будут распределены по первым потокам

		std::vector<std::future<void>> results; // каждый поток будет возвращать future, чтобы мы могли дождаться завершения всех задач
		results.reserve(blockCount);            // зарезервировали место для будущих результатов

		std::exception_ptr error = nullptr;
		std::size_t blockBegin = begin;

        try
        {
            for (std::size_t block = 0; block < blockCount; block++)
            {
				const std::size_t blockEnd = blockBegin + blockSize + (block < remainder ? 1 : 0);

                results.emplace_back(pool.Submit([blockBegin, blockEnd, &function]()
                {
                    for (std::size_t i = blockBegin; i < blockEnd; i++)
                    {
                        std::invoke(function, i);
                    }
                }));

                blockBegin = blockEnd;
            }
        }
        catch (...)
        {
            error = std::current_exception();
        }

        for (auto& result : results) // проверка результатов каждого потока на исключения
        {
            try
            {
                result.get();
            }
            catch (...)
            {
                if (!error)
                {
                    error = std::current_exception();
                }
            }
        }

        if (error)
        {
            std::rethrow_exception(error);
        }
    }

    /// <summary>
    /// Параллельно вычисляет частичные результаты и объединяет их в один итоговый результат.
    /// </summary>
    /// <typeparam name="T">Тип результата</typeparam>
    /// <typeparam name="F">Тип вычислительной функции</typeparam>
    /// <typeparam name="R">Тип операции объединения результатов</typeparam>
    /// <param name="pool">Пул потоков</param>
    /// <param name="begin">Начало диапазона</param>
    /// <param name="end">Конец диапазона, не включительно</param>
    /// <param name="initial">Начальное значение</param>
    /// <param name="transform">Вычислительная функция</param>
    /// <param name="reduce">Операция объединения результатов</param>
    /// <returns>Итоговый результат вычислений</returns>
    template<class T, class F, class R = std::plus<>>
    T ParallelReduce(ThreadPool& pool, std::size_t begin, std::size_t end, T initial, F transform, R reduce = {}, std::size_t minBlockSize = DefaultMinBlockSize)
    {
        if (begin >= end)
        {
            return initial;
        }

        const std::size_t count = end - begin;
        const std::size_t blockCount = Detail::GetBlockCount(pool, count, minBlockSize);

        // Последовательное выполнение
		if (blockCount == 1 || pool.IsWorkerThread())
		{
			for (std::size_t i = begin; i < end; i++)
			{
                initial = std::invoke(reduce, std::move(initial), T(std::invoke(transform, i)));
			}
            return initial;
		}

        const std::size_t blockSize = count / blockCount;
        const std::size_t remainder = count % blockCount;

        // Хранилище частичных результатов
        std::vector<std::optional<T>> partialResults(blockCount);

        ParallelFor(pool, 0, blockCount, [&](std::size_t block)
            {
				const std::size_t blockBegin = begin + block * blockSize + std::min(block, remainder); // Начало блока с учетом остатка
				const std::size_t blockEnd = blockBegin + blockSize + (block < remainder ? 1 : 0);     // Конец блока с учетом остатка

                T localResult(std::invoke(transform, blockBegin));

                for (std::size_t i = blockBegin + 1; i < blockEnd; i++)
                {
                    localResult = std::invoke(reduce, std::move(localResult), T(std::invoke(transform, i)));
                }

                partialResults[block].emplace(std::move(localResult));
            }, 1);

        // Объединение частичных результатов
        for (auto& partialResult : partialResults)
        {
            initial = std::invoke(reduce, std::move(initial), std::move(partialResult.value()));
        }

        return initial;
    }

    /// <summary>
    /// Параллельно выполняет функцию для каждого элемента контейнера.
    /// </summary>
    /// <typeparam name="Container">Тип контейнера</typeparam>
    /// <typeparam name="F">Тип выполняемой функции</typeparam>
    /// <param name="pool">Пул потоков</param>
    /// <param name="container">Обрабатываемый контейнер</param>
    /// <param name="function">Выполняемая функция</param>
    template<class Container, class F>
    void ParallelForEach(ThreadPool& pool, Container& container, F&& function, std::size_t minBlockSize = DefaultMinBlockSize)
    {
        ParallelFor(pool, 0, container.size(), [&](std::size_t i)
            {
                std::invoke(function, container[i]);
            }, minBlockSize);
    }

    /// <summary>
    /// Параллельно преобразует элементы исходного контейнера
    /// и записывает результаты в результирующий контейнер.
    /// </summary>
    /// <typeparam name="Source">Тип исходного контейнера</typeparam>
    /// <typeparam name="Destination">Тип результирующего контейнера</typeparam>
    /// <typeparam name="F">Тип функции преобразования</typeparam>
    /// <param name="pool">Пул потоков</param>
    /// <param name="source">Исходный контейнер</param>
    /// <param name="destination">Результирующий контейнер</param>
    /// <param name="function">Функция преобразования</param>
    template<class Source, class Destination, class F>
    void ParallelTransform(ThreadPool& pool, const Source& source, Destination& destination, F&& function,  std::size_t minBlockSize = DefaultMinBlockSize)
    {
        if (destination.size() < source.size())
        {
            throw std::invalid_argument("Размер результирующего контейнера недостаточен");
        }

        ParallelFor(pool, 0, source.size(), [&](std::size_t i)
            {
                destination[i] = std::invoke(function, source[i]);
            }, minBlockSize);
    }
}