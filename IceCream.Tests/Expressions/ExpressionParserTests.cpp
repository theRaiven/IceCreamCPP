#include "../pch.h"
#include "../../IceCream.Core/Expressions/Parsing/ExpressionParser.h"
#include "../../IceCream.Core/Expressions/Parsing/LinearAnalyzer.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace IceCream::Core::Expressions;

namespace IceCream::Tests::Expressions
{
    TEST_CLASS(ExpressionParserTests)
    {
    public:
        TEST_METHOD(IndependentCoordinates)
        {
            auto expression = ExpressionParser::Compile("x^2+y^2-z");

            Assert::AreEqual(9.0, expression(2, 3, 4), 1e-12);
            Assert::AreEqual(14.0, expression(1, 4, 3), 1e-12);
        }

        TEST_METHOD(NamedConstants)
        {
            auto expression = ExpressionParser::Compile("a*x+b*y", {
                {"a", 2.0},
                {"b", 3.0}
            });

            Assert::AreEqual(23.0, expression(4, 5, 0), 1e-12);
        }

        TEST_METHOD(NestedFunctions)
        {
            auto expression = ExpressionParser::Compile("if(x>0,sqrt(x),abs(x))");

            Assert::AreEqual(2.0, expression(4, 0, 0), 1e-12);
            Assert::AreEqual(3.0, expression(-3, 0, 0), 1e-12);
        }

        TEST_METHOD(InvalidExpression)
        {
            Assert::ExpectException<std::invalid_argument>([]()
            {
                ExpressionParser::Compile("x+");
            });
        }

        TEST_METHOD(LinearExpression)
        {
            auto result = LinearAnalyzer::TryAnalyze("2*(x+y)-z-4");

            Assert::IsTrue(result.has_value());

            Assert::AreEqual(2.0, result->A, 1e-12);
            Assert::AreEqual(2.0, result->B, 1e-12);
            Assert::AreEqual(-1.0, result->C, 1e-12);
            Assert::AreEqual(-4.0, result->D, 1e-12);
        }

        TEST_METHOD(LinearExpressionWithConstants)
        {
            auto result = LinearAnalyzer::TryAnalyze("a*x+b*y-z", {
                { "a", 2.0 },
                { "b", 3.0 }
                });

            Assert::IsTrue(result.has_value());

            Assert::AreEqual(2.0, result->A, 1e-12);
            Assert::AreEqual(3.0, result->B, 1e-12);
            Assert::AreEqual(-1.0, result->C, 1e-12);
            Assert::AreEqual(0.0, result->D, 1e-12);
        }

        TEST_METHOD(LinearExpressionWithDivision)
        {
            auto result = LinearAnalyzer::TryAnalyze("x/(2+3)+z");

            Assert::IsTrue(result.has_value());

            Assert::AreEqual(0.2, result->A, 1e-12);
            Assert::AreEqual(0.0, result->B, 1e-12);
            Assert::AreEqual(1.0, result->C, 1e-12);
            Assert::AreEqual(0.0, result->D, 1e-12);
        }

        TEST_METHOD(NonlinearExpression)
        {
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("x*x+y-z").has_value());
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("x*y+z").has_value());
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("sin(x)+z").has_value());
        }

        TEST_METHOD(ConstantExpression)
        {
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("5").has_value());
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("x-x").has_value());
        }

        TEST_METHOD(RestrictedDomain)
        {
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("x/x+z").has_value());
            Assert::IsFalse(LinearAnalyzer::TryAnalyze("x/0+z").has_value());
        }

        TEST_METHOD(NonlinearExpressionStillCompiles)
        {
            auto expression = ExpressionParser::Compile("x/y-z");

            Assert::AreEqual(3.0, expression(8.0, 2.0, 1.0), 1e-12);
        }
    };
}