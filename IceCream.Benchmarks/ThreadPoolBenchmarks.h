#pragma once

#include "../IceCream.Core/Concurrency/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <future>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace IceCream::Benchmarks
{
    using Core::Concurrency::ThreadPool;

    struct BenchmarkSettings
    {
        std::size_t warmupCount = 3;
        std::size_t sampleCount = 10;
        bool quick = false;
        bool full = false;
    };

    namespace Detail
    {
        struct Measurement
        {
            double milliseconds;
            double checksum;
        };

        /// <summary>
        /// Измеряет медианное время выполнения. Подготовка данных и проверка
        /// контрольной суммы выполняются за пределами измеряемого интервала.
        /// </summary>
        template<class Prepare, class Work, class Check>
        Measurement Measure(const BenchmarkSettings& settings, Prepare&& prepare, Work&& work, Check&& check)
        {
            std::vector<double> samples;
            samples.reserve(settings.sampleCount);
            double checksum = 0.0;

            for (std::size_t i = 0; i < settings.warmupCount + settings.sampleCount; i++)
            {
                prepare();
                const auto start = std::chrono::steady_clock::now();
                work();
                const auto end = std::chrono::steady_clock::now();
                const double current = static_cast<double>(check());

                if (!std::isfinite(current) || (i != 0 && std::abs(current - checksum) > 1e-10 * std::max(1.0, std::abs(checksum))))
                {
                    throw std::runtime_error("Контрольная сумма изменилась между запусками");
                }

                checksum = current;

                if (i >= settings.warmupCount)
                {
                    samples.push_back(std::chrono::duration<double, std::milli>(end - start).count());
                }
            }

            std::sort(samples.begin(), samples.end());
            const std::size_t middle = samples.size() / 2;
            const double median = samples.size() % 2 == 0 ? (samples[middle - 1] + samples[middle]) / 2.0 : samples[middle];

            return { median, checksum };
        }

        /// <summary>
        /// Простая целочисленная операция с ограниченным диапазоном результата.
        /// </summary>
        inline std::uint32_t CalculateCheap(std::uint32_t value) noexcept
        {
            return ((value * 1664525u + 1013904223u) ^ (value >> 7)) & 65535u;
        }

        /// <summary>
        /// Записывает сравнение с последовательным эталоном в CSV и консоль.
        /// </summary>
        inline void WriteResult(std::ostream& csv, std::string_view name, std::size_t count, std::size_t threads,
            std::size_t minBlockSize, const Measurement& sequential, const Measurement& parallel)
        {
            if (std::abs(sequential.checksum - parallel.checksum) > 1e-10 * std::max(1.0, std::abs(sequential.checksum)))
            {
                throw std::runtime_error("Результат параллельного вычисления отличается от последовательного");
            }

            const double speedup = parallel.milliseconds > 0.0 ? sequential.milliseconds / parallel.milliseconds : 0.0;
            const double efficiency = 100.0 * speedup / static_cast<double>(threads);
            const double nsPerItem = parallel.milliseconds * 1e6 / static_cast<double>(count);

            csv << name << ',' << count << ',' << threads << ',' << minBlockSize << ','
                << std::setprecision(17) << sequential.milliseconds << ',' << parallel.milliseconds << ','
                << speedup << ',' << efficiency << ',' << nsPerItem << ',' << parallel.checksum << '\n';

            std::cout << name << " | N=" << count << " | T=" << threads << " | B=" << minBlockSize
                << " | " << std::fixed << std::setprecision(3) << parallel.milliseconds << " ms"
                << " | S=" << std::setprecision(2) << speedup << "x\n";
        }
    }

    /// <summary>
    /// Измеряет полную стоимость отправки и завершения серии небольших задач.
    /// Создание и уничтожение пула не включаются в измерение.
    /// </summary>
    inline void RunThreadPoolBenchmarks(ThreadPool& pool, std::ostream& csv, const BenchmarkSettings& settings)
    {
        const std::vector<std::size_t> counts = settings.quick
            ? std::vector<std::size_t>{ 1000, 10000 }
        : std::vector<std::size_t>{ 1000, 10000, 100000 };

        for (std::size_t count : counts)
        {
            std::vector<std::future<std::uint32_t>> results;
            results.reserve(count);
            std::uint64_t sum = 0;

            auto prepare = [&]()
                {
                    results.clear();
                    sum = 0;
                };

            auto check = [&]()
                {
                    return sum;
                };

            const auto sequential = Detail::Measure(settings, prepare, [&]()
                {
                    for (std::size_t i = 0; i < count; i++)
                    {
                        sum += Detail::CalculateCheap(static_cast<std::uint32_t>(i));
                    }
                }, check);

            const auto parallel = Detail::Measure(settings, prepare, [&]()
                {
                    for (std::size_t i = 0; i < count; i++)
                    {
                        results.emplace_back(pool.Submit(Detail::CalculateCheap, static_cast<std::uint32_t>(i)));
                    }

                    for (auto& result : results)
                    {
                        sum += result.get();
                    }
                }, check);

            // Для Submit размер блока не применяется, поэтому в CSV записывается 0.
            Detail::WriteResult(csv, "Submit", count, pool.GetThreadCount(), 0, sequential, parallel);
        }
    }
}
