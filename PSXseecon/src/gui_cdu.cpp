//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
//
#include "stdafx.hpp"

namespace nwk {
	using namespace std::literals;

	class Gui::CduDrawState {
	public:
		explicit CduDrawState(HDC dc) noexcept : dc_{dc} {}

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
		COLORREF textColor_{ CLR_INVALID };
		COLORREF backgroundColor_{ CLR_INVALID };
		int backgroundMode_{ 0 };
	};

	auto Gui::paintCdu(HDC hdc) -> void {
		CduDrawState state(hdc);
		state.setBackgroundColor(kColBlack);
		state.setBackgroundMode(OPAQUE);
		state.setTextColor(cdu_green_);
		const auto restoreBackground = gsl::finally([&] { state.setBackgroundColor(kColBlack); });
		fonttype_ = -1;
		updateScreen(state);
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
		TextOutW(hdc_, x, y, &glyph, 1);
		if (*g_CfgCduBold) {
			// emulate BOLD by re-printing to the right and up:
			state.setBackgroundMode((c == ' ') ? OPAQUE : TRANSPARENT);  // spaces always OPAQUE so it will erase previous char completely
			TextOutW(hdc_, x + 1, y, &glyph, 1);
			TextOutW(hdc_, x, y + 1, &glyph, 1);
		}
	}

	auto Gui::setCdu(const bool onoff) -> void {
		if ((onoff && !cduActive_) || (cduActive_ && !onoff)) {
			CfgInt l_cduX{ "MAIN_CDU_WINDOW_X"s, 400 , -30'000, 30'000 };
			CfgInt l_cduY{ "MAIN_CDU_WINDOW_Y"s, 20 , -30'000, 30'000 };
			if (onoff) {
				saveWindowPos();
				// set CDU window at its place
				l_cduX.readValue();
				l_cduY.readValue();
				r_cdu_ = { 0, 0, static_cast<LONG>(*g_CfgPSXseeconAsCduWindowWidth), static_cast<LONG>(*g_CfgPSXseeconAsCduWindowHeight) };
				SetWindowPos(main_window_, nullptr, *l_cduX, *l_cduY, *g_CfgPSXseeconAsCduWindowWidth, *g_CfgPSXseeconAsCduWindowHeight, SWP_SHOWWINDOW);
				FillRect(hdc_, &r_cdu_, kBlackBrush_);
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
			redrawWindow();
		}
	}

	auto Gui::selectFont(const bool big) noexcept -> void {  // true = big, false = small
		if (big) {
			if (2L != fonttype_) {
				if (const auto h0{static_cast<HFONT>(SelectObject(hdc_, hFontLarge_))}; h0 && HGDI_ERROR != h0) {
					fonttype_ = 2L;
				}
			}
		} else {
			if (1 != fonttype_) {
				if (const auto h0{static_cast<HFONT>(SelectObject(hdc_, hFontSmall_))}; h0 && HGDI_ERROR != h0) {
					fonttype_ = 1;
				}
			}
		}
	}

	// The next two functions work on updating_, protected by mutex2_.

	auto Gui::updateScreen(CduDrawState& state) -> void {
		const std::lock_guard mut(mutex2_);
		if (updating_.empty()) {  // A repaint with no updates, such as after moving the window.
			if (cduScreen_.blanked()) {
#ifdef TRACE_CDU
				g_log.line("Paint blank screen");
#endif
				FillRect(hdc_, &r_cdu_, kBlackBrush_);
			} else {
#ifdef TRACE_CDU
				g_log.line("Paint WriteCduScreen");
#endif
				writeCduScreen(state);
			}
			return;
		}

		for (auto& update : updating_) {
			const auto change = cduScreen_.apply(std::move(update), *g_CfgLCDCdu);
			switch (change.redraw) {
			case cdu::Redraw::none:
				break;
			case cdu::Redraw::blank:
				g_log.line("BLANK screen");
				FillRect(hdc_, &r_cdu_, kBlackBrush_);
				break;
			case cdu::Redraw::full:
#ifdef TRACE_CDU
				g_log.line("WriteCduScreen");
#endif
				writeCduScreen(state);
				break;
			case cdu::Redraw::line: {
				const auto& line = cduScreen_.line(change.row);
				writeCduLine(state, change.row, cduScreen_.blankLine());
#ifdef TRACE_CDU
				const bool isTextUpdate = update.num < cdu::kScreenRows;
				const auto& text = isTextUpdate ? line.text : update.text;
				const auto& color = isTextUpdate ? update.color : line.color;
				g_log.line(std::format("WriteCduLINE {}={}, colors:{}", update.num, text, color));
#endif
				writeCduLine(state, change.row, line);
				break;
			}
			}
		}
		updating_.clear();
	}

	auto Gui::upgrade2() -> void {
		const std::lock_guard mut(mutex2_);
		updating_.swap(updates_);
		updates_.clear();
	}

	//
	// The next 4 functions work on the same variable updates_, so  it is being protected by a mutex
	//

	auto Gui::changeCdu() -> void {
		const std::lock_guard mut(mutex_);
		if (cduActive_) {
			const auto screen = *g_CfgCduLScreen ? LCR::left : (*g_CfgCduCScreen ? LCR::center : LCR::right);
			const bool blank = cduBlank_[static_cast<size_t>(screen)];
			updates_.clear();
			updates_.emplace_back(cdu::LineUpdate{ .num = cdu::kBlankScreen, .text{""}, .color{""} });
			for (auto i{ 0U }; i < cdu::kScreenRows; ++i) {
				updates_.emplace_back(cdu::LineUpdate{ .num = i, .text{cdu::composeScreenLine(g_str[
				  static_cast<size_t>(static_cast<uint32_t>(*g_CfgCduLScreen ? Qcode::Qs62 : (*g_CfgCduCScreen ? Qcode::Qs76 : Qcode::Qs90))) + static_cast<size_t>(i)], i)},
				  .color{*g_CfgLCDCdu ? "" :
				  cdu::composeColorLine(g_str[
				  static_cast<size_t>(static_cast<uint32_t>(*g_CfgCduLScreen ? Qcode::Qs500 : (*g_CfgCduCScreen ? Qcode::Qs514 : Qcode::Qs528))) + static_cast<size_t>(i)])} });
			}
			updates_.emplace_back(cdu::LineUpdate{ .num = blank ? cdu::kBlankScreen : cdu::kWriteScreen, .text{""}, .color{""} });
		}
	}

	auto Gui::setCduBlankWrite(LCR screen, bool blank) -> void {
		const std::lock_guard mut(mutex_);
		cduBlank_[static_cast<size_t>(screen)] = blank;
		updates_.emplace_back(cdu::LineUpdate{ .num = blank ? cdu::kBlankScreen : cdu::kWriteScreen, .text{""}, .color{""} });
	}

	auto Gui::setCduTextLine(const uint32_t linenumber, std::string s) -> void {
		cdu::LineUpdate update{ .num = linenumber, .text{cdu::composeScreenLine(std::move(s), linenumber)}, .color{} };
		const std::lock_guard mut(mutex_);
		updates_.push_back(std::move(update));
	}

	auto Gui::setCduColorLine(const uint32_t linenumber, std::string s) -> void {
		cdu::LineUpdate update{ .num = linenumber + cdu::kScreenRows, .text{}, .color{cdu::composeColorLine(std::move(s))} };
		const std::lock_guard mut(mutex_);
		updates_.push_back(std::move(update));
	}

	auto Gui::upgrade() -> bool {
		bool res{ false };
		const std::lock_guard mut(mutex_);
		if (!updates_.empty()) {
			upgrade2();
			res = true;
		}
		return res;
	}

	//
	// End of mutex use
	//

	auto Gui::areThereCduChanges() -> void {
		if (cduActive_) {
			if (upgrade()) {
				redrawWindow();
			}
		}
	}

	auto Gui::writeCduLine(CduDrawState& state, const uint32_t i, const cdu::ScreenLine& line) -> void {
		static const auto kCharWidth{ *g_CfgCduScreenWidth / static_cast<int32_t>(cdu::kScreenColumns) };
		const auto verticalpos{ (static_cast<int32_t>(i) * CDULineDistance_) + *g_CfgCduScreenY };
		auto x{ *g_CfgCduScreenX };
		for (auto ii{ 0U }; ii < cdu::kScreenColumns; ++ii) {
			const char c{ line.text.at(ii) };
			const char cc{ line.color.empty() ? 'w' : line.color.at(ii) };
			const auto font{ ('+' == line.text.at(ii + cdu::kScreenColumns)) };
			selectFont(font);
			myTextOutCh(state, x, verticalpos + (!font ? *g_CfgSmallFontYOffset : 0), c, cc);
			x += kCharWidth;
		}
	}

	auto Gui::writeCduScreen(CduDrawState& state) -> void {
		for (auto i{ 0U }; i < cdu::kScreenRows; i++) {
			const auto& line = cduScreen_.line(i);
#ifdef TRACE_CDU
			g_log.line("WriteCduScreen line " + std::format("{}", i) + line.text + ", colors: "s + line.color);
#endif
			writeCduLine(state, i, line);
		}
	}
}
