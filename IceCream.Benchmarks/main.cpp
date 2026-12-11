#include "ThreadPoolBenchmarks.h"
#include "ParallelAlgorithmsBenchmarks.h"

#include <cstdlib>
#include <exception>
#include <fstream>
#include <locale>
#include <string_view>
#include <thread>

using namespace IceCream::Benchmarks;

int main(int argc, char* argv[])
{
    try
    {
        BenchmarkSettings settings;

        if (argc > 2)
        {
            throw std::invalid_argument("Допускается только один аргумент: --quick или --full");
        }

        if (argc == 2)
        {
            const std::string_view argument = argv[1];

            if (argument == "--quick")
            {
                settings.quick = true;
                settings.warmupCount = 1;
                settings.sampleCount = 3;
            }
            else if (argument == "--full")
            {
                settings.full = true;
            }
            else
            {
                throw std::invalid_argument("Неизвестный аргумент. Используйте --quick или --full");
            }
        }

        const std::vector<std::size_t> threadCounts = settings.quick
            ? std::vector<std::size_t>{ 1, 2, 4 }
        : std::vector<std::size_t>{ 1, 2, 4, 8, 16 };

        std::ofstream csv("benchmark_results.csv", std::ios::trunc);
        csv.imbue(std::locale::classic());

        if (!csv)
        {
            throw std::runtime_error("Не удалось создать benchmark_results.csv");
        }

        csv.exceptions(std::ios::badbit | std::ios::failbit);
        csv << "benchmark,iterations,threads,min_block_size,sequential_ms,parallel_ms,speedup,efficiency_percent,ns_per_item,checksum\n";

        std::cout << "IceCreamCPP CPU benchmarks\n"
            << "Logical threads: " << std::thread::hardware_concurrency() << '\n'
            << "Warmup: " << settings.warmupCount << '\n'
            << "Samples: " << settings.sampleCount << '\n'
            << "Mode: " << (settings.quick ? "quick" : settings.full ? "full" : "standard") << '\n';

#ifndef NDEBUG
        std::cout << "WARNING: Debug build. Use Release x64 for performance measurements.\n";
#endif

        for (std::size_t threadCount : threadCounts)
        {
            std::cout << "\n=== " << threadCount << " worker threads ===\n";
            ThreadPool pool(threadCount);

            RunThreadPoolBenchmarks(pool, csv, settings);
            RunParallelAlgorithmsBenchmarks(pool, csv, settings);

            csv.flush();
        }

        csv.close();
        std::cout << "\nResults saved to benchmark_results.csv\n";

        return EXIT_SUCCESS;
    }
    catch (const std::exception& exception)
    {
        std::cerr << "Ошибка: " << exception.what() << '\n';
        return EXIT_FAILURE;
    }
}
