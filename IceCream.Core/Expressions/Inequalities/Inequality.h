#pragma once

#include "../Parsing/CompiledExpression.h"
#include "../Parsing/LinearAnalyzer.h"
#include <string>

namespace IceCream::Core::Inequalities
{
	using namespace Expressions;
    enum class InequalityRelation
    {
        Less,       // g<0
        LessOrEqual // g<=0
    };

    class Inequality
    {
    private:
        CompiledExpression expression_;
        InequalityRelation relation_;
        std::string label_;
        std::optional<LinearCoefficients> coefficients_;

    public:
        Inequality(CompiledExpression expression, InequalityRelation relation, std::string label = "",
                   std::optional<LinearCoefficients> coefficients = std::nullopt);

        double Evaluate(double x, double y, double z) const;
        bool IsSatisfied(double x, double y, double z) const;
        const std::string& Label() const { return label_; }

        /// <summary>
        /// Возвращает коэффициенты плоскости, если граница неравенства является плоской.
        /// </summary>
        const std::optional<LinearCoefficients>& Coefficients() const
        {
            return coefficients_;
        }
    };
}
