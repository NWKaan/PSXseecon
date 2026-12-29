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

	Gui::Gui()
		:
		GuiBase(720, 2, 3, 0),
		r_cdu_({ 0, 0, 0, 0 }),
		cdu_screen_line_(),
		previous_cdu_screen_line_(),
		cdu_screen_color_(),
		previous_cdu_screen_color_(),
		cdu_green_{ RGB(50, 205, 50) } {
		initialised_.store(true, std::memory_order_relaxed);
	}

	Gui::~Gui() {
		main_window_ = nullptr;
		hdc_ = nullptr;
		if (hFontSmall_) {
			DeleteObject(hFontSmall_);
		}
		if (hFontLarge_) {
			DeleteObject(hFontLarge_);
		}
	}

	auto Gui::paintWindow(HDC hdc) -> void {
		const static std::string kHostaddressStr{ "hostaddress:"s };

		hdc_ = hdc;
		if (cduActive_) {
			CduDrawState state(hdc);
			state.setBackgroundColor(kColBlack);
			state.setBackgroundMode(OPAQUE);
			state.setTextColor(cdu_green_);
			const auto restoreBackground = gsl::finally([&] { state.setBackgroundColor(kColBlack); });
			fonttype_ = -1;
			updateScreen(state);
		} else {
			prePaintWindow(hdc);

			// SIOC related stuff
			myTextOut(x3 + kRowHeight, static_cast<int32_t>(r_config_.top) + 7, "SIOC"s, SIOC_status_ ? kColGreen : kColYellow);
			if (g_siocparameters) {
				myTextOut(x3 + kRowHeight, r_config_.top + kRowHeight + kvo, (*g_siocparameters).configfile.value_, kColWhite);
			} else {
				myTextOut(x3 + kRowHeight, r_config_.top + kRowHeight + kvo, "?", kColWhite);
			}
			myTextOut(x3 + kRowHeight, y1, kHostaddressStr);
			if (g_siocparameters) {
				if ((*g_siocparameters).hostaddress.isSet_) {
					myTextOut(x4, y1, (*g_siocparameters).hostaddress.value_);
				}
			}
			writePort(x3 + kRowHeight, y2);
			if (g_siocparameters) {
				if ((*g_siocparameters).hostaddress.isSet_) {
					if ((*g_siocparameters).port.isSet_) {
						myTextOut(x4, y2, std::format("{}", (*g_siocparameters).port.value_));
					}
				}
			}
			myTextOut(x3 + kRowHeight, y3, "# variables:"s, kColBlack);
			if (numofvars_ > 0) {
				myTextOut(x4, y3, std::format("{}", numofvars_), kColBlack);
			}
			fillMiddleBorderRight(SIOC_status_ ? kGreenBrush_ : kRedBrush_);

			// PSX related stuff
			writePSX();
			myTextOut(x1, y1, kHostaddressStr);
			myTextOut(x2, y1, *g_CfgPSXHostAddress);
			writePort(x1, y2);
			myTextOut(x2, y2, "10747"s);

			fillMiddleBorderLeft(PSX_status_ ? kGreenBrush_ : kRedBrush_);

			paintMessageLine();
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
		TextOutW(hdc_, x, y, &glyph, 1);
		if (*g_CfgCduBold) {
			// emulate BOLD by re-printing to the right and up:
			state.setBackgroundMode((c == ' ') ? OPAQUE : TRANSPARENT);  // spaces always OPAQUE so it will erase previous char completely
			TextOutW(hdc_, x + 1, y, &glyph, 1);
			TextOutW(hdc_, x, y + 1, &glyph, 1);
		}
	}

	auto Gui::writePSX() -> void {
		myTextOut(x1, r_config_.top + kvo, "PSX"s, PSX_status_ ? kColGreen : kColYellow);
		myTextOut(x1, r_config_.top + kRowHeight + kvo, PSX_version_, kColWhite);
	}

	auto Gui::setSIOCStatus(const bool connected) noexcept -> void {
		SIOC_status_ = connected;
		redrawWindow();
	}

	auto Gui::setNumberOfPSXseeconVars(const uint32_t num) noexcept -> void {
		numofvars_ = num;
		redrawWindow();
	}

	auto Gui::setPSXVersion(std::string const& version) -> void {
		PSX_version_ = version;
		redrawWindow();
	}

	auto Gui::setSimVersion(std::string const& s) -> void {
		Sim_version_ = s;
		redrawWindow();
	}

	auto Gui::setPSXStatus(const bool connected) noexcept -> void {
		PSX_status_ = connected;
		redrawWindow();
	}

	auto Gui::writePort(const int32_t x, const int32_t y) const -> void {
		myTextOut(x, y, "port:"s);
	}

	auto lf_CoordinateNotFound(std::string const& what, int32_t def) {
		return what + std::format(" not found, default {} is taken.", def);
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
				CDULineDistance_ = *g_CfgCduScreenHeight / static_cast<int32_t>(kCDULines);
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
				for (auto& line : cdu_screen_line_) {
					line = kBlankCduLine;
				}
				if (*g_CfgLCDCdu) {
					for (auto& line : cdu_screen_color_) {
						line.clear();
					}
				}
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

	auto Gui::fill(CduLine& cduline) -> void {
		if (cduline.num < kCDULines) {   // old green cdu line or NG text version
			auto& text = cdu_screen_line_.at(cduline.num);
			text = std::move(cduline.text);
			if (*g_CfgLCDCdu) {
				previous_cdu_screen_line_.at(cduline.num) = text;
				cdu_screen_color_.at(cduline.num) = previous_cdu_screen_color_.at(cduline.num);
			}
		} else {  // must be NG color version
			const auto i{ cduline.num - kCDULines };
			auto& color = cdu_screen_color_.at(i);
			color = std::move(cduline.color);
			previous_cdu_screen_color_.at(i) = color;
			cdu_screen_line_.at(i) = previous_cdu_screen_line_.at(i);
		}
	}

	// the next two functions work on updating_ protected by mutex2

	auto Gui::updateScreen(CduDrawState& state) -> void {
		const std::lock_guard mut(mutex2_);
		if (updating_.empty()) {  // caused by windows paint message window due to resizing/repositioning, and some more ...?
			if (blanked_) {
#ifdef TRACE_CDU
				g_log.line("Paint blank screen");
#endif
				FillRect(hdc_, &r_cdu_, kBlackBrush_);  // repeat
			} else {
#ifdef TRACE_CDU
				g_log.line("Paint WriteCduScreen");
#endif
				writeCduScreen(state);
			}
		} else {
			for (auto& cduline : updating_) {
				if (kBlankScreen == cduline.num) {
					g_log.line("BLANK screen");
					blanked_ = true;
					FillRect(hdc_, &r_cdu_, kBlackBrush_);
				} else if (kWriteScreen == cduline.num) {
#ifdef TRACE_CDU
					g_log.line("WriteCduScreen");
#endif
					blanked_ = false;
					writeCduScreen(state);
				} else if (blanked_) {
					// fill while blanked
					fill(cduline);
				} else {
					const auto i{ (*g_CfgLCDCdu && cduline.num >= kCDULines) ? cduline.num - kCDULines : cduline.num };
					cdu_screen_line_.at(i) = kBlankCduLine;  // clean the line first
					if (*g_CfgLCDCdu) {
						cdu_screen_color_.at(i).clear();
					}
					writeCduLine(state, i);
					fill(cduline);
#ifdef TRACE_CDU
					const bool isTextUpdate = cduline.num < kCDULines;
					const auto& text = isTextUpdate ? cdu_screen_line_.at(i) : cduline.text;
					const auto& color = isTextUpdate ? cduline.color : cdu_screen_color_.at(i);
					g_log.line(std::format("WriteCduLINE {}={}, colors:{}", cduline.num, text, color));
#endif
					writeCduLine(state, i);
				}
			}
			updating_.clear();
		}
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
			updates_.emplace_back(CduLine{ .num = kBlankScreen, .text{""}, .color{""} });
			for (auto i{ 0U }; i < kCDULines; ++i) {
				updates_.emplace_back(CduLine{ .num = i, .text{composeCduScreenLine(g_str[
				  static_cast<size_t>(static_cast<uint32_t>(*g_CfgCduLScreen ? Qcode::Qs62 : (*g_CfgCduCScreen ? Qcode::Qs76 : Qcode::Qs90))) + static_cast<size_t>(i)], i)},
				  .color{*g_CfgLCDCdu ? "" :
				  Gui::composeCduColorLine(g_str[
				  static_cast<size_t>(static_cast<uint32_t>(*g_CfgCduLScreen ? Qcode::Qs500 : (*g_CfgCduCScreen ? Qcode::Qs514 : Qcode::Qs528))) + static_cast<size_t>(i)])} });
			}
			updates_.emplace_back(CduLine{ .num = blank ? kBlankScreen : kWriteScreen, .text{""}, .color{""} });
		}
	}

	auto Gui::setCduBlankWrite(LCR screen, bool blank) -> void {
		const std::lock_guard mut(mutex_);
		cduBlank_[static_cast<size_t>(screen)] = blank;
		updates_.emplace_back(CduLine{ .num = blank ? kBlankScreen : kWriteScreen, .text{""}, .color{""} });
	}

	auto Gui::setCduTextLine(const uint32_t linenumber, std::string s) -> void {
		CduLine update{ .num = linenumber, .text{composeCduScreenLine(std::move(s), linenumber)}, .color{} };
		const std::lock_guard mut(mutex_);
		updates_.push_back(std::move(update));
	}

	auto Gui::setCduColorLine(const uint32_t linenumber, std::string s) -> void {
		CduLine update{ .num = linenumber + kCDULines, .text{}, .color{composeCduColorLine(std::move(s))} };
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

	auto Gui::writeCduLine(CduDrawState& state, const uint32_t i) -> void {
		static const auto kCharWidth{ *g_CfgCduScreenWidth / static_cast<int32_t>(kCDUNumScreenChars) };
		const auto& l{ cdu_screen_line_.at(i) };
		const auto& lc{ cdu_screen_color_.at(i) };
		const auto verticalpos{ (static_cast<int32_t>(i) * CDULineDistance_) + *g_CfgCduScreenY };
		auto x{ *g_CfgCduScreenX };
		for (auto ii{ 0U }; ii < kCDUNumScreenChars; ++ii) {
			const char c{ l.at(ii) };
			const char cc{ lc.empty() ? 'w' : lc.at(ii) };
			const auto font{ ('+' == l.at(static_cast<size_t>(ii) + static_cast<size_t>(kCDUNumScreenChars))) };
			selectFont(font);
			myTextOutCh(state, x, verticalpos + (!font ? *g_CfgSmallFontYOffset : 0), c, cc);
			x += kCharWidth;
		}
	}

	auto Gui::writeCduScreen(CduDrawState& state) -> void {
		for (auto i{ 0U }; i < kCDULines; i++) {
#ifdef TRACE_CDU
			g_log.line("WriteCduScreen line " + std::format("{}", i) + cdu_screen_line_.at(i) + ", colors: "s + cdu_screen_color_.at(i));
#endif
			writeCduLine(state, i);
		}
	}

	auto Gui::composeCduScreenLine(std::string l, const int32_t i) -> std::string {
		const bool big_all{ 0 == (i % 2U) || 13U == i};
		if (l.empty()) {
			l = kBlankCduLine;
		} else if (l.length() < kCDUNumScreenChars) {
			// scratchpad, add spaces
			const uint32_t n{ kCDUNumScreenChars - static_cast<uint32_t>(l.length()) };
			for (auto ii{ 0U }; ii < n; ++ii) {
				l.push_back('_');
			}
			l.append(kCDUNumScreenChars, '+');
		} else if (l.length() == kCDUNumScreenChars) {
			l.append(kCDUNumScreenChars, big_all ? '+' : '-');
		} else if (l.length() < (2 * kCDUNumScreenChars)) {
			// repeat last char up to the end
			const char c{ l.back() };
			const uint32_t n{ (2 * kCDUNumScreenChars) - static_cast<uint32_t>(l.length()) };
			for (auto iii{ 0U }; iii < n; ++iii) {
				l.push_back(c);
			}
		}
		for (auto ii{ 0U }; ii < kCDUNumScreenChars; ++ii) {
			const char c{l.at(ii)};
			if ('_' == c) {
				l.at(ii) = ' ';      // space
			} else if ('b' == c) {  // box
				l.at(ii) = 'c';
			} else if ('t' == c) {  // triangle
				l.at(ii) = 'n';
			} else if ('u' == c) {  // up arrow
				l.at(ii) = '^';
			} else if ('l' == c) {  // left arrow
				l.at(ii) = '_';
			} else if ('r' == c) {  // right arrow
				l.at(ii) = 'e';
			} else if ('o' == c) {  // degree
				l.at(ii) = 'b';
			}                           // d = down arrow = d 
		}
		return l;
	}

	auto Gui::composeCduColorLine(std::string l) -> std::string {
		if (!l.empty()) {
			if (l.length() < kCDUNumScreenChars) {
				const auto lastchar{ l.back() };
				const uint32_t n{ kCDUNumScreenChars - static_cast<uint32_t>(l.length()) };
				for (auto ii{ 0U }; ii < n; ++ii) {
					l.push_back(lastchar);
				}
			}
		}
		return l;
	}
}
