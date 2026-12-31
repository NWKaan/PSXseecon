//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
//
#include "stdafx.hpp"
#include "frompsxclient.hpp"
#include "gui.hpp"
#include "main.hpp"
#include "readcfg.hpp"
#include "vars.hpp"

#include <iterator>
#include <utility>

namespace nwk {
	using namespace std::literals;

	class Gui::CduDrawState {
	public:
		explicit CduDrawState(HDC dc) noexcept : dc_{dc} {}

		[[nodiscard]] auto dc() const noexcept -> HDC { return dc_; }

		auto selectFont(HFONT font) noexcept -> void {
			if (font && font != font_) {
				if (const auto previous = SelectObject(dc_, font); previous && previous != HGDI_ERROR) {
					font_ = font;
				}
			}
		}

		auto setTextColor(COLORREF color) noexcept -> void {
			if (color != textColor_ && SetTextColor(dc_, color) != CLR_INVALID) {
				textColor_ = color;
			}
		}

		auto setBackgroundColor(COLORREF color) noexcept -> void {
			if (color != backgroundColor_ && SetBkColor(dc_, color) != CLR_INVALID) {
				backgroundColor_ = color;
			}
		}

		auto setBackgroundMode(int mode) noexcept -> void {
			if (mode != backgroundMode_ && SetBkMode(dc_, mode) != 0) {
				backgroundMode_ = mode;
			}
		}

	private:
		const HDC dc_;
		HFONT font_ = nullptr;
		COLORREF textColor_{ CLR_INVALID };
		COLORREF backgroundColor_{ CLR_INVALID };
		int backgroundMode_{ 0 };
	};

	auto Gui::paintCdu(HDC hdc) -> void {
		applyCduUpdates();
		FillRect(hdc, &r_cdu_, kBlackBrush_);
		if (!cduScreen_.blanked()) {
			CduDrawState state(hdc);
			state.setBackgroundColor(kColBlack);
			state.setBackgroundMode(OPAQUE);
			state.setTextColor(cdu_green_);
			writeCduScreen(state);
		}
	}

	auto Gui::myTextOutCh(CduDrawState& state, const int32_t x, CONST int32_t y, const char c, const char color) -> void {
		const auto byte = static_cast<unsigned char>(c);
		if (byte > 0x7f) {
			g_log.line(std::string_view{&c, 1});
			g_log.line("myTextOutCh utf8_to_wide: invalid UTF-8");
			return;
		}
		const auto glyph = static_cast<wchar_t>(byte);
		if (*g_CfgLCDCdu) {
			auto RGB{ kColWhite };
			if (color != ' ') {
				switch (color) {
					case 'a':
						RGB = lcd_cdu_amber_;
						break;
					case 'b':
						RGB = lcd_cdu_blue_;
						break;
					case 'c':
						RGB = lcd_cdu_cyan_;
						break;
					case 'g':
						RGB = lcd_cdu_green_;
						break;
					case 'm':
						RGB = lcd_cdu_magenta_;
						break;
					case 'r':
						RGB = kColRed;
						break;
						//case 'w':
						//  RGB = lcd_cdu_white_;
						//  break;
						//case 'y':
						//  RGB = lcd_cdu_white_;
						//  break;
					default:
						break;
				}
				state.setTextColor(RGB);
			}
			state.setBackgroundColor(color == 'y' ? lcd_cdu_gray_ : kColBlack);
		}
		state.setBackgroundMode(OPAQUE);
		TextOutW(state.dc(), x, y, &glyph, 1);
		if (*g_CfgCduBold) {
			// emulate BOLD by re-printing to the right and up:
			state.setBackgroundMode((c == ' ') ? OPAQUE : TRANSPARENT);  // spaces always OPAQUE so it will erase previous char completely
			TextOutW(state.dc(), x + 1, y, &glyph, 1);
			TextOutW(state.dc(), x, y + 1, &glyph, 1);
		}
	}

	auto Gui::setCdu(const bool onoff) -> void {
		if (onoff != cduActive_) {
			CfgInt l_cduX{ "MAIN_CDU_WINDOW_X"s, 400 , -30'000, 30'000 };
			CfgInt l_cduY{ "MAIN_CDU_WINDOW_Y"s, 20 , -30'000, 30'000 };
			if (onoff) {
				saveWindowPos();
				// set CDU window at its place
				l_cduX.readValue();
				l_cduY.readValue();
				r_cdu_ = { 0, 0, static_cast<LONG>(*g_CfgPSXseeconAsCduWindowWidth), static_cast<LONG>(*g_CfgPSXseeconAsCduWindowHeight) };
				SetWindowPos(main_window_, nullptr, *l_cduX, *l_cduY, *g_CfgPSXseeconAsCduWindowWidth, *g_CfgPSXseeconAsCduWindowHeight, SWP_SHOWWINDOW);
				CDULineDistance_ = *g_CfgCduScreenHeight / static_cast<int32_t>(cdu::kScreenRows);
				cdu_green_ = RGB(*g_CfgCduColorR, *g_CfgCduColorG, *g_CfgCduColorB);
				// Note FW_BOLD has no effect on Aerowinx fonts...ANTIALIASED_QUALITY has...
				hFontSmall_ = CreateFont(-*g_CfgFontSize, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, TEXT("AEROWINX MCDU SMALL"));
				hFontLarge_ = CreateFont(-*g_CfgFontSize, 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, TEXT("AEROWINX MCDU LARGE"));
				if (!hFontSmall_) {
					g_log.line("? hFontSmall_ == NULL"s);
				}
				if (!hFontLarge_) {
					g_log.line("? hFontLarge_  == NULL"s);
				}
				cduScreen_.resetDisplay(*g_CfgLCDCdu);
				if (!*g_CfgCduBorder) {
					SetWindowLongPtr(main_window_, GWL_STYLE, GetWindowLongPtr(main_window_, GWL_STYLE) & ~(WS_BORDER | WS_DLGFRAME | WS_THICKFRAME));
				}
				g_log.line(g_ProductName + " window changed into CDU screen."s);
				cduActive_ = true;
			} else {
				RECT r;
				GetWindowRect(main_window_, &r);
				l_cduX.setValue(r.left);
				l_cduY.setValue(r.top);
				cduActive_ = false;
				SetWindowPos(main_window_, nullptr, *g_CfgkWindowX, *g_CfgkWindowY, kWindowWidth, kWindowHeight, SWP_SHOWWINDOW);
				g_log.line(g_ProductName + " window back to normal."s);
			}
			requestRepaint();
		}
	}

	auto Gui::applyCduUpdates() -> void {
		std::vector<cdu::LineUpdate> ready;
		{
			const std::lock_guard lock(cduUpdatesMutex_);
			ready.swap(updatesReadyToPaint_);
		}
		for (auto& update : ready) {
			if (cduScreen_.apply(std::move(update), *g_CfgLCDCdu).redraw == cdu::Redraw::blank) {
				g_log.line("BLANK screen");
			}
		}
	}

	auto Gui::changeCdu() -> void {
		const std::lock_guard lock(cduUpdatesMutex_);
		if (g_CfgCduScreen) {
			const auto panel = *g_CfgCduLScreen ? LCR::left : (*g_CfgCduCScreen ? LCR::center : LCR::right);
			cduSelection_.select(static_cast<size_t>(panel), g_str, *g_CfgLCDCdu, updates_);
		}
	}

	auto Gui::setCduBlankWrite(LCR screen, bool blank) -> void {
		const std::lock_guard lock(cduUpdatesMutex_);
		cduSelection_.setBlanked(static_cast<size_t>(screen), blank, updates_);
	}

	auto Gui::setCduLine(Qcode code, std::string value, bool isTextLine) -> void {
		const std::lock_guard lock(cduUpdatesMutex_);
		cduSelection_.setLine(code, std::move(value), isTextLine, g_str, updates_);
	}

	auto Gui::requestCduRepaint() -> void {
		{
			const std::lock_guard lock(cduUpdatesMutex_);
			if (updates_.empty()) {
				return;
			}
			if (updatesReadyToPaint_.empty()) {
				updatesReadyToPaint_.swap(updates_);
			} else {
				// WM_PAINT can combine repaint requests from several processing ticks.
				updatesReadyToPaint_.insert(updatesReadyToPaint_.end(),
					std::make_move_iterator(updates_.begin()), std::make_move_iterator(updates_.end()));
				updates_.clear();
			}
		}
		requestRepaint();
	}

	auto Gui::writeCduLine(CduDrawState& state, const uint32_t i, const cdu::ScreenLine& line) -> void {
		static const auto kCharWidth{ *g_CfgCduScreenWidth / static_cast<int32_t>(cdu::kScreenColumns) };
		const auto verticalpos{ (static_cast<int32_t>(i) * CDULineDistance_) + *g_CfgCduScreenY };
		auto x{ *g_CfgCduScreenX };
		for (auto ii{ 0U }; ii < cdu::kScreenColumns; ++ii) {
			const char c{ line.text.at(ii) };
			const char cc{ line.color.empty() ? 'w' : line.color.at(ii) };
			const auto font{ ('+' == line.text.at(ii + cdu::kScreenColumns)) };
			state.selectFont(font ? hFontLarge_ : hFontSmall_);
			myTextOutCh(state, x, verticalpos + (!font ? *g_CfgSmallFontYOffset : 0), c, cc);
			x += kCharWidth;
		}
	}

	auto Gui::writeCduScreen(CduDrawState& state) -> void {
		for (auto i{ 0U }; i < cdu::kScreenRows; i++) {
			const auto& line = cduScreen_.line(i);
			writeCduLine(state, i, line);
		}
	}
}
