#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Meshing/SurfaceMeshBuilder.h"
#include "../../IceCream.Core/Services/Measurements/VolumeCalculator.h"
#include "../../IceCream.Core/Services/Measurements/SectionAreaCalculator.h"
#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include "../../IceCream.Core/Services/Meshing/MeshClipper.h"
#include "../../IceCream.Core/Services/Meshing/InequalityBodyBuilder.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityParser.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityRegion.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <limits>
#include <memory>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels::MainViewModelDetail
{
	std::optional<double> TrySectionArea(const SectionResult& section)
	{
		for (const auto& contour : section.Contours())
		{
			if (!contour.IsClosed() && contour.Points2D().size() > 1)
			{
				return std::nullopt;
			}
		}
		return section.IsEmpty() ? 0.0 : SectionAreaCalculator().Calculate(section);
	}

	std::string NormalizeConstraints(const std::string& input)
	{
		std::string result;
		int depth = 0;
		bool separator = false;
		for (char c : input)
		{
			if ((c == '\n' || c == '\r' || c == ';') && depth == 0)
			{
				while (!result.empty() && std::isspace(static_cast<unsigned char>(result.back())))
				{
					result.pop_back();
				}
				if (!result.empty())
				{
					separator = true;
				}
				continue;
			}
			if (std::isspace(static_cast<unsigned char>(c)))
			{
				if (!result.empty() && !separator)
				{
					result += ' ';
				}
				continue;
			}
			if (separator && c != ',' && result.back() != ',')
			{
				result += ',';
			}
			separator = false;
			result += c;
			if (c == '(')
			{
				++depth;
			}
			if (c == ')')
			{
				--depth;
			}
		}
		if (result.size() > 4096)
		{
			throw std::invalid_argument("Ограничения: не более 4096 символов.");
		}
		return result;
	}

	PreparedSurface PrepareSurface(TriangleMesh mesh, const std::string& constraints,
		std::optional<double> volume, std::vector<std::array<float, 4>> colors,
		glm::dmat3 rotation, bool alreadyClipped,
		std::optional<std::pair<Point3D, Point3D>> guideBounds)
	{
		if (mesh.TriangleCount() == 0)
		{
			throw std::invalid_argument("Поверхность пуста. Проверьте формулу, границы и ограничения.");
		}
		auto text = NormalizeConstraints(constraints);
		std::vector<ConstraintSurface> guides;
		if (!text.empty())
		{
			auto inequalities = Core::Inequalities::InequalityParser::Parse(text);
			for (auto& inequality : inequalities)
			{
				inequality = Core::Inequalities::Inequality([inequality, rotation](double x, double y, double z)
				{
					auto p = rotation * glm::dvec3(x, y, z);
					return inequality.Evaluate(p.x, p.y, p.z);
				}, Core::Inequalities::InequalityRelation::LessOrEqual, inequality.Label());
			}

			auto low = guideBounds ? guideBounds->first : mesh.Vertices().front();
			auto high = guideBounds ? guideBounds->second : low;
			if (!guideBounds)
			{
				for (const auto& p : mesh.Vertices())
				{
					low.X = std::min(low.X, p.X); high.X = std::max(high.X, p.X);
					low.Y = std::min(low.Y, p.Y); high.Y = std::max(high.Y, p.Y);
					low.Z = std::min(low.Z, p.Z); high.Z = std::max(high.Z, p.Z);
				}
			}
			double span = std::max({ high.X - low.X, high.Y - low.Y, high.Z - low.Z, .1 });
			auto padding = Vector3D{ span * .2, span * .2, span * .2 };
			low = low - padding; high = high + padding;
			const std::array<glm::vec3, 6> palette{ {{.2f,.85f,1.f}, {1.f,.55f,.15f}, {.8f,.45f,1.f},
				{.35f,.9f,.45f}, {1.f,.3f,.5f}, {1.f,.85f,.25f}} };
			for (size_t i = 0; i < inequalities.size(); ++i)
			{
				ConstraintSurface guide{ inequalities[i].Label(), palette[i % palette.size()], {} };
				try
				{
					auto surface = ImplicitSurfaceBuilder().Build([&](double x, double y, double z) {
						return inequalities[i].Evaluate(x, y, z);
						}, low, high, 20, 20, 20);
					guide.Triangles.reserve(surface.Indices().size() * 3);
					for (int index : surface.Indices())
					{
						const auto& p = surface.Vertices()[index];
						guide.Triangles.insert(guide.Triangles.end(), { static_cast<float>(p.X), static_cast<float>(p.Y), static_cast<float>(p.Z) });
						guide.Center += glm::vec3(p.X, p.Y, p.Z);
					}
					if (!surface.Indices().empty())
					{
						guide.Center /= static_cast<float>(surface.Indices().size());
					}
				}
				catch (const std::invalid_argument&)
				{
					guide.Undefined = true;
				}
				catch (const std::domain_error&)
				{
					guide.Undefined = true;
				}
				guides.push_back(std::move(guide));
			}
			if (!alreadyClipped)
			{
				std::vector<size_t> sources;
				mesh = MeshClipper().Clip(mesh, Core::Inequalities::InequalityRegion(std::move(inequalities)), {},
					colors.empty() ? nullptr : &sources);
				if (!colors.empty())
				{
					std::vector<std::array<float, 4>> clippedColors;
					clippedColors.reserve(sources.size());
					for (size_t source : sources)
					{
						clippedColors.push_back(colors.at(source));
					}
					colors = std::move(clippedColors);
				}
			}
			volume.reset(); 
		}
		if (mesh.TriangleCount() == 0)
		{
			throw std::invalid_argument("Поверхность пуста. Проверьте формулу, границы и ограничения.");
		}
		if (!volume)
		{
			volume = VolumeCalculator().TryCalculate(mesh);
		}
		return { std::move(mesh), std::move(colors), volume, !text.empty(), std::move(guides) };
	}

	// Единые проверки для неявной поверхности и границы области по неравенствам.
	void ValidateSurfaceGrid(Point3D min, Point3D max, int cellsX, int cellsY, int cellsZ)
	{
		for (int cells : {cellsX, cellsY, cellsZ})
		{
			if (cells < 2 || cells > 1000)
			{
				throw std::invalid_argument("Ячейки по каждой оси: целое число от 2 до 1000.");
			}
		}

		if (static_cast<size_t>(cellsX) * cellsY * cellsZ > 1000000000)
		{
			throw std::invalid_argument("Сетка: не более 1 000 000 000 ячеек суммарно.");
		}

		for (double bound : {min.X, min.Y, min.Z, max.X, max.Y, max.Z})
		{
			if (!std::isfinite(bound))
			{
				throw std::invalid_argument("Границы X, Y, Z должны быть конечными числами.");
			}
		}

		if (min.X >= max.X || min.Y >= max.Y || min.Z >= max.Z)
		{
			throw std::invalid_argument("Граница «От» должна быть меньше «До» по каждой оси.");
		}

		if (!std::isfinite(max.X - min.X) || !std::isfinite(max.Y - min.Y) || !std::isfinite(max.Z - min.Z))
		{
			throw std::invalid_argument("Слишком большие размеры области построения.");
		}
	}
}
