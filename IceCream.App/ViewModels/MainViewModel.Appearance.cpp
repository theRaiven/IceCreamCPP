#include "MainViewModel.h"

#include <cmath>

using namespace IceCream::Core::Services;
using namespace IceCream::Core::Models;
using namespace IceCream::Core::Geometry;

namespace IceCream::App::ViewModels
{
	// свет
	void MainViewModel::SetLighting(const Views::Graphics::LightingSettings& lighting)
	{
		lighting_ = lighting;
	}

	void MainViewModel::SetAppearance(const AppearanceSettings& settings)
	{
		if (settings.CoordinateSize < 12 || settings.CoordinateSize>36 || settings.HintSize < 10 || settings.HintSize>24 ||
            settings.TextSize < AppearanceSettings::MinTextSize || settings.TextSize > AppearanceSettings::MaxTextSize)
		{
			throw std::out_of_range("Размер текста выходит за допустимые пределы.");
		}
		for (auto color : settings.Colors)
		{
			for (int i = 0; i < 4; ++i)
			{
				if (!std::isfinite(color[i]) || color[i] < 0 || color[i]>1)
				{
					throw std::invalid_argument("Компоненты цвета должны быть конечными числами от 0 до 1.");
				}
			}
		}
		appearance_ = settings;
	}
}
