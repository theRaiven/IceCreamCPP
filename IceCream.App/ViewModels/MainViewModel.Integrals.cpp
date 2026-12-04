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

	void MainViewModel::ApplyIntegralParts(const std::vector<IntegralPart>& parts, const std::string& constraints)
	{
		auto accepted = parts;
		auto solid = IntegralBodyBuilder().Build(parts);
		auto prepared = PrepareSurface(std::move(solid.Mesh), constraints, solid.Integral, std::move(solid.TriangleColors));
		IceCreamBody body(parameters_, std::move(prepared.Mesh));
		auto plane = CreateSectionPlane(false);
		auto section = MeshSectionCalculator().Calculate(body.Mesh(), plane);
		auto area = TrySectionArea(section);
		body_ = std::move(body); sectionPlane_ = plane; section_ = std::move(section); sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value();
		volume_ = prepared.Volume.value_or(unavailable); volumeAvailable_ = prepared.Volume.has_value();
		meshVolume_ = prepared.Clipped; implicitSurface_ = false; inequalityBody_ = false; constraints_ = constraints;
		constraintSurfaces_ = std::move(prepared.Constraints);
		integralError_ = prepared.Clipped ? 0 : solid.EstimatedError; integralParts_ = std::move(accepted);
		triangleColors_ = std::move(prepared.Colors); surfaceEdges_ = prepared.Clipped ? std::vector<std::vector<Point3D>>{} : std::move(solid.Seams);
		heightField_ = false; dependentAxis_ = 2; joinDisk_.reset(); joinBoundary_.clear(); joinInSection_.clear();
		++geometryRevision_;
	}
}
