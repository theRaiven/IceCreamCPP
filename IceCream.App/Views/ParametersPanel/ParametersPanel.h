#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
// Windows types must be declared before the common-controls headers.
#include <windows.h>

#include "../../ViewModels/MainViewModel.h"
#include "../../../IceCream.Core/Services/SaveData/FigureData.h"
#include <array>
#include <commctrl.h>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace IceCream::App::Views
{
    class ParametersPanel
    {
        ViewModels::MainViewModel* model_ = nullptr;
        std::function<void()> changed_;
        std::function<void()> resetSectionView_;
        std::array<int, 3> sectionSliderRanges_{ { 200,200,200 } };
        void RefreshSectionRanges();
        HWND parent_ = nullptr, panel_ = nullptr, content_ = nullptr;
        HFONT font_ = nullptr, hintFont_ = nullptr, tabFont_ = nullptr;
        HBRUSH background_ = nullptr, fieldBrush_ = nullptr;
        std::vector<HWND> controls_;
        std::vector<HWND> comboBoxes_;
        bool syncing_ = false, panelOpen_ = false;
        int geometryMode_ = 0; // 0: интегралы, 1: неявная поверхность, 2: тело по неравенствам
        bool constraintsOpen_ = false, flashlightSettingsOpen_ = false;
        enum Page { FunctionsPage, SectionPage, LightingPage, AppearancePage, HelpPage, PageCount };
        static constexpr int FirstTabId = 10;
        Page activePage_ = FunctionsPage;
        std::vector<Core::Services::IntegralPart> drafts_;
        void LoadDrafts();
        void StoreDrafts();
        void EstimateBounds();
        void UpdateIntegralPreview(size_t part);
        void IntegralCommand(int id, int notification);
        int scroll_ = 0, contentHeight_ = 0, height_ = 0, width_ = 0;
        int dpi_ = USER_DEFAULT_SCREEN_DPI;
        std::wstring status_;
        int Pixels(int value) const { return MulDiv(value, dpi_, USER_DEFAULT_SCREEN_DPI); }
        int Logical(int pixels) const { return MulDiv(pixels, USER_DEFAULT_SCREEN_DPI, dpi_); }
        void RefreshFonts();
        std::uint64_t revision_ = ~std::uint64_t(0);
        HWND Make(const wchar_t* cls, const wchar_t* text, int id, DWORD style = 0);
        HWND Control(int id) const;
        std::map<HWND, RECT> positions_;
        int viewportWidth_ = -1, viewportHeight_ = -1, viewportTabsWidth_ = -1;
        bool viewportOpen_ = false;
        int fontSize_ = 0, hintFontSize_ = 0, tabFontSize_ = 0;
        std::array<std::optional<double>, 6> pendingSection_{};
        std::array<std::optional<int>, 3> pendingFlashlight_{};
        std::optional<int> pendingHintSize_, pendingCoordinateSize_;
        bool sliderTimer_ = false;
        void QueueSlider(int id, bool finish);
        void FlushSliders();
        void RefreshTextSizes();
        void RefreshFlashlightLabels();
        void FitDropDown(HWND combo);
        void SetText(int id, const wchar_t* value);
        void Layout();
        void Sync();
        void Theme();
        void Notify();
        void ApplyShape();
        void ApplySection();
        void ApplyLighting();
        void EditColor(int role);
        void Scroll(int position);
        double Number(int id) const;
        void SetNumber(int id, double value);
        void SetError(const wchar_t* message);
        void Command(int id, int notification);
        static LRESULT CALLBACK Procedure(HWND, UINT, WPARAM, LPARAM);
        static LRESULT CALLBACK EditProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
        static LRESULT CALLBACK SliderProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
        static LRESULT CALLBACK ComboProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

        void OpenFigure();
        void SaveFigure();
        Core::Services::SaveData::FigureData CaptureFigure();

    public:
        bool IsOpen() const { return panelOpen_; }
        void Initialize(ViewModels::MainViewModel&, std::function<void()>, std::function<void()> resetSectionView);
        void Destroy();
        void SetViewport(int width, int height, int tabsWidth, int dpi);
        void Render(const ViewModels::MainViewModel&);
        bool Editing() const
        {
            return panel_ && (GetFocus() == panel_ || IsChild(panel_, GetFocus()));
        }
    };
} // namespace IceCream::App::Views
