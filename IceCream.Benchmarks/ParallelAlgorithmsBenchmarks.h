#pragma once

#include "ThreadPoolBenchmarks.h"
#include "../IceCream.Core/Concurrency/ParallelAlgorithms.h"

#include <functional>
#include <numeric>
#include <utility>

namespace IceCream::Benchmarks
{
    namespace Detail
    {
        using Core::Concurrency::ParallelFor;
        using Core::Concurrency::ParallelReduce;
        using Core::Concurrency::ParallelForEach;
        using Core::Concurrency::ParallelTransform;

        /// <summary>
        /// Вычислительная нагрузка с несколькими математическими функциями.
        /// Не моделирует конкретный интеграл или построение поверхности.
        /// </summary>
        inline double CalculateHeavy(std::size_t i)
        {
            const double x = static_cast<double>(i) * 0.0001 + 1.0;
            return std::sqrt(x) + std::sin(x) * std::sin(x * 0.5) + 2.0;
        }

        /// <summary>
        /// Выбирает размеры блоков для заданного объёма вычислений.
        /// В обычном режиме полный перебор выполняется при N = 100000.
        /// </summary>
        inline std::vector<std::size_t> GetBlockSizes(std::size_t count, const BenchmarkSettings& settings)
        {
            if (settings.quick)
            {
                return { 1, 1024 };
            }

            if (settings.full || count == 100000)
            {
                return { 1, 64, 256, 1024, 4096, 16384 };
            }

            return { 1024 };
        }

        template<class T>
        double Checksum(const std::vector<T>& values)
        {
            return std::accumulate(values.begin(), values.end(), 0.0);
        }

        /// <summary>
        /// Сравнивает независимые вычисления с обычным циклом for.
        /// </summary>
        template<class T, class F>
        void BenchmarkFor(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings,
            std::size_t count, const std::vector<std::size_t>& blockSizes, std::string_view name, F function)
        {
            std::vector<T> values(count);
            auto prepare = [&]()
                {
                    std::fill(values.begin(), values.end(), T{});
                };
            auto check = [&]()
                {
                    return Checksum(values);
                };

            const auto sequential = Measure(settings, prepare, [&]()
                {
                    for (std::size_t i = 0; i < count; i++)
                    {
                        values[i] = std::invoke(function, i);
                    }
                }, check);

            for (std::size_t blockSize : blockSizes)
            {
                const auto parallel = Measure(settings, prepare, [&]()
                    {
                        ParallelFor(pool, 0, count, [&](std::size_t i)
                            {
                                values[i] = std::invoke(function, i);
                            }, blockSize);
                    }, check);

                WriteResult(csv, name, count, pool.GetThreadCount(), blockSize, sequential, parallel);
            }
        }

        /// <summary>
        /// Сравнивает параллельное суммирование с последовательным.
        /// </summary>
        inline void BenchmarkReduce(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings,
            std::size_t count, const std::vector<std::size_t>& blockSizes)
        {
            double sum = 0.0;
            auto prepare = [&]()
                {
                    sum = 0.0;
                };

            auto check = [&]()
                {
                    return sum;
                };

            const auto sequential = Measure(settings, prepare, [&]()
                {
                    for (std::size_t i = 0; i < count; i++)
                    {
                        sum += CalculateHeavy(i);
                    }
                }, check);

            for (std::size_t blockSize : blockSizes)
            {
                const auto parallel = Measure(settings, prepare, [&]()
                    {
                        sum = ParallelReduce(pool, 0, count, 0.0, CalculateHeavy, std::plus<>{}, blockSize);
                    }, check);

                WriteResult(csv, "ParallelReduce_heavy", count, pool.GetThreadCount(), blockSize, sequential, parallel);
            }
        }

        /// <summary>
        /// Сравнивает обработку массива на месте с обычным циклом.
        /// Исходные данные восстанавливаются перед каждым измерением.
        /// </summary>
        inline void BenchmarkForEach(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings,
            std::size_t count, const std::vector<std::size_t>& blockSizes)
        {
            std::vector<double> source(count);
            std::iota(source.begin(), source.end(), 1.0);
            std::vector<double> values(count);

            auto prepare = [&]()
                {
                    std::copy(source.begin(), source.end(), values.begin());
                };

            auto check = [&]()
                {
                    return Checksum(values);
                };

            auto function = [](double& value)
                {
                    value = value * 0.5 + 1.0;
                };

            const auto sequential = Measure(settings, prepare, [&]()
                {
                    for (auto& value : values)
                    {
                        function(value);
                    }
                }, check);

            for (std::size_t blockSize : blockSizes)
            {
                const auto parallel = Measure(settings, prepare, [&]()
                    {
                        ParallelForEach(pool, values, function, blockSize);
                    }, check);

                WriteResult(csv, "ParallelForEach_memory", count, pool.GetThreadCount(), blockSize, sequential, parallel);
            }
        }

        /// <summary>
        /// Сравнивает преобразование массива с записью в отдельный массив.
        /// </summary>
        inline void BenchmarkTransform(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings,
            std::size_t count, const std::vector<std::size_t>& blockSizes)
        {
            std::vector<double> source(count);
            std::iota(source.begin(), source.end(), 1.0);
            std::vector<double> destination(count);
            auto prepare = [&]()
                {
                    std::fill(destination.begin(), destination.end(), 0.0);
                };
            auto check = [&]()
                {
                    return Checksum(destination);
                };

            auto function = [](double value)
                {
                    return value * 0.5 + 1.0;
                };

            const auto sequential = Measure(settings, prepare, [&]()
                {
                    for (std::size_t i = 0; i < count; i++)
                    {
                        destination[i] = function(source[i]);
                    }
                }, check);

            for (std::size_t blockSize : blockSizes)
            {
                const auto parallel = Measure(settings, prepare, [&]()
                    {
                        ParallelTransform(pool, source, destination, function, blockSize);
                    }, check);

                WriteResult(csv, "ParallelTransform_memory", count, pool.GetThreadCount(), blockSize, sequential, parallel);
            }
        }
    }

    /// <summary>
    /// Запускает бенчмарки параллельных алгоритмов для одного пула.
    /// </summary>
    inline void RunParallelAlgorithmsBenchmarks(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings)
    {
        const std::vector<std::size_t> counts = settings.quick
            ? std::vector<std::size_t>{ 1000, 10000 }
        : std::vector<std::size_t>{ 1000, 10000, 100000, 1000000, 10000000 };

        for (std::size_t count : counts)
        {
            const auto blockSizes = Detail::GetBlockSizes(count, settings);

            Detail::BenchmarkFor<std::uint32_t>(pool, csv, settings, count, blockSizes, "ParallelFor_cheap", Detail::CalculateCheap);
            Detail::BenchmarkFor<double>(pool, csv, settings, count, blockSizes, "ParallelFor_heavy", Detail::CalculateHeavy);
            Detail::BenchmarkReduce(pool, csv, settings, count, blockSizes);
            Detail::BenchmarkForEach(pool, csv, settings, count, blockSizes);
            Detail::BenchmarkTransform(pool, csv, settings, count, blockSizes);
        }
    }
}
