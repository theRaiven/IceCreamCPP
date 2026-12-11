#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Measurements/VolumeCalculator.h"
#include "../../IceCream.Core/Services/Meshing/MeshClipper.h"
#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityParser.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityRegion.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	void MainViewModel::ApplyImplicitSurface(const std::string& formula, Point3D min, Point3D max, int cellsX, int cellsY, int cellsZ, const std::string& constraints)
	{
		ValidateSurfaceGrid(min, max, cellsX, cellsY, cellsZ);
		auto expression = Core::Expressions::ExpressionParser::CompileEquation(formula);

		TriangleMesh mesh = ImplicitSurfaceBuilder().Build(expression, min, max, cellsX, cellsY, cellsZ);

		if (mesh.Vertices().empty() || mesh.Indices().empty())
		{
			throw std::invalid_argument("Поверхность пуста. Проверьте уравнение и границы построения.");
		}

		// Обрезанная замкнутая неявная поверхность должна включать в себя новую грань разреза.
		// Перед триангуляцией пересеките твердое тело F<=0 со всеми ограничениями,
		// вместо того, чтобы удалять старые треугольники поверхности и оставлять открытое отверстие.
		bool alreadyClipped = false;
		const std::string normalized = NormalizeConstraints(constraints);
		std::optional<std::pair<Point3D, Point3D>> guideBounds;
		if (!normalized.empty())
		{
			auto low = mesh.Vertices().front(), high = low;
			for (const auto& p : mesh.Vertices())
			{
				low.X = std::min(low.X, p.X); high.X = std::max(high.X, p.X);
				low.Y = std::min(low.Y, p.Y); high.Y = std::max(high.Y, p.Y);
				low.Z = std::min(low.Z, p.Z); high.Z = std::max(high.Z, p.Z);
			}
			guideBounds = std::make_pair(low, high);
		}

		if (!normalized.empty())
		{
			auto region = Core::Inequalities::InequalityRegion(Core::Inequalities::InequalityParser::Parse(normalized));

			auto clipped = MeshClipper().TryClipClosedPlanar(mesh, region);

			if (clipped)
			{
				mesh = std::move(*clipped);
				alreadyClipped = true;
			}
		}

		if (!alreadyClipped && !normalized.empty() && VolumeCalculator().TryCalculate(mesh))
		{
			// Знак неявного уравнения является произвольным (F=0 и -F=0).
			// Для замкнутой поверхности углы прямоугольника должны находиться на внешней стороне.
			const double corner = expression(min.X, min.Y, min.Z);
			bool exteriorKnown = std::isfinite(corner) && corner != 0.0;
			for (double x : {min.X, max.X})
			{
				for (double y : {min.Y, max.Y})
				{
					for (double z : {min.Z, max.Z})
					{
						double value = expression(x, y, z);
						if (!std::isfinite(value) || (value > 0.0) != (corner > 0.0))
						{
							exteriorKnown = false;
						}
					}
				}
			}

			if (exteriorKnown)
			{
				auto region = Core::Inequalities::InequalityRegion(Core::Inequalities::InequalityParser::Parse(normalized));
				const double sign = corner < 0.0 ? -1.0 : 1.0;
				mesh = ImplicitSurfaceBuilder().Build([&](double x, double y, double z)
					{
						return std::max(sign * expression(x, y, z), region.Evaluate(x, y, z));
					}, min, max, cellsX, cellsY, cellsZ);
				if (mesh.TriangleCount() == 0)
				{
					throw std::invalid_argument("Поверхность пуста. Проверьте уравнение, границы и ограничения.");
				}
				alreadyClipped = true;
			}
		}
		else if (!alreadyClipped && !normalized.empty())
		{
			auto region = Core::Inequalities::InequalityRegion(Core::Inequalities::InequalityParser::Parse(normalized));

			auto buildCandidate = [&](double sign)
								  {
									  return ImplicitSurfaceBuilder().Build
									  (
										  [&](double x, double y, double z)
										  {
											  return std::max(sign * expression(x, y, z), region.Evaluate(x, y, z));
										  },
										  min, max, cellsX, cellsY, cellsZ
									  );
								  };
			auto negativeMesh = buildCandidate(1.0);
			auto positiveMesh = buildCandidate(-1.0);

			auto negativeVolume = VolumeCalculator().TryCalculate(negativeMesh);
			auto positiveVolume = VolumeCalculator().TryCalculate(positiveMesh);

			bool negativeClosed = negativeVolume && *negativeVolume > 0.0;
			bool positiveClosed = positiveVolume && *positiveVolume > 0.0;

			if (negativeClosed != positiveClosed)
			{
				mesh = negativeClosed
					? std::move(negativeMesh)
					: std::move(positiveMesh);

				alreadyClipped = true;
			}
		}

		auto prepared = PrepareSurface(std::move(mesh), constraints, std::nullopt, {}, glm::dmat3(1), alreadyClipped, guideBounds);
		IceCreamBody body(parameters_, std::move(prepared.Mesh));

		auto nextPlane = CreateSectionPlane(false);
		auto section = MeshSectionCalculator().Calculate(body.Mesh(), nextPlane);
		auto area = TrySectionArea(section);
		std::string acceptedFormula = formula;

		body_ = std::move(body);
		sectionPlane_ = nextPlane;
		section_ = std::move(section);
		sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value();
		formula_ = std::move(acceptedFormula);
		constraints_ = constraints;
		constraintSurfaces_ = std::move(prepared.Constraints);

		volume_ = prepared.Volume.value_or(unavailable);
		volumeAvailable_ = prepared.Volume.has_value();
		implicitSurface_ = meshVolume_ = true;
		inequalityBody_ = false;
		heightField_ = false;
		dependentAxis_ = 2;

		surfaceEdges_.clear();
		joinBoundary_.clear();
		joinDisk_.reset();
		joinInSection_.clear();

		integralParts_.clear();
		triangleColors_.clear();
		integralError_ = 0.0;

		++geometryRevision_;
	}
}
