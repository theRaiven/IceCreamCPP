#pragma once

#include "MainViewModel.h"

#include <limits>
#include <utility>

namespace IceCream::App::ViewModels::MainViewModelDetail
{
	using Core::Geometry::Point3D;
	using Core::Geometry::TriangleMesh;
	using Core::Models::SectionResult;

	inline constexpr double unavailable = std::numeric_limits<double>::quiet_NaN();

	std::optional<double> TrySectionArea(const SectionResult& section);
	std::string NormalizeConstraints(const std::string& input);

	struct PreparedSurface
	{
		TriangleMesh Mesh;
		std::vector<std::array<float, 4>> Colors;
		std::optional<double> Volume;
		bool Clipped;
		std::vector<ConstraintSurface> Constraints;
	};

	PreparedSurface PrepareSurface(TriangleMesh mesh, const std::string& constraints,
		std::optional<double> volume = std::nullopt, std::vector<std::array<float, 4>> colors = {},
		glm::dmat3 rotation = glm::dmat3(1), bool alreadyClipped = false,
		std::optional<std::pair<Point3D, Point3D>> guideBounds = std::nullopt);

	void ValidateSurfaceGrid(Point3D min, Point3D max, int cellsX, int cellsY, int cellsZ);
}
