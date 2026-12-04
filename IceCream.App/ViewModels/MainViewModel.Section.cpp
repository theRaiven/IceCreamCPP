#include "MainViewModel.h"
#include "MainViewModel.Detail.h"

#include "../../IceCream.Core/Services/Sections/MeshSectionCalculator.h"
#include <cmath>
#include <utility>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	using namespace MainViewModelDetail;

	Plane3D MainViewModel::CreateSectionPlane(bool surface) const
	{
		// Поворачиваем плоскость XY вокруг её начала по глобальным осям X, Y, Z.
		const double k = std::acos(-1.0) / 180.0;
		const double x = sectionRotation_.X * k;
		const double y = sectionRotation_.Y * k;
		const double z = sectionRotation_.Z * k;
		const Vector3D normal{
			std::cos(z) * std::sin(y) * std::cos(x) + std::sin(z) * std::sin(x),
			std::sin(z) * std::sin(y) * std::cos(x) - std::cos(z) * std::sin(x),
			std::cos(y) * std::cos(x) };
		const auto inverse = glm::transpose(!surface || dependentAxis_ == 2 ? glm::dmat3(1) : dependentAxis_ == 0 ? glm::dmat3(0, 1, 0, 0, 0, 1, 1, 0, 0) : glm::dmat3(0, 0, 1, 1, 0, 0, 0, 1, 0));
		const auto o = inverse * glm::dvec3(sectionPosition_.X, sectionPosition_.Y, sectionPosition_.Z);
		const auto n = inverse * glm::dvec3(normal.X, normal.Y, normal.Z);
		return Plane3D({ o.x,o.y,o.z }, { n.x,n.y,n.z });
	}

	void MainViewModel::RecalculateSection()
	{
		auto plane = CreateSectionPlane(heightField_);
		auto section = MeshSectionCalculator().Calculate(body_.Mesh(), plane);
		auto area = TrySectionArea(section);
		std::vector<SectionContour> join;
		if (joinDisk_)
		{
			join = MeshSectionCalculator().Calculate(*joinDisk_, plane).Contours();
		}
		sectionPlane_ = plane; section_ = std::move(section); sectionArea_ = area.value_or(unavailable);
		sectionAreaAvailable_ = area.has_value(); joinInSection_ = std::move(join);
	}

	void MainViewModel::SetSectionPosition(int axis, double value)
	{
		const auto previous = sectionPosition_;
		if (axis < 0 || axis > 2 || !std::isfinite(value) || std::abs(value) > SectionPositionLimit)
		{
			throw std::out_of_range("Положение плоскости должно быть от −1000 до 1000.");
		}

		if (axis == 0)
		{
			sectionPosition_.X = value;
		}

		if (axis == 1)
		{
			sectionPosition_.Y = value;
		}

		if (axis == 2)
		{
			sectionPosition_.Z = value;
		}

		try
		{
			RecalculateSection();
		}
		catch (...)
		{
			sectionPosition_ = previous;
			throw;
		}
	}

	void MainViewModel::SetSectionPose(Point3D position, Vector3D rotation)
	{
		for (double value : {position.X, position.Y, position.Z})
		{
			if (!std::isfinite(value) || std::abs(value) > SectionPositionLimit)
			{
				throw std::out_of_range("Положение плоскости должно быть от −1000 до 1000.");
			}
		}
		for (double value : {rotation.X, rotation.Y, rotation.Z})
		{
			if (!std::isfinite(value) || std::abs(value) > 180)
			{
				throw std::out_of_range("Угол поворота плоскости должен быть от −180 до 180 градусов.");
			}
		}
		const auto oldPosition = sectionPosition_;
		const auto oldRotation = sectionRotation_;
		sectionPosition_ = position; sectionRotation_ = rotation;
		try
		{
			RecalculateSection();
		}
		catch (...)
		{
			sectionPosition_ = oldPosition;
			sectionRotation_ = oldRotation;
			throw;
		}
	}

	void MainViewModel::SetSectionRotation(int axis, double degrees)
	{
		const auto previous = sectionRotation_;
		if (axis < 0 || axis > 2 || !std::isfinite(degrees))
		{
			throw std::invalid_argument("Некорректная ось или угол поворота плоскости.");
		}

		degrees = std::remainder(degrees, 360.0);

		if (axis == 0)
		{
			sectionRotation_.X = degrees;
		}

		if (axis == 1)
		{
			sectionRotation_.Y = degrees;
		}

		if (axis == 2)
		{
			sectionRotation_.Z = degrees;
		}

		try
		{
			RecalculateSection();
		}
		catch (...)
		{
			sectionRotation_ = previous;
			throw;
		}
	}

	void MainViewModel::SetSectionPreset(int normalAxis)
	{
		const auto previous = sectionRotation_;
		if (normalAxis < 0 || normalAxis > 2)
		{
			throw std::out_of_range("Номер оси сечения должен быть от 0 до 2.");
		}

		sectionRotation_ = {};

		if (normalAxis == 0)
		{
			sectionRotation_.Y = 90;
		}

		if (normalAxis == 1)
		{
			sectionRotation_.X = -90;
		}

		try
		{
			RecalculateSection();
		}
		catch (...)
		{
			sectionRotation_ = previous;
			throw;
		}
	}
}
