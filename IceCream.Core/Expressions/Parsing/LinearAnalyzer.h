#pragma once

#include "ExpressionParser.h"
#include <optional>

namespace IceCream::Core::Expressions
{
	/// <summary>
	/// Коэффициенты линейного выражения Ax + By + Cz + D.
	/// </summary>
	struct LinearCoefficients
	{
		double A;
		double B;
		double C;
		double D;
	};

	/// <summary>
	/// Аналитическое определение линейности выражений.
	/// </summary>
	class LinearAnalyzer
	{
	public:
		/// <summary>
		/// Определяет коэффициенты линейного выражения, задающего плоскость.
		/// </summary>
		/// <param name="formula">Исходная формула.</param>
		/// <param name="constants">Именованные константы.</param>
		/// <returns> Коэффициенты плоскости или nullopt, если плоскость не распознана. </returns>
		static std::optional<LinearCoefficients> TryAnalyze(const std::string& formula, const ExpressionParser::Constants& constants = {});
	};
}