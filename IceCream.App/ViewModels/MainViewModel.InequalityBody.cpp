#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Meshing/InequalityBodyBuilder.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityParser.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityRegion.h"
#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	void MainViewModel::ApplyInequalityBody(const std::string& inequalities, Point3D min, Point3D max,
		int cellsX, int cellsY, int cellsZ)
	{
		ValidateSurfaceGrid(min, max, cellsX, cellsY, cellsZ);

		std::string text = NormalizeConstraints(inequalities);
		if (text.empty())
		{
			throw std::invalid_argument("Введите хотя бы одно неравенство для построения тела.");
		}

		auto region = Core::Inequalities::InequalityRegion(Core::Inequalities::InequalityParser::Parse(text));
		TriangleMesh mesh = InequalityBodyBuilder().Build(region, min, max, cellsX, cellsY, cellsZ);

		if (mesh.TriangleCount() == 0)
		{
			throw std::invalid_argument("Граница области не найдена. Проверьте неравенства и границы сетки.");
		}

		// Не обрезаем полученную сетку: она уже представляет полную границу области.
		auto prepared = PrepareSurface(std::move(mesh), "");
		IceCreamBody body(parameters_, std::move(prepared.Mesh));
		auto nextPlane = CreateSectionPlane(false);
		auto section = MeshSectionCalculator().Calculate(body.Mesh(), nextPlane);
		auto area = TrySectionArea(section);

		// Изменяем состояние только после успешного завершения всех вычислений.
		body_ = std::move(body);
		sectionPlane_ = nextPlane;
		section_ = std::move(section);
		sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value();
		volume_ = prepared.Volume.value_or(unavailable);
		volumeAvailable_ = prepared.Volume.has_value();
		meshVolume_ = true;
		implicitSurface_ = false;
		inequalityBody_ = true;
		constraints_ = inequalities;
		constraintSurfaces_.clear();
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
