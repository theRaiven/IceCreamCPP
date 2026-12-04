#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	void MainViewModel::ApplyHeightField(const Core::Services::HeightFieldBounds& bounds, const std::string& formula, const std::string& constraints)
	{
		auto solid = Core::Services::HeightFieldBuilder().Build(formula, bounds);
		auto rotation = dependentAxis_ == 2 ? glm::dmat3(1) : dependentAxis_ == 0
			? glm::dmat3(0, 1, 0, 0, 0, 1, 1, 0, 0) : glm::dmat3(0, 0, 1, 1, 0, 0, 0, 1, 0);
		auto prepared = PrepareSurface(std::move(solid.Mesh), constraints, solid.Volume, {}, rotation);
		IceCreamBody body(parameters_, std::move(prepared.Mesh));
		auto nextPlane = CreateSectionPlane(true);
		auto section = MeshSectionCalculator().Calculate(body.Mesh(), nextPlane);
		auto area = TrySectionArea(section);
		std::string acceptedFormula = formula;
		body_ = std::move(body);
		formula_ = std::move(acceptedFormula);
		sectionPlane_ = nextPlane;
		section_ = std::move(section);
		sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value();
		volume_ = prepared.Volume.value_or(unavailable);
		volumeAvailable_ = prepared.Volume.has_value();
		meshVolume_ = prepared.Clipped;
		implicitSurface_ = false;
		inequalityBody_ = false;
		constraints_ = constraints;
		constraintSurfaces_ = std::move(prepared.Constraints);
		surfaceBounds_ = bounds;
		surfaceBaseZ_ = solid.BaseZ;
		surfaceEdges_ = std::move(solid.Edges);
		if (prepared.Clipped)
		{
			surfaceEdges_.clear();
		}
		joinBoundary_.clear();
		joinDisk_.reset();
		joinInSection_.clear();
		heightField_ = true;
		integralParts_.clear(); triangleColors_.clear(); integralError_ = 0;
		++geometryRevision_;
	}

	glm::dmat3 MainViewModel::SurfaceRotation() const
	{
		if (!heightField_ || dependentAxis_ == 2)
		{
			return glm::dmat3(1);
		}
		if (dependentAxis_ == 0)
		{
			return glm::dmat3(0, 1, 0, 0, 0, 1, 1, 0, 0);
		}
		return glm::dmat3(0, 0, 1, 1, 0, 0, 0, 1, 0);
	}

	void MainViewModel::SetDependentAxis(int axis)
	{
		if (axis < 0 || axis>2)
		{
			throw std::out_of_range("Номер зависимой оси должен быть от 0 до 2.");
		}
		const int previous = dependentAxis_;
		dependentAxis_ = axis;
		try
		{
			RecalculateSection();
		}
		catch (...)
		{
			dependentAxis_ = previous;
			throw;
		}
	}
}
