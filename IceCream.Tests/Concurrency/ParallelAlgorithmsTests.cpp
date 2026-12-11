#include "../pch.h"
#include "CppUnitTest.h"

#include "../../IceCream.Core/Concurrency/ParallelAlgorithms.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace IceCream::Core::Concurrency;

namespace IceCream::Tests
{
    TEST_CLASS(ParallelAlgorithmsTests)
    {
    public:
        TEST_METHOD(ParallelForCalculatesSquares)
        {
            constexpr std::size_t count = 10000;

            ThreadPool pool(8);

            std::vector<int> values(count);

            ParallelFor(pool, 0, count, [&values](std::size_t i)
                {
                    values[i] = static_cast<int>(i * i);
                });

            for (std::size_t i = 0; i < count; i++)
            {
                Assert::AreEqual(static_cast<int>(i * i), values[i]);
            }
        }

        TEST_METHOD(ParallelReduceSum)
        {
            ThreadPool pool(8);

            auto result = ParallelReduce(pool, 1, 100001, 0LL,
                [](std::size_t i)
                {
                    return static_cast<long long>(i);
                });

            Assert::AreEqual(5000050000LL, result);
        }

        TEST_METHOD(ParallelReduceProduct)
        {
            ThreadPool pool(4);

            auto result = ParallelReduce(pool, 1, 11, 1,
                [](std::size_t i)
                {
                    return static_cast<int>(i);
                },
                std::multiplies<>{});

            Assert::AreEqual(3628800, result);
        }

        TEST_METHOD(ParallelReduceInitialValue)
        {
            ThreadPool pool(4);

            auto result = ParallelReduce(pool, 0, 100, 50,
                [](std::size_t i)
                {
                    return 1;
                });

            Assert::AreEqual(150, result);
        }

        TEST_METHOD(ParallelReduceEmptyRange)
        {
            ThreadPool pool(4);

            auto result = ParallelReduce(pool, 0, 0, 42,
                [](std::size_t i)
                {
                    return static_cast<int>(i);
                });

            Assert::AreEqual(42, result);
        }

        TEST_METHOD(ParallelReduceNested)
        {
            ThreadPool pool(4);

            auto result = pool.Submit([&pool]()
                {
                    return ParallelReduce(pool, 0, 100, 0,
                        [](std::size_t i)
                        {
                            return 1;
                        });
                });

            Assert::AreEqual(100, result.get());
        }

        TEST_METHOD(ParallelReduceException)
        {
            ThreadPool pool(4);

            Assert::ExpectException<std::runtime_error>([&pool]()
                {
                    ParallelReduce(pool, 0, 100, 0,
                        [](std::size_t i)
                        {
                            if (i == 42)
                            {
                                throw std::runtime_error("Ошибка вычисления");
                            }

                            return 1;
                        });
                });
        }

        TEST_METHOD(ParallelForEachModifyElements)
        {
            ThreadPool pool(4);

            std::vector<int> values = { 1, 2, 3, 4, 5 };

            ParallelForEach(pool, values, [](int& value)
                {
                    value *= 2;
                });

            for (std::size_t i = 0; i < values.size(); i++)
            {
                Assert::AreEqual(static_cast<int>((i + 1) * 2), values[i]);
            }
        }

        TEST_METHOD(ParallelForEachEmptyContainer)
        {
            ThreadPool pool(4);

            std::vector<int> values;

            ParallelForEach(pool, values, [](int& value)
                {
                    Assert::Fail(L"Функция не должна вызываться");
                });
        }

        TEST_METHOD(ParallelForEachConstContainer)
        {
            ThreadPool pool(4);

            const std::vector<int> values = { 1, 2, 3, 4, 5 };

            std::atomic<int> sum = 0;

            ParallelForEach(pool, values, [&sum](const int& value)
                {
                    sum.fetch_add(value);
                });

            Assert::AreEqual(15, sum.load());
        }

        TEST_METHOD(ParallelTransformSquares)
        {
            ThreadPool pool(4);

            std::vector<int> source = { 1, 2, 3, 4, 5 };
            std::vector<int> destination(source.size());

            ParallelTransform(pool, source, destination, [](int value)
                {
                    return value * value;
                });

            for (std::size_t i = 0; i < source.size(); i++)
            {
                Assert::AreEqual(source[i] * source[i], destination[i]);
            }
        }

        TEST_METHOD(ParallelTransformDifferentTypes)
        {
            ThreadPool pool(4);

            std::vector<int> source = { 1, 2, 3, 4, 5 };
            std::vector<double> destination(source.size());

            ParallelTransform(pool, source, destination, [](int value)
                {
                    return value / 2.0;
                });

            for (std::size_t i = 0; i < source.size(); i++)
            {
                Assert::AreEqual(source[i] / 2.0, destination[i], 1e-10);
            }
        }

        TEST_METHOD(ParallelTransformEmptyContainer)
        {
            ThreadPool pool(4);

            std::vector<int> source;
            std::vector<int> destination;

            ParallelTransform(pool, source, destination, [](int value)
                {
                    throw std::runtime_error("Функция не должна вызываться");

                    return value;
                });

            Assert::IsTrue(destination.empty());
        }

        TEST_METHOD(ParallelTransformInvalidSize)
        {
            ThreadPool pool(4);

            std::vector<int> source = { 1, 2, 3 };
            std::vector<int> destination(2);

            Assert::ExpectException<std::invalid_argument>([&]()
                {
                    ParallelTransform(pool, source, destination, [](int value)
                        {
                            return value * 2;
                        });
                });
        }

        TEST_METHOD(ParallelTransformInPlace)
        {
            ThreadPool pool(4);

            std::vector<int> values = { 1, 2, 3, 4, 5 };

            ParallelTransform(pool, values, values, [](int value)
                {
                    return value * 2;
                });

            for (std::size_t i = 0; i < values.size(); i++)
            {
                Assert::AreEqual(static_cast<int>((i + 1) * 2), values[i]);
            }
        }
        TEST_METHOD(SmallRangeExecutedSequentially)
        {
            ThreadPool pool(4);

            std::vector<int> values(100);

            ParallelFor(pool, 0, values.size(), [&](std::size_t i)
                {
                    values[i] = pool.IsWorkerThread() ? 0 : 1;
                });

            for (int value : values)
            {
                Assert::AreEqual(1, value);
            }
        }

        TEST_METHOD(LargeRangeExecutedByWorkers)
        {
            ThreadPool pool(4);

            std::vector<int> values(10000);

            ParallelFor(pool, 0, values.size(), [&](std::size_t i)
                {
                    values[i] = pool.IsWorkerThread() ? 1 : 0;
                });

            for (int value : values)
            {
                Assert::AreEqual(1, value);
            }
        }

        TEST_METHOD(CustomMinBlockSize)
        {
            ThreadPool pool(4);

            std::vector<int> values(16);

            ParallelFor(pool, 0, values.size(), [&](std::size_t i)
                {
                    values[i] = pool.IsWorkerThread() ? 1 : 0;
                }, 1);

            for (int value : values)
            {
                Assert::AreEqual(1, value);
            }
        }

        TEST_METHOD(ParallelReduceUsesWorkers)
        {
            ThreadPool pool(4);

            auto result = ParallelReduce(pool, 0, 10000, 0,
                [&](std::size_t i)
                {
                    return pool.IsWorkerThread() ? 1 : 0;
                });

            Assert::AreEqual(10000, result);
        }
    };
}