#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "cdu_selection.hpp"
#include "qcode.hpp"
#include "targetver.hpp"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace nwk {

	enum class LCR : uint32_t;

	class Gui final {
	public:
		Gui();
		~Gui();
		Gui(const Gui& v) = delete;
		auto operator=(const Gui& v) -> Gui& = delete;
		Gui(const Gui&& v) = delete;
		auto operator=(const Gui&& v) -> Gui& = delete;
		auto paintWindow(HDC hdc) -> void;
		auto changeCdu() -> void;

		auto setSIOCStatus(const bool connected) noexcept -> void;
		auto setNumberOfPSXseeconVars(const uint32_t num) noexcept -> void;

		auto setCdu(const bool onoff) -> void;
		auto setCduBlankWrite(LCR screen, bool blank) -> void;
		auto setCduLine(Qcode code, std::string value, bool isTextLine) -> void;
		auto areThereCduChanges() -> void;

		auto setPSXStatus(const bool connected) noexcept -> void;
		auto setPSXVersion(std::string const& version) -> void;

		static constexpr int32_t kRowHeight{ 28 };
		static constexpr int32_t x1{ 5 };
		static constexpr auto kColGray{ RGB(160, 160, 160) };
		static constexpr auto kColWhite{ RGB(255, 255, 255) };
		static constexpr auto kColBlack{ RGB(0, 0, 0) };
		static constexpr auto kColBlue{ RGB(153, 204, 255) };
		static constexpr auto kColRed{ RGB(255, 0, 0) };
		static constexpr auto kColYellow{ RGB(255, 255, 0) };
		static constexpr auto kColGreen{ RGB(50, 205, 50) };
		const int32_t kWindowWidth, kWindowMiddle, kWindowHeight;
		const int32_t x3, x2, x4;

		[[nodiscard]] auto initInstance(const HINSTANCE hInstance, WCHAR const* szTitle) -> bool;
		auto saveWindowPos() -> void;
		auto redrawWindow() noexcept -> void;
		auto getMainWindow() const noexcept -> HWND;

		auto paintInfoMessageLine() -> void;
		auto paintErrorMessageLine() -> void;

		auto error(std::string_view message) -> void;
		auto line(std::string_view message) -> void;
		auto clearMessage() -> void;
		static auto userClosedApp() -> void;

	private:
		// Construct the screen strings before allocating GDI handles.
		cdu::Screen cduScreen_;

		static constexpr int32_t kTitleBarHeight{ 40 };
		static constexpr int32_t kvo{ 7 };

		auto prePaintWindow(const HDC hdc) -> void;
		auto paintMessageLine() -> void;

		auto fillMiddleBorderLeft(HBRUSH color) const noexcept -> void;
		auto fillMiddleBorderRight(HBRUSH color) const noexcept -> void;
		auto myTextOut(const int32_t x, const int32_t y, std::string const& s, COLORREF color) const -> void;
		auto myTextOut(const int32_t x, const int32_t y, std::string const& s, const bool black = true) const -> void;  // otherwise gray
		using TwoPoints = std::array<POINT, 2>;

		const RECT r_header_, r_config_, r_data_, r_msgs_, r_middle_border_left_block_, r_middle_border_right_block_;
		const HBRUSH kRedBrush_, kBlueBrush_, kBlackBrush_, kGreenBrush_;
		const HPEN kWhitePen_;
		const TwoPoints p_config_, p_data_up_;

		const int32_t y1{ r_config_.bottom + kvo };
		const int32_t y2{ y1 + kRowHeight };
		const int32_t y3{ y2 + kRowHeight };

		std::mutex l_msgs_mutex_;
		std::string info_message_{};
		std::string error_message_{};
		HDC hdc_ = nullptr;
		HWND main_window_ = nullptr;
		std::atomic<bool> initialised_ = false;

		static auto checkAndCorrectXY(const int32_t x, const int32_t y) -> void;

		class CduDrawState;
		auto paintCdu(HDC hdc) -> void;
		auto writePSX() -> void;
		auto selectFont(const bool big) noexcept -> void;  // true = big, false = small
		auto myTextOutCh(CduDrawState& state, const int32_t x, CONST int32_t y, const char c, const char color) -> void;
		auto writeCduLine(CduDrawState& state, const uint32_t i, const cdu::ScreenLine& line) -> void;
		auto writeCduScreen(CduDrawState& state) -> void;
		auto upgrade() -> bool;
		auto upgrade2() -> void;
		auto updateScreen(CduDrawState& state) -> void;
		auto writePort(const int32_t x, const int32_t y) const -> void;
		RECT r_cdu_;
		uint32_t numofvars_{ 0 };
		int32_t CDULineDistance_{ 0 };
		bool cduActive_{ false };
		HFONT hFontSmall_ = nullptr;
		HFONT hFontLarge_ = nullptr;
		bool SIOC_status_ = false;
		int32_t fonttype_{ -1 };  // -1 = default, 0 = small, 1 = big
		std::mutex mutex_;
		std::mutex mutex2_;
		std::vector<cdu::LineUpdate> updates_;
		std::vector<cdu::LineUpdate> updating_;
		COLORREF cdu_green_;
		COLORREF lcd_cdu_amber_{ RGB(255, 0, 255) };
		COLORREF lcd_cdu_blue_{ RGB(0, 0, 255) };
		COLORREF lcd_cdu_cyan_{ RGB(0, 255, 255) };
		COLORREF lcd_cdu_green_{ RGB(0, 255, 0) };
		COLORREF lcd_cdu_magenta_{ RGB(255, 0, 255) };
		COLORREF lcd_cdu_gray_{ RGB(128, 128, 128) };

		bool PSX_status_ = false;
		std::string PSX_version_;
		cdu::Selection cduSelection_;
	};

} // namespace nwk

