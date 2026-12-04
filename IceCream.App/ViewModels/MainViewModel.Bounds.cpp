#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Expressions/Inequalities/InequalityParser.h"
#include "../../IceCream.Core/Expressions/Inequalities/InequalityRegion.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	void MainViewModel::EstimateImplicitBounds(const std::string& formula, Point3D& min, Point3D& max) const
	{
		ValidateSurfaceGrid(min, max, 2, 2, 2);
		auto expression = Core::Expressions::ExpressionParser::CompileEquation(formula);

		// Для уравнения ищем нулевой уровень F(x,y,z)=0, а не всю область F<=0.
		// Если обнаруженная поверхность упирается в границы поиска, расширяем коробку.
		constexpr int samples = 48;
		constexpr int row = samples + 1;
		constexpr int maxAttempts = 6;
		std::vector<double> values(static_cast<size_t>(row) * row * row);

		Point3D searchMin = min;
		Point3D searchMax = max;

		auto index = [](int i, int j, int k) -> size_t
			{
				return (static_cast<size_t>(k) * row + j) * row + i;
			};

		for (int attempt = 0; attempt < maxAttempts; ++attempt)
		{
			double sizeX = searchMax.X - searchMin.X;
			double sizeY = searchMax.Y - searchMin.Y;
			double sizeZ = searchMax.Z - searchMin.Z;
			ValidateSurfaceGrid(searchMin, searchMax, 2, 2, 2);

			auto point = [&](int i, int j, int k) -> Point3D
				{
					return {
						searchMin.X + sizeX * (static_cast<double>(i) / samples),
						searchMin.Y + sizeY * (static_cast<double>(j) / samples),
						searchMin.Z + sizeZ * (static_cast<double>(k) / samples)
					};
				};

			for (int k = 0; k <= samples; ++k)
			{
				for (int j = 0; j <= samples; ++j)
				{
					for (int i = 0; i <= samples; ++i)
					{
						Point3D p = point(i, j, k);
						double value = expression(p.X, p.Y, p.Z);
						if (!std::isfinite(value))
						{
							throw std::invalid_argument("Функция принимает недопустимое значение в области поиска.");
						}
						values[index(i, j, k)] = value;
					}
				}
			}

			Point3D foundMin{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max() };
			Point3D foundMax{ -foundMin.X, -foundMin.Y, -foundMin.Z };
			bool found = false;
			bool touchesBoundary = false;

			auto include = [&](const Point3D& p)
				{
					found = true;
					foundMin.X = std::min(foundMin.X, p.X);
					foundMin.Y = std::min(foundMin.Y, p.Y);
					foundMin.Z = std::min(foundMin.Z, p.Z);
					foundMax.X = std::max(foundMax.X, p.X);
					foundMax.Y = std::max(foundMax.Y, p.Y);
					foundMax.Z = std::max(foundMax.Z, p.Z);
				};

			for (int k = 0; k <= samples; ++k)
			{
				for (int j = 0; j <= samples; ++j)
				{
					for (int i = 0; i <= samples; ++i)
					{
						double a = values[index(i, j, k)];
						Point3D p = point(i, j, k);
						bool boundary = i == 0 || i == samples || j == 0 || j == samples || k == 0 || k == samples;

						if (a == 0.0)
						{
							include(p);
							if (boundary)
							{
								touchesBoundary = true;
							}
						}

						auto checkEdge = [&](int ni, int nj, int nk)
							{
								double b = values[index(ni, nj, nk)];
								if ((a < 0.0) == (b < 0.0) || a == 0.0 || b == 0.0)
								{
									return;
								}

								// Линейная интерполяция достаточна для приближённой оценки границ.
								double t = a / (a - b);
								Point3D q = point(ni, nj, nk);
								Point3D intersection{
									p.X + t * (q.X - p.X),
									p.Y + t * (q.Y - p.Y),
									p.Z + t * (q.Z - p.Z)
								};
								include(intersection);

								// Ребро, целиком лежащее на одной из шести граней коробки.
								if ((i == ni && (i == 0 || i == samples)) ||
									(j == nj && (j == 0 || j == samples)) ||
									(k == nk && (k == 0 || k == samples)))
								{
									touchesBoundary = true;
								}
							};

						if (i < samples)
						{
							checkEdge(i + 1, j, k);
						}
						if (j < samples)
						{
							checkEdge(i, j + 1, k);
						}
						if (k < samples)
						{
							checkEdge(i, j, k + 1);
						}
					}
				}
			}

			if (found && !touchesBoundary)
			{
				auto padding = [](double searchSize, double surfaceSize)
					{
						return std::max(2.0 * searchSize / samples, 0.04 * surfaceSize);
					};

				double padX = padding(sizeX, foundMax.X - foundMin.X);
				double padY = padding(sizeY, foundMax.Y - foundMin.Y);
				double padZ = padding(sizeZ, foundMax.Z - foundMin.Z);
				Point3D fittedMin{ foundMin.X - padX, foundMin.Y - padY, foundMin.Z - padZ };
				Point3D fittedMax{ foundMax.X + padX, foundMax.Y + padY, foundMax.Z + padZ };
				ValidateSurfaceGrid(fittedMin, fittedMax, 2, 2, 2);
				min = fittedMin;
				max = fittedMax;
				return;
			}

			if (attempt + 1 == maxAttempts)
			{
				if (touchesBoundary)
				{
					throw std::invalid_argument("Поверхность пересекает границу области поиска или не ограничена. Автоподбор невозможен.");
				}
				throw std::invalid_argument("Поверхность в исследованной области не найдена. Задайте другую область поиска.");
			}

			// Увеличиваем каждую сторону коробки вдвое относительно её центра.
			auto expand = [](double low, double high) -> std::pair<double, double>
				{
					double extent = high - low;
					return { low - extent / 2.0, high + extent / 2.0 };
				};
			auto [minX, maxX] = expand(searchMin.X, searchMax.X);
			auto [minY, maxY] = expand(searchMin.Y, searchMax.Y);
			auto [minZ, maxZ] = expand(searchMin.Z, searchMax.Z);
			searchMin = { minX, minY, minZ };
			searchMax = { maxX, maxY, maxZ };
		}
	}

	void MainViewModel::EstimateInequalityBounds(const std::string& inequalities, Point3D& min, Point3D& max) const
	{
		// Входные min/max задают начальную область поиска, а не готовые границы тела.
		ValidateSurfaceGrid(min, max, 2, 2, 2);

		std::string text = NormalizeConstraints(inequalities);
		if (text.empty())
		{
			throw std::invalid_argument("Введите систему неравенств.");
		}

		Core::Inequalities::InequalityRegion region(Core::Inequalities::InequalityParser::Parse(text));
		constexpr int samples = 48;
		constexpr int row = samples + 1;
		constexpr int maxAttempts = 7;
		std::vector<double> values(static_cast<size_t>(row) * row * row);

		Point3D searchMin = min;
		Point3D searchMax = max;

		auto index = [](int i, int j, int k) -> size_t
			{
				return (static_cast<size_t>(k) * row + j) * row + i;
			};

		for (int attempt = 0; attempt < maxAttempts; ++attempt)
		{
			ValidateSurfaceGrid(searchMin, searchMax, 2, 2, 2);
			double sizeX = searchMax.X - searchMin.X;
			double sizeY = searchMax.Y - searchMin.Y;
			double sizeZ = searchMax.Z - searchMin.Z;

			auto point = [&](int i, int j, int k) -> Point3D
				{
					return {
						i == samples ? searchMax.X : searchMin.X + sizeX * (static_cast<double>(i) / samples),
						j == samples ? searchMax.Y : searchMin.Y + sizeY * (static_cast<double>(j) / samples),
						k == samples ? searchMax.Z : searchMin.Z + sizeZ * (static_cast<double>(k) / samples)
					};
				};

			Point3D foundMin{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max() };
			Point3D foundMax{ -foundMin.X, -foundMin.Y, -foundMin.Z };
			bool found = false;
			bool clippedMinX = false, clippedMaxX = false;
			bool clippedMinY = false, clippedMaxY = false;
			bool clippedMinZ = false, clippedMaxZ = false;

			auto include = [&](Point3D p)
				{
					found = true;
					foundMin.X = std::min(foundMin.X, p.X);
					foundMin.Y = std::min(foundMin.Y, p.Y);
					foundMin.Z = std::min(foundMin.Z, p.Z);
					foundMax.X = std::max(foundMax.X, p.X);
					foundMax.Y = std::max(foundMax.Y, p.Y);
					foundMax.Z = std::max(foundMax.Z, p.Z);
				};

			for (int k = 0; k <= samples; ++k)
			{
				for (int j = 0; j <= samples; ++j)
				{
					for (int i = 0; i <= samples; ++i)
					{
						Point3D p = point(i, j, k);
						double value = region.Evaluate(p.X, p.Y, p.Z);
						values[index(i, j, k)] = value;

						if (value <= 0.0)
						{
							include(p);
						}
						// Отрицательное значение на грани коробки означает, что тело обрезано.
						// Нулевое значение допускаем: реальная граница может совпадать с плоскостью коробки.
						if (value < -1e-10)
						{
							if (i == 0)
							{
								clippedMinX = true;
							}
							if (i == samples)
							{
								clippedMaxX = true;
							}
							if (j == 0)
							{
								clippedMinY = true;
							}
							if (j == samples)
							{
								clippedMaxY = true;
							}
							if (k == 0)
							{
								clippedMinZ = true;
							}
							if (k == samples)
							{
								clippedMaxZ = true;
							}
						}
					}
				}
			}

			bool clipped = clippedMinX || clippedMaxX || clippedMinY || clippedMaxY || clippedMinZ || clippedMaxZ;
			if (clipped || !found)
			{
				if (attempt + 1 == maxAttempts)
				{
					throw std::invalid_argument("Не удалось охватить всю область: тело не ограничено, выходит за пределы поиска или слишком мало для предварительной сетки.");
				}

				// Расширяем только те стороны, через которые тело действительно выходит.
				// Если ничего не найдено, увеличиваем всю коробку для повторного поиска.
				if (!found)
				{
					clippedMinX = clippedMaxX = clippedMinY = clippedMaxY = clippedMinZ = clippedMaxZ = true;
				}
				if (clippedMinX)
				{
					searchMin.X -= sizeX * 0.5;
				}
				if (clippedMaxX)
				{
					searchMax.X += sizeX * 0.5;
				}
				if (clippedMinY)
				{
					searchMin.Y -= sizeY * 0.5;
				}
				if (clippedMaxY)
				{
					searchMax.Y += sizeY * 0.5;
				}
				if (clippedMinZ)
				{
					searchMin.Z -= sizeZ * 0.5;
				}
				if (clippedMaxZ)
				{
					searchMax.Z += sizeZ * 0.5;
				}
				continue;
			}

			// Уточняем положение обнаруженных границ интерполяцией на рёбрах грубой сетки.
			for (int k = 0; k <= samples; ++k)
			{
				for (int j = 0; j <= samples; ++j)
				{
					for (int i = 0; i <= samples; ++i)
					{
						double a = values[index(i, j, k)];
						auto includeEdge = [&](int ni, int nj, int nk)
							{
								double b = values[index(ni, nj, nk)];
								if ((a <= 0.0) == (b <= 0.0))
								{
									return;
								}
								double t = a / (a - b);
								Point3D p = point(i, j, k);
								Point3D q = point(ni, nj, nk);
								include({ p.X + t * (q.X - p.X), p.Y + t * (q.Y - p.Y), p.Z + t * (q.Z - p.Z) });
							};

						if (i < samples)
						{
							includeEdge(i + 1, j, k);
						}
						if (j < samples)
						{
							includeEdge(i, j + 1, k);
						}
						if (k < samples)
						{
							includeEdge(i, j, k + 1);
						}
					}
				}
			}

			auto padding = [](double searchSize, double bodySize)
				{
					return std::max(2.0 * searchSize / samples, 0.04 * bodySize);
				};

			double padX = padding(sizeX, foundMax.X - foundMin.X);
			double padY = padding(sizeY, foundMax.Y - foundMin.Y);
			double padZ = padding(sizeZ, foundMax.Z - foundMin.Z);
			Point3D fittedMin{ foundMin.X - padX, foundMin.Y - padY, foundMin.Z - padZ };
			Point3D fittedMax{ foundMax.X + padX, foundMax.Y + padY, foundMax.Z + padZ };
			ValidateSurfaceGrid(fittedMin, fittedMax, 2, 2, 2);
			min = fittedMin;
			max = fittedMax;
			return;
		}
	}
}
