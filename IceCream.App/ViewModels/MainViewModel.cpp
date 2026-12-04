#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Meshing/SurfaceMeshBuilder.h"
#include "../../IceCream.Core/Services/Measurements/VolumeCalculator.h"
#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	namespace
	{
		IceCreamParameters DefaultParameters()
		{
			return IceCreamParameters{
				3.0, // BaseHeight
				1.0, // JoinRadius
				0.5, // BaseExponent
				1.2  // CapHeight
			};
		}

		double ClampPositive(double value, double minValue, double maxValue)
		{
			if (!std::isfinite(value))
			{
				throw std::invalid_argument("Введите конечное число.");
			}

			return std::clamp(value, minValue, maxValue);
		}
	}

	IceCreamBody MainViewModel::CreateBody(const IceCreamParameters& parameters, const std::string& formula)
	{
		if (formula == Core::Profiles::FormulaProfile::DefaultFormula())
		{
			return IceCreamBody(parameters, SurfaceMeshBuilder(), 80, 80, 96);
		}

		return IceCreamBody(parameters, std::make_shared<Core::Profiles::FormulaProfile>(formula, parameters), SurfaceMeshBuilder());
	}

	MainViewModel::MainViewModel()
		: parameters_(DefaultParameters()),
		body_(CreateBody(parameters_, formula_)),
		sectionPlane_(Plane3D::AtZ(2.1)),
		section_(sectionPlane_, {})
	{
		RebuildBody();
	}

	void MainViewModel::RebuildBody()
	{
		ApplyShape(parameters_, formula_);
	}

	void MainViewModel::ApplyShape(const IceCreamParameters& parameters, const std::string& formula, const std::string& constraints)
	{
		const double values[] = { parameters.BaseHeight, parameters.JoinRadius, parameters.BaseExponent, parameters.CapHeight };
		const double low[] = { 0.5, 0.2, 0.2, 0.2 }, high[] = { 8, 4, 3, 4 };

		for (int i = 0; i < 4; ++i)
		{
			if (!std::isfinite(values[i]) || values[i] < low[i] || values[i] > high[i])
			{
				throw std::invalid_argument("Параметр фигуры выходит за допустимые пределы.");
			}
		}

		auto body = CreateBody(parameters, formula);
		double volume = VolumeCalculator().Calculate(body.Profile());
		auto prepared = PrepareSurface(body.Mesh(), constraints, volume);
		if (prepared.Clipped)
		{
			body = IceCreamBody(parameters, std::move(prepared.Mesh));
		}
		auto nextPlane = CreateSectionPlane(false);
		auto section = MeshSectionCalculator().Calculate(body.Mesh(), nextPlane);
		auto area = TrySectionArea(section);
		std::vector<Point3D> joinBoundary;
		std::optional<TriangleMesh> joinDisk;
		std::vector<SectionContour> joinTrace;

		if (!prepared.Clipped && formula == Core::Profiles::FormulaProfile::DefaultFormula())
		{
			// Границу частей берём из сетки, чтобы она совпадала с сечением.
			auto boundary = MeshSectionCalculator().Calculate(body.Mesh(), Plane3D::AtZ(parameters.BaseHeight));

			if (!boundary.IsEmpty())
			{
				joinBoundary = boundary.Contours().front().Points3D();
			}

			if (joinBoundary.size() >= 3)
			{
				std::vector<Point3D> vertices{ {0, 0, parameters.BaseHeight} };
				vertices.insert(vertices.end(), joinBoundary.begin(), joinBoundary.end());
				std::vector<int> indices;

				for (size_t i = 0; i < joinBoundary.size(); ++i)
				{
					indices.push_back(0);
					indices.push_back(static_cast<int>(i + 1));
					indices.push_back(static_cast<int>((i + 1) % joinBoundary.size() + 1));
				}

				joinDisk.emplace(std::move(vertices), std::move(indices));
				joinTrace = MeshSectionCalculator().Calculate(*joinDisk, nextPlane).Contours();
			}
		}
		// Обновляем модель после успешного завершения расчётов.
		std::string acceptedFormula = formula;
		body_ = std::move(body);
		formula_ = std::move(acceptedFormula);
		parameters_ = parameters;
		volume_ = prepared.Volume.value_or(unavailable);
		volumeAvailable_ = prepared.Volume.has_value();
		meshVolume_ = prepared.Clipped;
		implicitSurface_ = false;
		inequalityBody_ = false;
		constraints_ = constraints;
		constraintSurfaces_ = std::move(prepared.Constraints);
		sectionPlane_ = nextPlane;
		section_ = std::move(section);
		sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value();
		joinBoundary_ = std::move(joinBoundary);
		joinDisk_ = std::move(joinDisk);
		joinInSection_ = std::move(joinTrace);
		heightField_ = false;
		surfaceEdges_.clear();
		integralParts_.clear(); triangleColors_.clear(); integralError_ = 0;
		++geometryRevision_;
	}

	void MainViewModel::SetBaseHeight(double value)
	{
		auto parameters = parameters_;
		parameters.BaseHeight = ClampPositive(value, 0.5, 8.0);
		ApplyShape(parameters, formula_);
	}

	void MainViewModel::SetJoinRadius(double value)
	{
		auto parameters = parameters_;
		parameters.JoinRadius = ClampPositive(value, 0.2, 4.0);
		ApplyShape(parameters, formula_);
	}

	void MainViewModel::SetBaseExponent(double value)
	{
		auto parameters = parameters_;
		parameters.BaseExponent = ClampPositive(value, 0.2, 3.0);
		ApplyShape(parameters, formula_);
	}

	void MainViewModel::SetCapHeight(double value)
	{
		auto parameters = parameters_;
		parameters.CapHeight = ClampPositive(value, 0.2, 4.0);
		ApplyShape(parameters, formula_);
	}

	void MainViewModel::ResetDefaults()
	{
		const bool integral = IsIntegralBody() || IsImplicitSurface() || IsInequalityBody();
		dependentAxis_ = 2;
		formula_ = Core::Profiles::FormulaProfile::DefaultFormula();
		parameters_ = DefaultParameters();
		transparentPositive_ = true;
		sectionPosition_ = { 0.0, 0.0, 2.1 };
		sectionRotation_ = {};
		RebuildBody();
		RecalculateSection();
		if (integral)
		{
			ApplyIntegralParts(IntegralBodyBuilder::DefaultParts());
		}
	}
}
