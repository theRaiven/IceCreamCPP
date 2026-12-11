#include "LinearAnalyzer.h"

#include <symengine/parser.h>
#include <symengine/expression.h>
#include <symengine/real_double.h>
#include <symengine/visitor.h>
#include <symengine/symbol.h>
#include <symengine/eval_double.h>

#include <cmath>
#include <map>
#include <exception>

using namespace std;

namespace IceCream::Core::Expressions
{
	optional<LinearCoefficients> LinearAnalyzer::TryAnalyze(const string& formula, const ExpressionParser::Constants& constants)
	{
		try
		{
			auto compiled = ExpressionParser::CompileForLinearAnalysis(formula, constants);

			// Подготавливаем именованные константы.
			map<const string, const SymEngine::RCP<const SymEngine::Basic>> symbols;

			symbols.emplace("pi", SymEngine::real_double(acos(-1.0)));

			for (const auto& [name, value] : constants)
			{
				if (name == "x" || name == "y" || name == "z" || name == "pi" || !isfinite(value))
				{
					continue;
				}

				symbols.emplace(name, SymEngine::real_double(value));
			}

			// Разбираем выражение.
			auto expression = SymEngine::parse(formula, true, symbols);

			auto x = SymEngine::symbol("x");
			auto y = SymEngine::symbol("y");
			auto z = SymEngine::symbol("z");

			// Вычисляем частные производные.
			auto dx = expression->diff(x);
			auto dy = expression->diff(y);
			auto dz = expression->diff(z);

			// Производные линейного выражения постоянны.
			if (!SymEngine::free_symbols(*dx).empty() ||
				!SymEngine::free_symbols(*dy).empty() ||
				!SymEngine::free_symbols(*dz).empty())
			{
				return nullopt;
			}

			double a = SymEngine::eval_double(*dx);
			double b = SymEngine::eval_double(*dy);
			double c = SymEngine::eval_double(*dz);
			double d = compiled(0.0, 0.0, 0.0);

			if (!isfinite(a) || !isfinite(b) ||	!isfinite(c) || !isfinite(d))
			{
				return nullopt;
			}

			if (a == 0.0 && b == 0.0 && c == 0.0)
			{
				return nullopt;
			}

			return LinearCoefficients{ a, b, c, d };
		}
		catch (const exception&)
		{
			return nullopt;
		}
	}
}