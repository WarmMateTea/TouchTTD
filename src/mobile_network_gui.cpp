/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/**
 * @file mobile_network_gui.cpp Multiplayer in the mobile layout: choosing a company, the chat button and the chat
 * sheet (round 5 design, batch 13, §15.3).
 */

#include "stdafx.h"
#include "mobile_network_gui.h"
#include "mobile_gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "command_func.h"
#include "company_base.h"
#include "company_cmd.h"
#include "company_func.h"
#include "company_gui.h"
#include "strings_func.h"
#include "gfx_func.h"
#include "zoom_func.h"
#include "querystring_gui.h"
#include "network/network.h"
#include "network/network_base.h"
#include "network/network_func.h"
#include "network/core/config.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "widgets/mobile_widget.h"

#include "table/strings.h"
#include "table/sprites.h"

#include "safeguards.h"

static constexpr int CHOICE_ROW = 48; ///< Height of a company row, in GUI pixels at 1x.
static constexpr size_t MAX_CHAT_LINES = 200; ///< Chat lines kept for the chat sheet.

/** A line of the chat sheet. */
struct MobileChatLine {
	std::string text; ///< The message, as the game formatted it.
	ExtendedTextColour colour; ///< Its colour.
};

static std::deque<MobileChatLine> _mobile_chat; ///< The chat, oldest first.
static uint _mobile_chat_unread = 0; ///< Lines added while the chat sheet was closed.

/* --- A refused join --- */

/**
 * Would the server let us into this company? Servers refuse silently when the company keeps an allow list of player
 * keys and ours isn't on it; the allow list is part of the company, so the client can tell beforehand.
 * @param company The company.
 * @return \c true when the server will move us.
 */
static bool CanJoinCompany(CompanyID company)
{
	if (_network_server) return true;
	const Company *c = Company::GetIfValid(company);
	if (c == nullptr || c->allow_any) return true;
	const NetworkClientInfo *ci = NetworkClientInfo::GetByClientID(_network_own_client_id);
	return ci != nullptr && c->allow_list.Contains(ci->public_key);
}

/** "Can't join <company>": watch or start a new company; Back returns to the company list (round 6 §2.2). */
struct MobileJoinRefusedWindow : Window {
	CompanyID company; ///< The company that refused.

	MobileJoinRefusedWindow(WindowDesc &desc, CompanyID company) : Window(desc), company(company)
	{
		this->InitNested(1);
	}

	void FindWindowPlacementAndResize([[maybe_unused]] int def_width, [[maybe_unused]] int def_height, [[maybe_unused]] bool allow_resize) override
	{
		/* As a confirmation: centred and at most 320 wide in landscape, along the bottom of the map in portrait. */
		Rect map = GetMobileVisibleMapRect();
		int margin = ScaleGUITrad(8);
		bool landscape = IsMobileLandscapeLayout();
		int width = landscape ? std::min(ScaleGUITrad(320), map.Width() - 2 * margin) : map.Width() - 2 * margin;
		ResizeWindow(this, std::max(0, width - this->width), 0, false);
		this->left = landscape ? CentreBounds(map.left, map.right + 1, this->width) : map.left + margin;
		this->top = landscape ? CentreBounds(map.top, map.bottom + 1, this->height) : map.bottom + 1 - margin - this->height;
		this->SetDirty();
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget == WID_MJR_CAPTION) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		/* Wrapped to the width the window will get. */
		if (widget == WID_MJR_TEXT) size.height = GetStringHeight(GetString(STR_MOBILE_MP_JOIN_REFUSED_TEXT), std::max<uint>(size.width, ScaleGUITrad(280)));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MJR_CAPTION) DrawMobileTitle(r, GetString(STR_MOBILE_MP_JOIN_REFUSED_TITLE, this->company));
		if (widget == WID_MJR_TEXT) DrawStringMultiLine(r, GetString(STR_MOBILE_MP_JOIN_REFUSED_TEXT), TextColour::Black, {AlignmentH::Start, AlignmentV::Top});
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MJR_WATCH:
				/* Spectate, if we're in a company now; and leave the company list. */
				if (_local_company != COMPANY_SPECTATOR) NetworkClientRequestMove(COMPANY_SPECTATOR);
				CloseWindowById(WindowClass::MobileCompanyChoice, 0);
				this->Close();
				break;
			case WID_MJR_NEW:
				Command<Commands::CompanyControl>::Post(CompanyCtrlAction::New, CompanyID::Invalid(), CompanyRemoveReason::None, _network_own_client_id);
				CloseWindowById(WindowClass::MobileCompanyChoice, 0);
				this->Close();
				break;
		}
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_join_refused_widgets = {
	NWidget(WWT_PANEL, Colours::Grey, WID_MJR_CAPTION), SetMinimalSize(0, 32), SetFill(1, 0), SetResize(1, 0), EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_VERTICAL), SetPIP(0, 10, 0), SetPadding(10),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_MJR_TEXT), SetMinimalSize(200, 12), SetFill(1, 0), SetResize(1, 0),
			NWidget(NWID_HORIZONTAL), SetPIP(0, 4, 0),
				NWidget(NWID_SPACER), SetFill(1, 0), SetResize(1, 0),
				NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MJR_WATCH), SetMinimalSize(100, 40), SetStringTip(STR_MOBILE_MP_WATCH),
				NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MJR_NEW), SetMinimalSize(130, 40), SetStringTip(STR_MOBILE_MP_NEW_COMPANY_VERB),
			EndContainer(),
		EndContainer(),
	EndContainer(),
};

/* The confirmation's class: Back closes it, as any confirmation. */
static WindowDesc _mobile_join_refused_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::ConfirmPopupQuery, WindowClass::None,
	{},
	_nested_mobile_join_refused_widgets
);

/* --- Choosing a company --- */

/** Join a company, start a new one, or spectate (§15.3). */
struct MobileCompanyChoiceWindow : Window {
	/** What a row does. */
	struct Row {
		CompanyID company; ///< The company to join, or COMPANY_SPECTATOR.
		bool new_company; ///< Start a new company.
	};
	std::vector<Row> rows; ///< The rows: companies, New company, Spectate.

	MobileCompanyChoiceWindow(WindowDesc &desc) : Window(desc)
	{
		this->BuildList();
		this->InitNested(0);
	}

	void BuildList()
	{
		this->rows.clear();
		for (const Company *c : Company::Iterate()) this->rows.push_back({c->index, false});
		this->rows.push_back({COMPANY_SPECTATOR, true});
		this->rows.push_back({COMPANY_SPECTATOR, false});
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MCC_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		if (widget == WID_MCC_LIST) {
			fill.height = resize.height = 1;
			size.height = 3 * ScaleGUITrad(CHOICE_ROW);
		}
	}

	/**
	 * Number of players in a company.
	 * @param company The company.
	 * @return The clients playing it.
	 */
	static uint CountPlayers(CompanyID company)
	{
		uint n = 0;
		for (const NetworkClientInfo *ci : NetworkClientInfo::Iterate()) {
			if (ci->client_playas == company) n++;
		}
		return n;
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MCC_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_MP_CHOOSE_COMPANY));
			return;
		}
		if (widget != WID_MCC_LIST) return;
		bool rtl = _current_text_dir == TD_RTL;
		int line = GetCharacterHeight(FontSize::Normal);
		int row = ScaleGUITrad(CHOICE_ROW);
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		Dimension icon = GetSpriteSize(SPR_COMPANY_ICON);
		for (const Row &rw : this->rows) {
			if (tr.top + row > r.bottom) break;
			Rect rr = tr.WithHeight(row);
			Rect text = rr.Indent(icon.width + WidgetDimensions::scaled.hsep_wide, rtl);
			if (rw.company != COMPANY_SPECTATOR) {
				DrawCompanyIcon(rw.company, rtl ? rr.right - icon.width + 1 : rr.left, CentreBounds(rr.top, rr.bottom, icon.height));
				int y = CentreBounds(rr.top, rr.bottom, 2 * line);
				bool own = rw.company == _local_company;
				DrawString(text.left, text.right, y, GetString(own ? STR_MOBILE_COMPANIES_YOU : STR_COMPANY_NAME, rw.company), TextColour::Black);
				DrawString(text.left, text.right, y + line, GetString(STR_MOBILE_MP_PLAYERS, CountPlayers(rw.company)), TextColour::Black);
			} else {
				DrawString(text.left, text.right, CentreBounds(rr.top, rr.bottom, line), rw.new_company ? STR_MOBILE_MP_NEW_COMPANY : STR_MOBILE_MP_SPECTATE, TextColour::Black);
			}
			GfxFillRect(r.left, rr.bottom, r.right, rr.bottom, GetColourGradient(Colours::Grey, Shade::Dark));
			tr.top += row;
		}
	}

	void OnClick(Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MCC_CLOSE) {
			this->Close();
			return;
		}
		if (widget != WID_MCC_LIST) return;
		const NWidgetBase *nwid = this->GetWidget<NWidgetBase>(WID_MCC_LIST);
		int index = (pt.y - nwid->pos_y - WidgetDimensions::scaled.framerect.top) / ScaleGUITrad(CHOICE_ROW);
		if (index < 0 || index >= static_cast<int>(this->rows.size())) return;
		const Row rw = this->rows[index];
		if (rw.new_company) {
			Command<Commands::CompanyControl>::Post(CompanyCtrlAction::New, CompanyID::Invalid(), CompanyRemoveReason::None, _network_own_client_id);
		} else if (rw.company != _local_company && !CanJoinCompany(rw.company)) {
			/* Asking would be refused without a word: say so, and offer the other ways in. */
			CloseWindowByClass(WindowClass::ConfirmPopupQuery);
			new MobileJoinRefusedWindow(_mobile_join_refused_desc, rw.company);
			return;
		} else if (rw.company != _local_company) {
			if (_network_server) {
				NetworkServerDoMove(ClientID::Server, rw.company);
				MarkWholeScreenDirty();
			} else {
				NetworkClientRequestMove(rw.company);
			}
		}
		this->Close();
	}

	const IntervalTimer<TimerWindow> refresh = {std::chrono::seconds(1), [this](auto) {
		this->BuildList();
		this->SetDirty();
	}};
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_company_choice_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MCC_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCC_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, WID_MCC_LIST), SetFill(1, 1), SetResize(1, 1), EndContainer(),
};

static WindowDesc _mobile_company_choice_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileCompanyChoice, WindowClass::None,
	{},
	_nested_mobile_company_choice_widgets
);

/** Show the company choice in the sheet slot. */
void ShowMobileCompanyChoice()
{
	if (!_networking) return;
	CloseWindowById(WindowClass::MobileCompanyChoice, 0);
	MobileShowInSheet(new MobileCompanyChoiceWindow(_mobile_company_choice_desc));
}

/* --- Chat sheet --- */

/** The chat: messages, newest at the bottom, a text box and Send (§15.3). */
struct MobileChatWindow : Window {
	QueryString message; ///< The message being typed.
	Scrollbar *vscroll = nullptr;

	MobileChatWindow(WindowDesc &desc) : Window(desc), message(NETWORK_CHAT_LENGTH)
	{
		this->CreateNestedTree();
		this->vscroll = this->GetScrollbar(WID_MCH_SCROLL);
		this->FinishInitNested(0);
		this->querystrings[WID_MCH_TEXT] = &this->message;
		this->message.cancel_button = QueryString::ACTION_CLEAR;
		this->message.ok_button = WID_MCH_SEND;
		_mobile_chat_unread = 0;
		SetWindowDirty(WindowClass::MobileChatButton, 0);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, Dimension &fill, Dimension &resize) override
	{
		if (widget == WID_MCH_TITLE) size.height = std::max<uint>(size.height, GetCharacterHeight(FontSize::Normal));
		if (widget == WID_MCH_TEXT) size.height = std::max<uint>(size.height, ScaleGUITrad(40));
		if (widget == WID_MCH_LIST) {
			fill.height = resize.height = 1;
			size.height = 4 * GetCharacterHeight(FontSize::Normal);
		}
	}

	/** @return Width the lines wrap to. */
	int GetTextWidth() const
	{
		return static_cast<int>(this->GetWidget<NWidgetBase>(WID_MCH_LIST)->current_x) - WidgetDimensions::scaled.framerect.Horizontal() - 2 * ScaleGUITrad(MOBILE_TEXT_INSET);
	}

	/** The list scrolls by pixel and starts at the bottom (the newest line). */
	void UpdateScroll(bool to_bottom)
	{
		int width = std::max(1, this->GetTextWidth());
		int height = 0;
		for (const MobileChatLine &l : _mobile_chat) height += GetStringHeight(l.text, width);
		this->vscroll->SetCount(height);
		this->vscroll->SetStepSize(GetCharacterHeight(FontSize::Normal));
		if (to_bottom) this->vscroll->SetPosition(std::max(0, height - static_cast<int>(this->vscroll->GetCapacity())));
	}

	void OnResize() override
	{
		this->vscroll->SetCapacityFromWidget(this, WID_MCH_LIST);
		this->UpdateScroll(true);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MCH_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_MP_CHAT));
			return;
		}
		if (widget != WID_MCH_LIST) return;
		Rect tr = r.Shrink(WidgetDimensions::scaled.framerect).Shrink(ScaleGUITrad(MOBILE_TEXT_INSET), 0);
		if (_mobile_chat.empty()) {
			DrawString(tr, STR_MOBILE_MP_CHAT_EMPTY, TextColour::Black);
			return;
		}
		DrawPixelInfo dpi;
		if (!FillDrawPixelInfo(&dpi, tr)) return;
		AutoRestoreBackup dpi_backup(_cur_dpi, &dpi);
		int y = -this->vscroll->GetPosition();
		int width = tr.Width();
		for (const MobileChatLine &l : _mobile_chat) {
			int h = GetStringHeight(l.text, width);
			/* Black on the sheet: the game's chat colours are light, for the map; colours inside the text still apply. */
			if (y + h > 0 && y < tr.Height()) DrawStringMultiLine(0, width - 1, y, y + h, l.text, TextColour::Black);
			y += h;
		}
	}

	/** Send the typed message to everyone. */
	void Send()
	{
		std::string text{this->message.text.GetText()};
		if (text.empty()) return;
		if (_network_server) {
			NetworkServerSendChat(NetworkAction::ChatBroadcast, NetworkChatDestinationType::Broadcast, 0, text, ClientID::Server);
		} else {
			NetworkClientSendChat(NetworkAction::ChatBroadcast, NetworkChatDestinationType::Broadcast, 0, text);
		}
		this->message.text.DeleteAll();
		this->SetWidgetDirty(WID_MCH_TEXT);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		switch (widget) {
			case WID_MCH_CLOSE: this->Close(); break;
			case WID_MCH_SEND: this->Send(); break;
			case WID_MCH_COMPANIES: ShowMobileCompanyChoice(); break;
		}
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		/* A new line: seen, since the sheet is open. */
		_mobile_chat_unread = 0;
		this->UpdateScroll(true);
		this->SetDirty();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_chat_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MCH_TITLE), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), EndContainer(),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCH_COMPANIES), SetMinimalSize(110, 40), SetStringTip(STR_MOBILE_MP_COMPANIES, STR_MOBILE_MP_COMPANIES_TOOLTIP),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCH_CLOSE), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_CROSS, STR_TOOLTIP_CLOSE_WINDOW),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_MCH_LIST), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_MCH_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_MCH_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey),
		NWidget(NWID_HORIZONTAL), SetPadding(4), SetPIP(0, 4, 0),
			NWidget(WWT_EDITBOX, Colours::Grey, WID_MCH_TEXT), SetMinimalSize(0, 40), SetFill(1, 0), SetResize(1, 0), SetStringTip(STR_MOBILE_MP_CHAT, STR_MOBILE_MP_CHAT_TEXT_TOOLTIP),
			NWidget(WWT_PUSHTXTBTN, Colours::Green, WID_MCH_SEND), SetMinimalSize(80, 40), SetStringTip(STR_MOBILE_MP_SEND, STR_MOBILE_MP_SEND),
		EndContainer(),
	EndContainer(),
};

static WindowDesc _mobile_chat_desc(
	WindowPosition::Manual, {}, 300, 300,
	WindowClass::MobileChat, WindowClass::None,
	{},
	_nested_mobile_chat_widgets
);

/** Open the chat sheet, or close it when it is open. */
void ToggleMobileChat()
{
	if (Window *w = FindWindowById(WindowClass::MobileChat, 0); w != nullptr) {
		w->Close();
		return;
	}
	MobileShowInSheet(new MobileChatWindow(_mobile_chat_desc));
}

/* --- Chat button --- */

/** The chat button beside the status pill while online: "Chat", or "Chat 3" with unread lines. */
struct MobileChatButtonWindow : Window {
	MobileChatButtonWindow(WindowDesc &desc) : Window(desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		/* The unread count in the label, "Chat 3" (round 6 design §1.3): the base set's chat sprite is a dash on a phone. */
		if (widget == WID_MCB_BUTTON) return _mobile_chat_unread == 0 ? GetString(STR_MOBILE_MP_CHAT) : GetString(STR_MOBILE_MP_CHAT_UNREAD, std::min<uint>(_mobile_chat_unread, 99));
		return this->Window::GetWidgetString(widget, stringid);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		/* Wide enough for "Chat 99", so the button doesn't change size as messages come in. */
		if (widget == WID_MCB_BUTTON) size.width = std::max(size.width, GetStringBoundingBox(GetString(STR_MOBILE_MP_CHAT_UNREAD, 99)).width + padding.width);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_MCB_BUTTON) ToggleMobileChat();
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_chat_button_widgets = {
	NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_MCB_BUTTON), SetMinimalSize(40, 40), SetStringTip(STR_MOBILE_MP_CHAT, STR_MOBILE_MP_CHAT_TOOLTIP),
};

static WindowDesc _mobile_chat_button_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileChatButton, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose},
	_nested_mobile_chat_button_widgets
);

/** Show the chat button while online, hide it otherwise; called with the other shell windows. */
void UpdateMobileChatButton()
{
	bool want = IsMobileLayout() && _networking && _game_mode == GameMode::Normal;
	Window *w = FindWindowById(WindowClass::MobileChatButton, 0);
	if (want && w == nullptr) new MobileChatButtonWindow(_mobile_chat_button_desc);
	if (!want && w != nullptr) w->Close();
}

/**
 * Keep a chat line for the chat sheet (the game also shows it over the map).
 * @param colour Its colour.
 * @param message The line.
 */
void MobileAddChatMessage(ExtendedTextColour colour, const std::string &message)
{
	_mobile_chat.push_back({message, colour});
	if (_mobile_chat.size() > MAX_CHAT_LINES) _mobile_chat.pop_front();
	if (FindWindowById(WindowClass::MobileChat, 0) == nullptr) _mobile_chat_unread++;
	InvalidateWindowData(WindowClass::MobileChat, 0);
	SetWindowDirty(WindowClass::MobileChatButton, 0);
}

/** Forget the chat (a new connection). */
void MobileClearChat()
{
	_mobile_chat.clear();
	_mobile_chat_unread = 0;
}
