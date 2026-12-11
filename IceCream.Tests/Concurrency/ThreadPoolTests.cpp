#include "../pch.h"
#include "../../IceCream.Core/Concurrency/ThreadPool.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace IceCream::Core::Concurrency;

namespace IceCream::Tests::Concurrency
{
    TEST_CLASS(ThreadPoolTests)
    {
    public:
        TEST_METHOD(ThreadCount)
        {
            ThreadPool pool(4);
            Assert::IsTrue(pool.GetThreadCount() == 4);
        }

        TEST_METHOD(ZeroThreadCount)
        {
            ThreadPool pool(0);
            Assert::IsTrue(pool.GetThreadCount() == 1);
        }

        TEST_METHOD(ReturnValue)
        {
            ThreadPool pool(2);
            auto result = pool.Submit([]()
                {
                    return 42;
                });

            Assert::AreEqual(42, result.get());
        }

        TEST_METHOD(VariadicArguments)
        {
            ThreadPool pool(2);
            auto result = pool.Submit([](int a, int b, double c)
                {
                    return a + b * c;
                }, 10, 4, 2.5);

            Assert::AreEqual(20.0, result.get(), 1e-12);
        }

        TEST_METHOD(VoidTask)
        {
            int value = 0;
            ThreadPool pool(2);
            auto result = pool.Submit([&value]()
                {
                    value = 42;
                });

            result.get();
            Assert::AreEqual(42, value);
        }

        TEST_METHOD(ReferenceArgument)
        {
            int value = 10;
            ThreadPool pool(2);
            auto result = pool.Submit([](int& number)
                {
                    number += 5;
                }, std::ref(value));

            result.get();
            Assert::AreEqual(15, value);
        }

        TEST_METHOD(MoveOnlyArgument)
        {
            ThreadPool pool(2);
            auto value = std::make_unique<int>(21);
            auto result = pool.Submit([](std::unique_ptr<int> number)
                {
                    return *number * 2;
                }, std::move(value));

            Assert::IsTrue(value == nullptr);
            Assert::AreEqual(42, result.get());
        }

        TEST_METHOD(ExceptionPropagation)
        {
            ThreadPool pool(2);
            auto result = pool.Submit([]() -> int
                {
                    throw std::runtime_error("Ошибка вычисления");
                });

            Assert::ExpectException<std::runtime_error>([&result]()
                {
                    result.get();
                });

            auto next = pool.Submit([]()
                {
                    return 42;
                });

            Assert::AreEqual(42, next.get());
        }

        TEST_METHOD(EveryTaskExecutedExactlyOnce)
        {
            constexpr std::size_t taskCount = 10000;
            std::vector<std::atomic<int>> executions(taskCount);

            for (auto& execution : executions)
            {
                execution.store(0);
            }

            ThreadPool pool(4);
            std::vector<std::future<void>> results;
            results.reserve(taskCount);

            for (std::size_t i = 0; i < taskCount; i++)
            {
                results.emplace_back(pool.Submit([&executions, i]()
                    {
                        executions[i].fetch_add(1);
                    }));
            }

            for (auto& result : results)
            {
                result.get();
            }

            for (const auto& execution : executions)
            {
                Assert::AreEqual(1, execution.load());
            }
        }

        TEST_METHOD(ConcurrentExecution)
        {
            std::promise<void> firstStarted;
            std::promise<void> secondStarted;
            auto firstSignal = firstStarted.get_future();
            auto secondSignal = secondStarted.get_future();
            ThreadPool pool(2);

            auto first = pool.Submit([&firstStarted, &secondSignal]()
                {
                    firstStarted.set_value();
                    return secondSignal.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
                });

            auto second = pool.Submit([&secondStarted, &firstSignal]()
                {
                    secondStarted.set_value();
                    return firstSignal.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
                });

            bool firstCompleted = first.get();
            bool secondCompleted = second.get();

            Assert::IsTrue(firstCompleted);
            Assert::IsTrue(secondCompleted);
        }

        TEST_METHOD(NestedSubmission)
        {
            ThreadPool pool(1);
            auto result = pool.Submit([&pool]()
                {
                    auto nested = pool.Submit([]()
                        {
                            return 21;
                        });

                    return nested.get() * 2;
                });

            Assert::AreEqual(42, result.get());
        }

        TEST_METHOD(DestructorCompletesPendingTasks)
        {
            std::atomic<int> completed = 0;
            constexpr int taskCount = 1000;

            {
                ThreadPool pool(4);

                for (int i = 0; i < taskCount; i++)
                {
                    pool.Submit([&completed]()
                        {
                            completed.fetch_add(1);
                        });
                }
            }

            Assert::AreEqual(taskCount, completed.load());
        }

        TEST_METHOD(WorkerThreadIdentity)
        {
            ThreadPool first(1);
            ThreadPool second(1);

            Assert::IsFalse(first.IsWorkerThread());
            Assert::IsFalse(second.IsWorkerThread());

            auto result = first.Submit([&first, &second]()
                {
                    return first.IsWorkerThread() && !second.IsWorkerThread();
                });

            Assert::IsTrue(result.get());
        }

        TEST_METHOD(ConcurrentSubmission)
        {
            ThreadPool pool(4);
            constexpr int producerCount = 4;
            constexpr int tasksPerProducer = 250;
            std::vector<std::future<bool>> producers;

            for (int producer = 0; producer < producerCount; producer++)
            {
                producers.emplace_back(std::async(std::launch::async, [&pool, producer]()
                    {
                        std::vector<std::future<int>> results;
                        results.reserve(tasksPerProducer);

                        for (int i = 0; i < tasksPerProducer; i++)
                        {
                            int value = producer * tasksPerProducer + i;
                            results.emplace_back(pool.Submit([value]()
                                {
                                    return value;
                                }));
                        }

                        for (int i = 0; i < tasksPerProducer; i++)
                        {
                            if (results[i].get() != producer * tasksPerProducer + i)
                            {
                                return false;
                            }
                        }

                        return true;
                    }));
            }

            for (auto& producer : producers)
            {
                Assert::IsTrue(producer.get());
            }
        }
    };
}
