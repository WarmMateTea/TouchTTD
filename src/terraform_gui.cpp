/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file terraform_gui.cpp GUI related to terraforming the map. */

#include "stdafx.h"
#include "core/backup_type.hpp"
#include "clear_map.h"
#include "company_func.h"
#include "company_base.h"
#include "gui.h"
#include "window_gui.h"
#include "window_func.h"
#include "viewport_func.h"
#include "command_func.h"
#include "signs_func.h"
#include "sound_func.h"
#include "base_station_base.h"
#include "textbuf_gui.h"
#include "genworld.h"
#include "tree_map.h"
#include "landscape_type.h"
#include "tilehighlight_func.h"
#include "strings_func.h"
#include "newgrf_object.h"
#include "object.h"
#include "hotkeys.h"
#include "engine_base.h"
#include "terraform_gui.h"
#include "terraform_cmd.h"
#include "zoom_func.h"
#include "rail_cmd.h"
#include "landscape_cmd.h"
#include "terraform_cmd.h"
#include "object_cmd.h"

#include "widgets/terraform_widget.h"
#include "mobile_toolbar.h"
#include "mobile_gui.h"
#include "mobile_terraform.h"
#include "timer/timer.h"
#include "timer/timer_window.h"
#include "mobile_skin.h"

#include "table/strings.h"

#include "safeguards.h"

void CcTerraform(Commands, const CommandCost &result, Money, TileIndex tile)
{
	if (result.Succeeded()) {
		if (_settings_client.sound.confirm) SndPlayTileFx(SND_1F_CONSTRUCTION_OTHER, tile);
	} else {
		SetRedErrorSquare(tile);
	}
}


/**
 * Scenario editor command that generates desert areas.
 * @param end The end tile of the map drag.
 * @param start The start tile of the map drag.
 */
static void GenerateDesertArea(TileIndex end, TileIndex start)
{
	if (_game_mode != GameMode::Editor) return;

	Backup<bool> old_generating_world(_generating_world, true);

	TileArea ta(start, end);
	for (TileIndex tile : ta) {
		SetTropicZone(tile, (IsCtrlPressed()) ? TropicZone::Normal : TropicZone::Desert);
		Command<Commands::LandscapeClear>::Post(tile);
		MarkTileDirtyByTile(tile);
	}
	old_generating_world.Restore();
	InvalidateWindowClassesData(WindowClass::TownView, 0);
}

/**
 * Scenario editor command that generates rocky areas.
 * @param end The end tile of the map drag.
 * @param start The start tile of the map drag.
 * @param remove If true, remove rocks instead of placing them.
 */
static void PlaceRockyArea(TileIndex end, TileIndex start, bool remove)
{
	if (_game_mode != GameMode::Editor) return;

	bool success = false;
	TileArea ta(start, end);

	for (TileIndex tile : ta) {
		switch (GetTileType(tile)) {
			case TileType::Trees:
				if (GetTreeGround(tile) == TreeGround::Shore) continue;
				if (!remove) {
					MakeClear(tile, ClearGround::Rocks, 3);
				}
				break;

			case TileType::Clear:
				if (remove) {
					if (GetClearGround(tile) == ClearGround::Rocks) {
						MakeClear(tile, ClearGround::Grass, 3);
					}
				} else {
					MakeClear(tile, ClearGround::Rocks, 3);
				}
				break;

			case TileType::Water:
				if (remove) {
					switch (GetWaterTileType(tile)) {
						case WaterTileType::ClearRocks: SetWaterTileType(tile, WaterTileType::Clear); break;
						case WaterTileType::CoastRocks: SetWaterTileType(tile, WaterTileType::Coast); break;
						default: continue;
					}
				} else {
					switch (GetWaterTileType(tile)) {
						case WaterTileType::Clear:
							if (GetTileSlope(tile) != SLOPE_FLAT) continue;
							SetWaterTileType(tile, WaterTileType::ClearRocks);
							break;

						case WaterTileType::Coast: SetWaterTileType(tile, WaterTileType::CoastRocks); break;
						default: continue;
					}
				}
				break;

			default:
				continue;
		}
		MarkTileDirtyByTile(tile);
		success = true;
	}

	if (success && _settings_client.sound.confirm) SndPlayTileFx(SND_1F_CONSTRUCTION_OTHER, end);
}

/**
 * Scenario editor command that generates rough land areas.
 * @param end The end tile of the map drag.
 * @param start The start tile of the map drag.
 * @param remove If true, remove rough areas instead of placing them.
 */
static void PlaceRoughGround(TileIndex end, TileIndex start, bool remove)
{
	if (_game_mode != GameMode::Editor) return;

	bool success = false;
	TileArea ta(start, end);

	for (TileIndex tile : ta) {
		switch (GetTileType(tile)) {
			case TileType::Trees: {
				/* Preserve snowline density underneath trees, so the tile loop
				 * doesn't have to come back and fix it later. */
				uint density = GetTreeDensity(tile);
				if (remove) {
					switch (GetTreeGround(tile)) {
						case TreeGround::Rough:
							SetTreeGroundDensity(tile, TreeGround::Grass, density);
							break;
						case TreeGround::RoughSnow:
							SetTreeGroundDensity(tile, TreeGround::SnowOrDesert, density);
							break;
						default:
							continue;
					}
				} else {
					switch (GetTreeGround(tile)) {
						case TreeGround::Grass:
							SetTreeGroundDensity(tile, TreeGround::Rough, density);
							break;
						case TreeGround::SnowOrDesert:
							SetTreeGroundDensity(tile, TreeGround::RoughSnow, density);
							break;
						default:
							continue;
					}
				}
				break;
			}

			case TileType::Clear:
				if (remove) {
					if (GetClearGround(tile) == ClearGround::Rough) {
						SetClearGroundDensity(tile, ClearGround::Grass, 3);
					} else {
						continue;
					}
				} else {
					SetClearGroundDensity(tile, ClearGround::Rough, 3);
				}
				break;

			default:
				continue;
		}
		MarkTileDirtyByTile(tile);
		success = true;
	}

	if (success && _settings_client.sound.confirm) SndPlayTileFx(SND_1F_CONSTRUCTION_OTHER, end);
}

/**
 * A central place to handle all X_AND_Y dragged GUI functions.
 * @param proc       Procedure related to the dragging
 * @param start_tile Begin of the dragging
 * @param end_tile   End of the dragging
 * @return Returns true if the action was found and handled, and false otherwise. This
 * allows for additional implements that are more local. For example X_Y drag
 * of convertrail which belongs in rail_gui.cpp and not terraform_gui.cpp
 */
bool GUIPlaceProcDragXY(ViewportDragDropSelectionProcess proc, TileIndex start_tile, TileIndex end_tile)
{
	if (!_settings_game.construction.freeform_edges) {
		/* When end_tile is TileType::Void, the error tile will not be visible to the
		 * user. This happens when terraforming at the southern border. */
		if (TileX(end_tile) == Map::MaxX()) end_tile += TileDiffXY(-1, 0);
		if (TileY(end_tile) == Map::MaxY()) end_tile += TileDiffXY(0, -1);
	}

	switch (proc) {
		case DDSP_DEMOLISH_AREA:
			Command<Commands::ClearArea>::Post(STR_ERROR_CAN_T_CLEAR_THIS_AREA, CcPlaySound_EXPLOSION, end_tile, start_tile, IsCtrlPressed());
			break;
		case DDSP_RAISE_AND_LEVEL_AREA:
			Command<Commands::LevelLand>::Post(STR_ERROR_CAN_T_RAISE_LAND_HERE, CcTerraform, end_tile, start_tile, IsCtrlPressed(), LevelMode::Raise);
			break;
		case DDSP_LOWER_AND_LEVEL_AREA:
			Command<Commands::LevelLand>::Post(STR_ERROR_CAN_T_LOWER_LAND_HERE, CcTerraform, end_tile, start_tile, IsCtrlPressed(), LevelMode::Lower);
			break;
		case DDSP_LEVEL_AREA:
			Command<Commands::LevelLand>::Post(STR_ERROR_CAN_T_LEVEL_LAND_HERE, CcTerraform, end_tile, start_tile, IsCtrlPressed(), LevelMode::Level);
			break;
		case DDSP_CREATE_ROCKS:
			PlaceRockyArea(end_tile, start_tile, IsCtrlPressed());
			break;
		case DDSP_CREATE_ROUGH:
			PlaceRoughGround(end_tile, start_tile, IsCtrlPressed());
			break;
		case DDSP_CREATE_DESERT:
			GenerateDesertArea(end_tile, start_tile);
			break;
		default:
			return false;
	}

	return true;
}

/**
 * Start a drag for demolishing an area.
 * @param tile Position of one corner.
 */
void PlaceProc_DemolishArea(TileIndex tile)
{
	VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_DEMOLISH_AREA);
}

/** Terra form toolbar managing class. */
struct TerraformToolbarWindow : Window {
	WidgetID last_user_action = INVALID_WIDGET; ///< Last started user action.

	TerraformToolbarWindow(WindowDesc &desc, WindowNumber window_number) : Window(desc)
	{
		/* This is needed as we like to have the tree available on OnInit. */
		this->CreateNestedTree();
		this->FinishInitNested(window_number);
	}

	void OnInit() override
	{
		/* Don't show the place object button when there are no objects to place. */
		NWidgetStacked *show_object = this->GetWidget<NWidgetStacked>(WID_TT_SHOW_PLACE_OBJECT);
		show_object->SetDisplayedPlane(ObjectClass::GetUIClassCount() != 0 ? 0 : SZSP_NONE);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget < WID_TT_BUTTONS_START) return;

		switch (widget) {
			case WID_TT_LOWER_LAND: // Lower land button
				HandlePlacePushButton(this, WID_TT_LOWER_LAND, ANIMCURSOR_LOWERLAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_TT_RAISE_LAND: // Raise land button
				HandlePlacePushButton(this, WID_TT_RAISE_LAND, ANIMCURSOR_RAISELAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_TT_LEVEL_LAND: // Level land button
				HandlePlacePushButton(this, WID_TT_LEVEL_LAND, SPR_CURSOR_LEVEL_LAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_TT_DEMOLISH: // Demolish aka dynamite button
				HandlePlacePushButton(this, WID_TT_DEMOLISH, ANIMCURSOR_DEMOLISH, HT_RECT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_TT_BUY_LAND: // Buy land button
				HandlePlacePushButton(this, WID_TT_BUY_LAND, SPR_CURSOR_BUY_LAND, HT_RECT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_TT_PLANT_TREES: // Plant trees button
				ShowBuildTreesToolbar();
				break;

			case WID_TT_PLACE_SIGN: // Place sign button
				HandlePlacePushButton(this, WID_TT_PLACE_SIGN, SPR_CURSOR_SIGN, HT_RECT);
				this->last_user_action = widget;
				break;

			case WID_TT_PLACE_OBJECT: // Place object button
				ShowBuildObjectPicker();
				break;

			default: NOT_REACHED();
		}
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		switch (this->last_user_action) {
			case WID_TT_LOWER_LAND: // Lower land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LOWER_AND_LEVEL_AREA);
				break;

			case WID_TT_RAISE_LAND: // Raise land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_RAISE_AND_LEVEL_AREA);
				break;

			case WID_TT_LEVEL_LAND: // Level land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LEVEL_AREA);
				break;

			case WID_TT_DEMOLISH: // Demolish aka dynamite button
				PlaceProc_DemolishArea(tile);
				break;

			case WID_TT_BUY_LAND: // Buy land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_BUILD_OBJECT);
				break;

			case WID_TT_PLACE_SIGN: // Place sign button
				PlaceProc_Sign(tile);
				break;

			default: NOT_REACHED();
		}
	}

	void OnPlaceDrag(ViewportPlaceMethod select_method, [[maybe_unused]] ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt) override
	{
		VpSelectTilesWithMethod(pt.x, pt.y, select_method);
	}

	Point OnInitialPosition([[maybe_unused]] int16_t sm_width, [[maybe_unused]] int16_t sm_height, [[maybe_unused]] int window_number) override
	{
		Point pt = GetToolbarAlignedWindowPosition(sm_width);
		if (FindWindowByClass(WindowClass::BuildToolbar) != nullptr && !_settings_client.gui.link_terraform_toolbar) pt.y += sm_height;

		return pt;
	}

	void OnPlaceMouseUp([[maybe_unused]] ViewportPlaceMethod select_method, ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt, TileIndex start_tile, TileIndex end_tile) override
	{
		if (pt.x != -1) {
			switch (select_proc) {
				default: NOT_REACHED();
				case DDSP_DEMOLISH_AREA:
				case DDSP_RAISE_AND_LEVEL_AREA:
				case DDSP_LOWER_AND_LEVEL_AREA:
				case DDSP_LEVEL_AREA:
					GUIPlaceProcDragXY(select_proc, start_tile, end_tile);
					break;
				case DDSP_BUILD_OBJECT:
					if (!_settings_game.construction.freeform_edges) {
						/* When end_tile is TileType::Void, the error tile will not be visible to the
						 * user. This happens when terraforming at the southern border. */
						if (TileX(end_tile) == Map::MaxX()) end_tile += TileDiffXY(-1, 0);
						if (TileY(end_tile) == Map::MaxY()) end_tile += TileDiffXY(0, -1);
					}
					Command<Commands::BuildObjectArea>::Post(STR_ERROR_CAN_T_PURCHASE_THIS_LAND, CcPlaySound_CONSTRUCTION_RAIL,
						end_tile, start_tile, OBJECT_OWNED_LAND, 0, IsCtrlPressed());
					break;
			}
		}
	}

	void OnPlaceObjectAbort() override
	{
		this->RaiseButtons();
	}

	/**
	 * Handler for global hotkeys of the TerraformToolbarWindow.
	 * @param hotkey Hotkey
	 * @return EventState::Handled if hotkey was accepted.
	 */
	static EventState TerraformToolbarGlobalHotkeys(int hotkey)
	{
		if (_game_mode != GameMode::Normal) return EventState::NotHandled;
		Window *w = ShowTerraformToolbar(nullptr);
		if (w == nullptr) return EventState::NotHandled;
		return w->OnHotkey(hotkey);
	}

	static inline HotkeyList hotkeys{"terraform", {
		Hotkey('Q' | WKC_GLOBAL_HOTKEY, "lower", WID_TT_LOWER_LAND),
		Hotkey('W' | WKC_GLOBAL_HOTKEY, "raise", WID_TT_RAISE_LAND),
		Hotkey('E' | WKC_GLOBAL_HOTKEY, "level", WID_TT_LEVEL_LAND),
		Hotkey('D' | WKC_GLOBAL_HOTKEY, "dynamite", WID_TT_DEMOLISH),
		Hotkey('U', "buyland", WID_TT_BUY_LAND),
		Hotkey('I', "trees", WID_TT_PLANT_TREES),
		Hotkey('O', "placesign", WID_TT_PLACE_SIGN),
		Hotkey('P', "placeobject", WID_TT_PLACE_OBJECT),
	}, TerraformToolbarGlobalHotkeys};
};

static void ShowMobileTerraformMoreFlyout(struct MobileTerraformToolbarWindow *toolbar);

/**
 * The landscape toolbar of the mobile layout (round 5 design, 11.1): Shape, Buy land, Demolish and More (round 11
 * design, 1.1). The tools in More stay in the toolbar, hidden, so they can be selected as usual.
 */
struct MobileTerraformToolbarWindow : MobileToolbarWindow {
	/** The tools in More: Corner (the precise tool, round 11 design, 1.5), trees and signs. */
	static constexpr WidgetID more_tools[] = {WID_TT_MOBILE_CORNER, WID_TT_PLANT_TREES, WID_TT_PLACE_SIGN};

	MobileTerraformToolbarWindow(WindowDesc &desc, bool landscape) : MobileToolbarWindow(desc, landscape)
	{
		this->CreateNestedTree();
		this->GetWidget<NWidgetStacked>(WID_TT_SHOW_PLACE_OBJECT)->SetDisplayedPlane(SZSP_NONE);
		this->FinishInitNested(0);
		this->UpdateMobileHint();
		this->UpdateMobileWidgets();
	}

	/**
	 * The icon of a tool, for More's cells.
	 * @param tool The tool.
	 * @return Its sprite.
	 */
	SpriteID GetToolSprite(WidgetID tool) const
	{
		switch (tool) {
			case WID_TT_MOBILE_CORNER: return SPR_IMG_TERRAFORM_UP;
			case WID_TT_RAISE_LAND: return SPR_IMG_TERRAFORM_UP;
			case WID_TT_LOWER_LAND: return SPR_IMG_TERRAFORM_DOWN;
			case WID_TT_PLANT_TREES: return SPR_IMG_PLANTTREES;
			case WID_TT_PLACE_SIGN: return SPR_IMG_SIGN;
			default: return SPR_EMPTY;
		}
	}

	/** @return Whether the selected tool is one of More's. */
	bool IsMoreToolActive() const
	{
		return std::ranges::find(more_tools, this->last_tool) != std::end(more_tools) && this->last_tool != WID_TT_PLANT_TREES && this->IsWidgetLowered(this->last_tool);
	}

	bool IsPickerOpen() const override
	{
		return FindWindowById(WindowClass::BuildTrees, 0) != nullptr || IsMobileShapePickerOpen() || IsMobileBrushPickerOpen();
	}

	bool PickerKeepsTools() const override
	{
		/* Brush's picker is open the whole time Brush is used; More and the other tools stay reachable. */
		return IsMobileBrushPickerOpen();
	}

	StringID GetToolHint() const override
	{
		if (FindWindowById(WindowClass::BuildTrees, 0) != nullptr) return STR_MOBILE_BUILD_HINT_TREES;
		switch (this->last_tool) {
			case WID_TT_MOBILE_SHAPE: return STR_MOBILE_BUILD_HINT_SHAPE;
			case WID_TT_MOBILE_BRUSH: return STR_MOBILE_BUILD_HINT_BRUSH;
			case WID_TT_MOBILE_CORNER: return STR_MOBILE_BUILD_HINT_CORNER;
			case WID_TT_RAISE_LAND: return STR_MOBILE_BUILD_HINT_RAISE;
			case WID_TT_LOWER_LAND: return STR_MOBILE_BUILD_HINT_LOWER;
			case WID_TT_LEVEL_LAND: return STR_MOBILE_BUILD_HINT_LEVEL;
			case WID_TT_DEMOLISH: return STR_MOBILE_BUILD_HINT_DEMOLISH;
			case WID_TT_BUY_LAND: return STR_MOBILE_BUILD_HINT_BUY_LAND;
			case WID_TT_PLACE_SIGN: return STR_MOBILE_BUILD_HINT_SIGN;
			default: return STR_MOBILE_BUILD_HINT_PICK_TOOL;
		}
	}

	WidgetID GetDemolishTool() const override { return WID_TT_DEMOLISH; }

	void Recreate() override
	{
		WidgetID tool = _thd.GetCallbackWnd() == this ? this->last_tool : INVALID_WIDGET;
		this->Close();
		Window *w = ShowTerraformToolbar(nullptr);
		/* Shape is selected when the toolbar opens. */
		if (w != nullptr && tool != INVALID_WIDGET && tool != WID_TT_MOBILE_SHAPE) w->OnClick({0, 0}, tool, 1);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_MTB_STATUS) this->DrawStatus(r);
		if (widget == WID_TT_MOBILE_MORE) {
			/* The tool chosen from More with its name, or "..." and "More" while none is (as the rail toolbar). */
			if (this->IsMoreToolActive()) {
				DrawMobileIconButton(r, this->GetToolSprite(this->last_tool), GetMobileToolLabel(this, this->last_tool), true, false, FontSize::Normal);
			} else {
				DrawMobileMoreButton(r);
			}
		}
	}

	void OnPaint() override
	{
		this->SetWidgetLoweredState(WID_TT_MOBILE_MORE, this->IsMoreToolActive());
		this->DrawWidgets();
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (this->OnMobileClick(widget)) return;
		switch (widget) {
			case WID_TT_MOBILE_SHAPE: HandlePlacePushButton(this, widget, SPR_CURSOR_LEVEL_LAND, HT_RECT); break;
			case WID_TT_MOBILE_CORNER: HandlePlacePushButton(this, widget, ANIMCURSOR_RAISELAND, HT_RECT); break;
			case WID_TT_MOBILE_BRUSH:
				/* Brush paints at once; its picker holds the mode and size (round 11 design, 1.4). */
				if (_pause_mode.Any()) return;
				HandlePlacePushButton(this, widget, ANIMCURSOR_RAISELAND, HT_RECT);
				this->last_tool = widget;
				UpdateMobileBrushPicker(this->IsWidgetLowered(widget));
				this->UpdateMobileHint();
				this->UpdateMobileWidgets();
				return;
			case WID_TT_MOBILE_MORE:
				ShowMobileTerraformMoreFlyout(this);
				return;
			case WID_TT_RAISE_LAND: HandlePlacePushButton(this, widget, ANIMCURSOR_RAISELAND, HT_POINT | HT_DIAGONAL); break;
			case WID_TT_LOWER_LAND: HandlePlacePushButton(this, widget, ANIMCURSOR_LOWERLAND, HT_POINT | HT_DIAGONAL); break;
			case WID_TT_LEVEL_LAND: HandlePlacePushButton(this, widget, SPR_CURSOR_LEVEL_LAND, HT_POINT | HT_DIAGONAL); break;
			case WID_TT_DEMOLISH: HandlePlacePushButton(this, widget, ANIMCURSOR_DEMOLISH, HT_RECT | HT_DIAGONAL); break;
			case WID_TT_BUY_LAND: HandlePlacePushButton(this, widget, SPR_CURSOR_BUY_LAND, HT_RECT | HT_DIAGONAL); break;
			case WID_TT_PLACE_SIGN: HandlePlacePushButton(this, widget, SPR_CURSOR_SIGN, HT_RECT); break;
			case WID_TT_PLANT_TREES:
				/* The tree picker fills the sheet; it places the trees itself. */
				ShowBuildTreesToolbar();
				break;
			default: return;
		}
		if (widget != WID_TT_PLANT_TREES) this->last_tool = widget;
		this->UpdateMobileHint();
		this->UpdateMobileWidgets();
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		switch (this->last_tool) {
			case WID_TT_MOBILE_SHAPE: VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_MOBILE_SHAPE); break;
			case WID_TT_MOBILE_CORNER: MobileCornerSelectTile(this, tile); break;
			case WID_TT_MOBILE_BRUSH:
				/* A touch paints the tile under it; the drag paints each tile it enters. */
				MobileBrushBegin(this, tile);
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_MOBILE_BRUSH);
				break;
			case WID_TT_LOWER_LAND: VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LOWER_AND_LEVEL_AREA); break;
			case WID_TT_RAISE_LAND: VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_RAISE_AND_LEVEL_AREA); break;
			case WID_TT_LEVEL_LAND: VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LEVEL_AREA); break;
			case WID_TT_DEMOLISH: PlaceProc_DemolishArea(tile); break;
			case WID_TT_BUY_LAND: VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_BUILD_OBJECT); break;
			case WID_TT_PLACE_SIGN: PlaceProc_Sign(tile); break;
			default: break;
		}
	}

	void OnPlaceDrag(ViewportPlaceMethod select_method, ViewportDragDropSelectionProcess select_proc, Point pt) override
	{
		if (select_proc == DDSP_MOBILE_BRUSH) {
			if (pt.x != -1) MobileBrushPaint(TileVirtXY(pt.x, pt.y));
			return;
		}
		VpSelectTilesWithMethod(pt.x, pt.y, select_method);
	}

	void OnPlaceMouseUp([[maybe_unused]] ViewportPlaceMethod select_method, ViewportDragDropSelectionProcess select_proc, Point pt, TileIndex start_tile, TileIndex end_tile) override
	{
		if (select_proc == DDSP_MOBILE_BRUSH) {
			MobileBrushEnd();
			return;
		}
		if (pt.x == -1) return;
		switch (select_proc) {
			case DDSP_DEMOLISH_AREA:
			case DDSP_RAISE_AND_LEVEL_AREA:
			case DDSP_LOWER_AND_LEVEL_AREA:
			case DDSP_LEVEL_AREA:
				GUIPlaceProcDragXY(select_proc, start_tile, end_tile);
				break;
			case DDSP_BUILD_OBJECT:
				if (!_settings_game.construction.freeform_edges) {
					if (TileX(end_tile) == Map::MaxX()) end_tile += TileDiffXY(-1, 0);
					if (TileY(end_tile) == Map::MaxY()) end_tile += TileDiffXY(0, -1);
				}
				Command<Commands::BuildObjectArea>::Post(STR_ERROR_CAN_T_PURCHASE_THIS_LAND, CcPlaySound_CONSTRUCTION_RAIL, end_tile, start_tile, OBJECT_OWNED_LAND, 0, false);
				break;
			default: break;
		}
	}

	/** Brush can't be used while paused (round 11 design, 1.4): keep its button and status in step with the game. */
	const IntervalTimer<TimerWindow> pause_watch = {std::chrono::milliseconds(250), [this](auto) {
		bool paused = _pause_mode.Any();
		if (this->IsWidgetDisabled(WID_TT_MOBILE_BRUSH) != (paused && !this->IsWidgetLowered(WID_TT_MOBILE_BRUSH))) {
			this->SetWidgetDisabledState(WID_TT_MOBILE_BRUSH, paused && !this->IsWidgetLowered(WID_TT_MOBILE_BRUSH));
			this->SetWidgetDirty(WID_TT_MOBILE_BRUSH);
		}
		if (this->last_tool == WID_TT_MOBILE_BRUSH && this->IsWidgetLowered(WID_TT_MOBILE_BRUSH)) UpdateMobileBrushStatus();
	}};

	void OnPlaceObjectAbort() override
	{
		UpdateMobileBrushPicker(false);
		MobileCornerEnd();
		this->RaiseButtons();
		this->UpdateMobileHint();
		this->UpdateMobileWidgets();
	}

	void OnInvalidateData([[maybe_unused]] int data = 0, [[maybe_unused]] bool gui_scope = true) override
	{
		if (!gui_scope) return;
		this->UpdateMobileWidgets();
	}
};

/** The tools in More, hidden in the toolbar (#MobileTerraformToolbarWindow). */
#define MOBILE_TERRAFORM_HIDDEN_TOOLS \
	NWidget(NWID_SELECTION, Colours::Invalid, WID_TT_SHOW_PLACE_OBJECT), \
		NWidget(NWID_HORIZONTAL), \
			MOBILE_TOOLBAR_TOOL(WID_TT_MOBILE_CORNER, SPR_IMG_TERRAFORM_UP, STR_MOBILE_TOOL_CORNER_TOOLTIP), \
			MOBILE_TOOLBAR_TOOL(WID_TT_RAISE_LAND, SPR_IMG_TERRAFORM_UP, STR_LANDSCAPING_TOOLTIP_RAISE_A_CORNER_OF_LAND), \
			MOBILE_TOOLBAR_TOOL(WID_TT_LOWER_LAND, SPR_IMG_TERRAFORM_DOWN, STR_LANDSCAPING_TOOLTIP_LOWER_A_CORNER_OF_LAND), \
			MOBILE_TOOLBAR_TOOL(WID_TT_PLANT_TREES, SPR_IMG_PLANTTREES, STR_SCENEDIT_TOOLBAR_PLANT_TREES_TOOLTIP), \
			MOBILE_TOOLBAR_TOOL(WID_TT_PLACE_SIGN, SPR_IMG_SIGN, STR_SCENEDIT_TOOLBAR_PLACE_SIGN_TOOLTIP), \
		EndContainer(), \
	EndContainer()

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_terraform_landscape_widgets = {
	MOBILE_TOOLBAR_LANDSCAPE_BEGIN_PLAIN,
		MOBILE_TOOLBAR_TOOL(WID_TT_MOBILE_SHAPE, SPR_IMG_LEVEL_LAND, STR_MOBILE_TOOL_SHAPE_TOOLTIP),
		MOBILE_TOOLBAR_TOOL(WID_TT_MOBILE_BRUSH, SPR_IMG_TERRAFORM_UP, STR_MOBILE_TOOL_BRUSH_TOOLTIP),
		MOBILE_TOOLBAR_TOOL(WID_TT_BUY_LAND, SPR_IMG_BUY_LAND, STR_LANDSCAPING_TOOLTIP_PURCHASE_LAND),
		MOBILE_TOOLBAR_TOOL(WID_TT_DEMOLISH, SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
		NWidget(WWT_PANEL, Colours::Grey, WID_TT_MOBILE_MORE), SetMinimalSize(46, 56), SetToolTip(STR_MOBILE_LANDSCAPE_MORE_TOOLTIP), EndContainer(),
		MOBILE_TERRAFORM_HIDDEN_TOOLS,
	MOBILE_TOOLBAR_LANDSCAPE_END,
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_terraform_portrait_widgets = {
	MOBILE_TOOLBAR_PORTRAIT_BEGIN_PLAIN,
		MOBILE_TOOLBAR_TOOL(WID_TT_MOBILE_SHAPE, SPR_IMG_LEVEL_LAND, STR_MOBILE_TOOL_SHAPE_TOOLTIP), SetFill(1, 0), SetResize(1, 0),
		MOBILE_TOOLBAR_TOOL(WID_TT_MOBILE_BRUSH, SPR_IMG_TERRAFORM_UP, STR_MOBILE_TOOL_BRUSH_TOOLTIP), SetFill(1, 0), SetResize(1, 0),
		MOBILE_TOOLBAR_TOOL(WID_TT_BUY_LAND, SPR_IMG_BUY_LAND, STR_LANDSCAPING_TOOLTIP_PURCHASE_LAND), SetFill(1, 0), SetResize(1, 0),
		MOBILE_TOOLBAR_TOOL(WID_TT_DEMOLISH, SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PANEL, Colours::Grey, WID_TT_MOBILE_MORE), SetMinimalSize(46, 56), SetFill(1, 0), SetResize(1, 0), SetToolTip(STR_MOBILE_LANDSCAPE_MORE_TOOLTIP), EndContainer(),
		MOBILE_TERRAFORM_HIDDEN_TOOLS,
	MOBILE_TOOLBAR_PORTRAIT_END,
};

static WindowDesc _mobile_terraform_landscape_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::ScenarioGenerateLandscape, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_mobile_terraform_landscape_widgets
);

static WindowDesc _mobile_terraform_portrait_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::ScenarioGenerateLandscape, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_mobile_terraform_portrait_widgets
);

/** The More sheet of the mobile Landscaping toolbar (round 11 design, 1.1), as the rail toolbar's. */
struct MobileTerraformMoreWindow : Window {
	MobileTerraformToolbarWindow *toolbar; ///< The toolbar the tools belong to.

	MobileTerraformMoreWindow(WindowDesc &desc, MobileTerraformToolbarWindow *toolbar) : Window(desc), toolbar(toolbar)
	{
		this->CreateNestedTree();
		size_t tools = std::size(MobileTerraformToolbarWindow::more_tools) + 1; // And "Build something else".
		this->GetWidget<NWidgetStacked>(WID_RMORE_SEL_ROW2)->SetDisplayedPlane(tools > 3 ? 0 : SZSP_HORIZONTAL);
		this->GetWidget<NWidgetStacked>(WID_RMORE_SEL_EXTRA)->SetDisplayedPlane(tools > 6 ? 0 : SZSP_HORIZONTAL);
		this->FinishInitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
		/* More takes the Brush picker's place for as long as it is open. */
		CloseWindowById(WindowClass::MobileBrushPicker, 0);
		PlaceMobileMoreSheet(this, toolbar);
	}

	void Close(int data = 0) override
	{
		this->Window::Close(data);
		/* Closed without picking another tool: Brush is still in use, so its picker comes back. */
		if (IsMobileBrushSelected()) UpdateMobileBrushPicker(true);
	}

	/**
	 * Is a cell "Build something else", after the tools?
	 * @param widget The cell.
	 * @return Whether it is.
	 */
	bool IsSomethingElse(WidgetID widget) const
	{
		return static_cast<size_t>(widget - WID_RMORE_FIRST) == std::size(MobileTerraformToolbarWindow::more_tools);
	}

	/**
	 * The toolbar tool behind a cell.
	 * @param widget The cell.
	 * @return The tool, or \c INVALID_WIDGET.
	 */
	WidgetID GetTool(WidgetID widget) const
	{
		size_t index = widget - WID_RMORE_FIRST;
		return index < std::size(MobileTerraformToolbarWindow::more_tools) ? MobileTerraformToolbarWindow::more_tools[index] : INVALID_WIDGET;
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget == WID_RMORE_TITLE) {
			DrawMobileTitle(r, GetString(STR_MOBILE_MORE_LANDSCAPE_TOOLS));
			return;
		}
		WidgetID tool = this->GetTool(widget);
		if (this->IsSomethingElse(widget)) {
			/* Landscaping has no type chip (round 12 design, 1.3); the way to the other categories is here. */
			DrawMobileMoreCell(r, SPR_IMG_LANDSCAPING, STR_MOBILE_MORE_SOMETHING_ELSE, false, false, "build");
			return;
		}
		if (tool == INVALID_WIDGET) return;
		bool active = this->toolbar->last_tool == tool && this->toolbar->IsWidgetLowered(tool);
		DrawMobileMoreCell(r, this->toolbar->GetToolSprite(tool), GetMobileToolLabel(this->toolbar, tool), active, false, tool == WID_TT_MOBILE_CORNER ? "corner" : "");
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget == WID_RMORE_CLOSE) {
			this->Close();
			return;
		}
		if (this->IsSomethingElse(widget)) {
			this->Close();
			ShowMobileBuildSheet();
			return;
		}
		WidgetID tool = this->GetTool(widget);
		if (tool == INVALID_WIDGET) return;
		MobileTerraformToolbarWindow *toolbar = this->toolbar;
		this->Close();
		toolbar->OnClick({0, 0}, tool, 1);
	}
};

static constexpr std::initializer_list<NWidgetPart> _nested_mobile_terraform_more_widgets = { MOBILE_MORE_GRID_WIDGETS };

static WindowDesc _mobile_terraform_more_desc(
	WindowPosition::Manual, {}, 0, 0,
	WindowClass::MobileRailMore, WindowClass::None,
	{},
	_nested_mobile_terraform_more_widgets
);

/**
 * Open the More sheet of the mobile Landscaping toolbar, or close it when it is open.
 * @param toolbar The toolbar.
 */
static void ShowMobileTerraformMoreFlyout(MobileTerraformToolbarWindow *toolbar)
{
	if (FindWindowById(WindowClass::MobileRailMore, 0) != nullptr) {
		CloseWindowById(WindowClass::MobileRailMore, 0);
		return;
	}
	new MobileTerraformMoreWindow(_mobile_terraform_more_desc, toolbar);
}

static constexpr std::initializer_list<NWidgetPart> _nested_terraform_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen), SetStringTip(STR_LANDSCAPING_TOOLBAR, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		NWidget(WWT_STICKYBOX, Colours::DarkGreen),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_LOWER_LAND), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_TERRAFORM_DOWN, STR_LANDSCAPING_TOOLTIP_LOWER_A_CORNER_OF_LAND),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_RAISE_LAND), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_TERRAFORM_UP, STR_LANDSCAPING_TOOLTIP_RAISE_A_CORNER_OF_LAND),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_LEVEL_LAND), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_LEVEL_LAND, STR_LANDSCAPING_LEVEL_LAND_TOOLTIP),

		NWidget(WWT_PANEL, Colours::DarkGreen), SetToolbarSpacerMinimalSize(), EndContainer(),

		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_DEMOLISH), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_BUY_LAND), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_BUY_LAND, STR_LANDSCAPING_TOOLTIP_PURCHASE_LAND),
		NWidget(WWT_PUSHIMGBTN, Colours::DarkGreen, WID_TT_PLANT_TREES), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_PLANTTREES, STR_SCENEDIT_TOOLBAR_PLANT_TREES_TOOLTIP),
		NWidget(WWT_IMGBTN, Colours::DarkGreen, WID_TT_PLACE_SIGN), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_SIGN, STR_SCENEDIT_TOOLBAR_PLACE_SIGN_TOOLTIP),
		NWidget(NWID_SELECTION, Colours::Invalid, WID_TT_SHOW_PLACE_OBJECT),
			NWidget(WWT_PUSHIMGBTN, Colours::DarkGreen, WID_TT_PLACE_OBJECT), SetToolbarMinimalSize(1),
								SetFill(0, 1), SetSpriteTip(SPR_IMG_TRANSMITTER, STR_SCENEDIT_TOOLBAR_PLACE_OBJECT_TOOLTIP),
		EndContainer(),
	EndContainer(),
};

/** Window definition for the landscaping toolbar. */
static WindowDesc _terraform_desc(
	WindowPosition::Manual, "toolbar_landscape", 0, 0,
	WindowClass::ScenarioGenerateLandscape, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_terraform_widgets,
	&TerraformToolbarWindow::hotkeys
);

/**
 * Show the toolbar for terraforming in the game.
 * @param link The toolbar we might want to link to.
 * @return The allocated toolbar if the window was newly opened, else \c nullptr.
 */
Window *ShowTerraformToolbar(Window *link)
{
	if (!Company::IsValidID(_local_company)) return nullptr;

	if (IsMobileLayout()) {
		/* The mobile layout has one construction toolbar at a time, in the dock's place. */
		if (Window *w = FindWindowById(WindowClass::ScenarioGenerateLandscape, 0); w != nullptr && dynamic_cast<MobileToolbarWindow *>(w) != nullptr) return w;
		CloseWindowByClass(WindowClass::BuildToolbar);
		CloseWindowById(WindowClass::ScenarioGenerateLandscape, 0, true);
		bool landscape = IsMobileLandscapeLayout();
		Window *w = new MobileTerraformToolbarWindow(landscape ? _mobile_terraform_landscape_desc : _mobile_terraform_portrait_desc, landscape);
		/* Shape is the tool selected when the toolbar opens (round 11 design, 1.1). */
		w->OnClick({0, 0}, WID_TT_MOBILE_SHAPE, 1);
		return w;
	}

	/* Delete the terraform toolbar to place it again. */
	CloseWindowById(WindowClass::ScenarioGenerateLandscape, 0, true);

	if (link == nullptr) return AllocateWindowDescFront<TerraformToolbarWindow>(_terraform_desc, 0);

	Window *w = AllocateWindowDescFront<TerraformToolbarWindow>(_terraform_desc, 0);
	/* Put the linked toolbar to the left / right of the main toolbar. */
	link->left = w->left + (_current_text_dir == TD_RTL ? w->width : -link->width);
	link->top  = w->top;
	link->SetDirty();

	return w;
}

static uint8_t _terraform_size = 1;

/**
 * Raise/Lower a bigger chunk of land at the same time in the editor. When
 * raising get the lowest point, when lowering the highest point, and set all
 * tiles in the selection to that height.
 * @todo : Incorporate into game itself to allow for ingame raising/lowering of
 *         larger chunks at the same time OR remove altogether, as we have 'level land' ?
 * @param tile The top-left tile where the terraforming will start
 * @param mode true for raising, false for lowering land
 */
static void CommonRaiseLowerBigLand(TileIndex tile, bool mode)
{
	if (_terraform_size == 1) {
		StringID msg =
			mode ? STR_ERROR_CAN_T_RAISE_LAND_HERE : STR_ERROR_CAN_T_LOWER_LAND_HERE;

		Command<Commands::TerraformLand>::Post(msg, CcTerraform, tile, SLOPE_N, mode);
	} else {
		assert(_terraform_size != 0);
		TileArea ta(tile, _terraform_size, _terraform_size);
		ta.ClampToMap();

		if (ta.w == 0 || ta.h == 0) return;

		if (_settings_client.sound.confirm) SndPlayTileFx(SND_1F_CONSTRUCTION_OTHER, tile);

		uint h;
		if (mode != 0) {
			/* Raise land */
			h = MAX_TILE_HEIGHT;
			for (TileIndex tile2 : ta) {
				h = std::min(h, TileHeight(tile2));
			}
		} else {
			/* Lower land */
			h = 0;
			for (TileIndex tile2 : ta) {
				h = std::max(h, TileHeight(tile2));
			}
		}

		for (TileIndex tile2 : ta) {
			if (TileHeight(tile2) == h) {
				Command<Commands::TerraformLand>::Post(tile2, SLOPE_N, mode);
			}
		}
	}
}

static const int8_t _multi_terraform_coords[][2] = {
	{  0, -2},
	{  4,  0}, { -4,  0}, {  0,  2},
	{ -8,  2}, { -4,  4}, {  0,  6}, {  4,  4}, {  8,  2},
	{-12,  0}, { -8, -2}, { -4, -4}, {  0, -6}, {  4, -4}, {  8, -2}, { 12,  0},
	{-16,  2}, {-12,  4}, { -8,  6}, { -4,  8}, {  0, 10}, {  4,  8}, {  8,  6}, { 12,  4}, { 16,  2},
	{-20,  0}, {-16, -2}, {-12, -4}, { -8, -6}, { -4, -8}, {  0,-10}, {  4, -8}, {  8, -6}, { 12, -4}, { 16, -2}, { 20,  0},
	{-24,  2}, {-20,  4}, {-16,  6}, {-12,  8}, { -8, 10}, { -4, 12}, {  0, 14}, {  4, 12}, {  8, 10}, { 12,  8}, { 16,  6}, { 20,  4}, { 24,  2},
	{-28,  0}, {-24, -2}, {-20, -4}, {-16, -6}, {-12, -8}, { -8,-10}, { -4,-12}, {  0,-14}, {  4,-12}, {  8,-10}, { 12, -8}, { 16, -6}, { 20, -4}, { 24, -2}, { 28,  0},
};

static constexpr std::initializer_list<NWidgetPart> _nested_scen_edit_land_gen_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::DarkGreen),
		NWidget(WWT_CAPTION, Colours::DarkGreen), SetStringTip(STR_TERRAFORM_TOOLBAR_LAND_GENERATION_CAPTION, STR_TOOLTIP_WINDOW_TITLE_DRAG_THIS),
		NWidget(WWT_SHADEBOX, Colours::DarkGreen),
		NWidget(WWT_STICKYBOX, Colours::DarkGreen),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::DarkGreen),
		NWidget(NWID_HORIZONTAL), SetPadding(2, 2, 7, 2),
			NWidget(NWID_SPACER), SetFill(1, 0),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_DEMOLISH), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_DYNAMITE, STR_TOOLTIP_DEMOLISH_BUILDINGS_ETC),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_LOWER_LAND), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_TERRAFORM_DOWN, STR_TERRAFORM_TOOLTIP_LOWER_A_CORNER_OF_LAND),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_RAISE_LAND), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_TERRAFORM_UP, STR_TERRAFORM_TOOLTIP_RAISE_A_CORNER_OF_LAND),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_LEVEL_LAND), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_LEVEL_LAND, STR_LANDSCAPING_LEVEL_LAND_TOOLTIP),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_PLACE_ROCKS), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_ROCKS, STR_TERRAFORM_TOOLTIP_PLACE_ROCKY_AREAS_ON_LANDSCAPE),
			NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_PLACE_ROUGH), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_SHOW_COUNTOURS, STR_TERRAFORM_TOOLTIP_PLACE_ROUGH_AREAS_ON_LANDSCAPE),
			NWidget(NWID_SELECTION, Colours::Invalid, WID_ETT_SHOW_PLACE_DESERT),
				NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_PLACE_DESERT), SetToolbarMinimalSize(1),
											SetFill(0, 1), SetSpriteTip(SPR_IMG_DESERT, STR_TERRAFORM_TOOLTIP_DEFINE_DESERT_AREA),
			EndContainer(),
			NWidget(WWT_PUSHIMGBTN, Colours::Grey, WID_ETT_PLACE_OBJECT), SetToolbarMinimalSize(1),
										SetFill(0, 1), SetSpriteTip(SPR_IMG_TRANSMITTER, STR_SCENEDIT_TOOLBAR_PLACE_OBJECT_TOOLTIP),
			NWidget(NWID_SPACER), SetFill(1, 0),
		EndContainer(),
		NWidget(NWID_HORIZONTAL),
			NWidget(NWID_SPACER), SetFill(1, 0),
			NWidget(WWT_EMPTY, Colours::Invalid, WID_ETT_DOTS), SetMinimalSize(59, 31), SetStringTip(STR_EMPTY),
			NWidget(NWID_SPACER), SetFill(1, 0),
			NWidget(NWID_VERTICAL),
				NWidget(NWID_SPACER), SetFill(0, 1),
				NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_INCREASE_SIZE), SetMinimalSize(12, 12), SetSpriteTip(SPR_ARROW_UP, STR_TERRAFORM_TOOLTIP_INCREASE_SIZE_OF_LAND_AREA),
				NWidget(NWID_SPACER), SetMinimalSize(0, 1),
				NWidget(WWT_IMGBTN, Colours::Grey, WID_ETT_DECREASE_SIZE), SetMinimalSize(12, 12), SetSpriteTip(SPR_ARROW_DOWN, STR_TERRAFORM_TOOLTIP_DECREASE_SIZE_OF_LAND_AREA),
				NWidget(NWID_SPACER), SetFill(0, 1),
			EndContainer(),
			NWidget(NWID_SPACER), SetMinimalSize(2, 0),
		EndContainer(),
		NWidget(NWID_SPACER), SetMinimalSize(0, 6),
		NWidget(WWT_TEXTBTN, Colours::Grey, WID_ETT_NEW_SCENARIO), SetMinimalSize(160, 12),
								SetFill(1, 0), SetStringTip(STR_TERRAFORM_SE_NEW_WORLD, STR_TERRAFORM_TOOLTIP_GENERATE_RANDOM_LAND), SetPadding(0, 2, 0, 2),
		NWidget(WWT_TEXTBTN, Colours::Grey, WID_ETT_RESET_LANDSCAPE), SetMinimalSize(160, 12),
								SetFill(1, 0), SetStringTip(STR_TERRAFORM_RESET_LANDSCAPE, STR_TERRAFORM_RESET_LANDSCAPE_TOOLTIP), SetPadding(1, 2, 2, 2),
	EndContainer(),
};

/**
 * Callback function for the scenario editor 'reset landscape' confirmation window
 * @param confirmed boolean value, true when yes was clicked, false otherwise
 */
static void ResetLandscapeConfirmationCallback(Window *, bool confirmed)
{
	if (confirmed) {
		/* Set generating_world to true to get instant-green grass after removing
		 * company property. */
		Backup<bool> old_generating_world(_generating_world, true);

		/* Delete all companies */
		for (Company *c : Company::Iterate()) {
			ChangeOwnershipOfCompanyItems(c->index, INVALID_OWNER);
			delete c;
		}

		old_generating_world.Restore();

		/* Delete all station signs */
		for (BaseStation *st : BaseStation::Iterate()) {
			/* There can be buoys, remove them */
			if (IsBuoyTile(st->xy)) Command<Commands::LandscapeClear>::Do({DoCommandFlag::Execute, DoCommandFlag::Bankrupt}, st->xy);
			if (!st->IsInUse()) delete st;
		}

		/* Now that all vehicles are gone, we can reset the engine pool. Maybe it reduces some NewGRF changing-mess */
		EngineOverrideManager::ResetToCurrentNewGRFConfig();

		MarkWholeScreenDirty();
	}
}

/** Landscape generation window handler in the scenario editor. */
struct ScenarioEditorLandscapeGenerationWindow : Window {
	WidgetID last_user_action = INVALID_WIDGET; ///< Last started user action.

	ScenarioEditorLandscapeGenerationWindow(WindowDesc &desc, WindowNumber window_number) : Window(desc)
	{
		this->CreateNestedTree();
		NWidgetStacked *show_desert = this->GetWidget<NWidgetStacked>(WID_ETT_SHOW_PLACE_DESERT);
		show_desert->SetDisplayedPlane(_settings_game.game_creation.landscape == LandscapeType::Tropic ? 0 : SZSP_NONE);
		this->FinishInitNested(window_number);
	}

	void OnPaint() override
	{
		this->DrawWidgets();

		if (this->IsWidgetLowered(WID_ETT_LOWER_LAND) || this->IsWidgetLowered(WID_ETT_RAISE_LAND)) { // change area-size if raise/lower corner is selected
			SetTileSelectSize(_terraform_size, _terraform_size);
		}
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, [[maybe_unused]] const Dimension &padding, [[maybe_unused]] Dimension &fill, [[maybe_unused]] Dimension &resize) override
	{
		if (widget != WID_ETT_DOTS) return;

		size.width  = std::max<uint>(size.width,  ScaleGUITrad(59));
		size.height = std::max<uint>(size.height, ScaleGUITrad(31));
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_ETT_DOTS) return;

		int center_x = RoundDivSU(r.left + r.right, 2);
		int center_y = RoundDivSU(r.top + r.bottom, 2);

		int n = _terraform_size * _terraform_size;
		const int8_t *coords = &_multi_terraform_coords[0][0];

		assert(n != 0);
		do {
			DrawSprite(SPR_WHITE_POINT, PAL_NONE, center_x + ScaleGUITrad(coords[0]), center_y + ScaleGUITrad(coords[1]));
			coords += 2;
		} while (--n);
	}

	void OnClick([[maybe_unused]] Point pt, WidgetID widget, [[maybe_unused]] int click_count) override
	{
		if (widget < WID_ETT_BUTTONS_START) return;

		switch (widget) {
			case WID_ETT_DEMOLISH: // Demolish aka dynamite button
				HandlePlacePushButton(this, WID_ETT_DEMOLISH, ANIMCURSOR_DEMOLISH, HT_RECT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_ETT_LOWER_LAND: // Lower land button
				HandlePlacePushButton(this, WID_ETT_LOWER_LAND, ANIMCURSOR_LOWERLAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_ETT_RAISE_LAND: // Raise land button
				HandlePlacePushButton(this, WID_ETT_RAISE_LAND, ANIMCURSOR_RAISELAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_ETT_LEVEL_LAND: // Level land button
				HandlePlacePushButton(this, WID_ETT_LEVEL_LAND, SPR_CURSOR_LEVEL_LAND, HT_POINT | HT_DIAGONAL);
				this->last_user_action = widget;
				break;

			case WID_ETT_PLACE_ROCKS: // Place rocks button
				HandlePlacePushButton(this, WID_ETT_PLACE_ROCKS, SPR_CURSOR_ROCKY_AREA, HT_RECT);
				this->last_user_action = widget;
				break;

			case WID_ETT_PLACE_ROUGH: // Place rough land button
				HandlePlacePushButton(this, WID_ETT_PLACE_ROUGH, SPR_CURSOR_ROCKY_AREA, HT_RECT);
				this->last_user_action = widget;
				break;

			case WID_ETT_PLACE_DESERT: // Place desert button (in tropical climate)
				HandlePlacePushButton(this, WID_ETT_PLACE_DESERT, SPR_CURSOR_DESERT, HT_RECT);
				this->last_user_action = widget;
				break;

			case WID_ETT_PLACE_OBJECT: // Place transmitter button
				ShowBuildObjectPicker();
				break;

			case WID_ETT_INCREASE_SIZE:
			case WID_ETT_DECREASE_SIZE: { // Increase/Decrease terraform size
				int size = (widget == WID_ETT_INCREASE_SIZE) ? 1 : -1;
				this->HandleButtonClick(widget);
				size += _terraform_size;

				if (!IsInsideMM(size, 1, 8 + 1)) return;
				_terraform_size = size;

				this->SetDirty();
				break;
			}

			case WID_ETT_NEW_SCENARIO: // gen random land
				this->HandleButtonClick(widget);
				ShowCreateScenario();
				break;

			case WID_ETT_RESET_LANDSCAPE: // Reset landscape
				ShowQuery(
					GetEncodedString(STR_QUERY_RESET_LANDSCAPE_CAPTION),
					GetEncodedString(STR_RESET_LANDSCAPE_CONFIRMATION_TEXT),
					nullptr, ResetLandscapeConfirmationCallback);
				break;

			default: NOT_REACHED();
		}
	}

	void OnTimeout() override
	{
		for (const auto &pair : this->widget_lookup) {
			if (pair.first < WID_ETT_START || (pair.first >= WID_ETT_BUTTONS_START && pair.first < WID_ETT_BUTTONS_END)) continue; // skip the buttons
			this->RaiseWidgetWhenLowered(pair.first);
		}
	}

	void OnPlaceObject([[maybe_unused]] Point pt, TileIndex tile) override
	{
		switch (this->last_user_action) {
			case WID_ETT_DEMOLISH: // Demolish aka dynamite button
				PlaceProc_DemolishArea(tile);
				break;

			case WID_ETT_LOWER_LAND: // Lower land button
				if (_terraform_size == 1) {
					VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LOWER_AND_LEVEL_AREA);
				} else {
					CommonRaiseLowerBigLand(tile, false);
				}
				break;

			case WID_ETT_RAISE_LAND: // Raise land button
				if (_terraform_size == 1) {
					VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_RAISE_AND_LEVEL_AREA);
				} else {
					CommonRaiseLowerBigLand(tile, true);
				}
				break;

			case WID_ETT_LEVEL_LAND: // Level land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_LEVEL_AREA);
				break;

			case WID_ETT_PLACE_ROCKS: // Place rocks button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_CREATE_ROCKS);
				break;

			case WID_ETT_PLACE_ROUGH: // Place rough land button
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_CREATE_ROUGH);
				break;

			case WID_ETT_PLACE_DESERT: // Place desert button (in tropical climate)
				VpStartPlaceSizing(tile, VPM_X_AND_Y, DDSP_CREATE_DESERT);
				break;

			default: NOT_REACHED();
		}
	}

	void OnPlaceDrag(ViewportPlaceMethod select_method, [[maybe_unused]] ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt) override
	{
		VpSelectTilesWithMethod(pt.x, pt.y, select_method);
	}

	void OnPlaceMouseUp([[maybe_unused]] ViewportPlaceMethod select_method, ViewportDragDropSelectionProcess select_proc, [[maybe_unused]] Point pt, TileIndex start_tile, TileIndex end_tile) override
	{
		if (pt.x != -1) {
			switch (select_proc) {
				default: NOT_REACHED();
				case DDSP_CREATE_ROCKS:
				case DDSP_CREATE_ROUGH:
				case DDSP_CREATE_DESERT:
				case DDSP_RAISE_AND_LEVEL_AREA:
				case DDSP_LOWER_AND_LEVEL_AREA:
				case DDSP_LEVEL_AREA:
				case DDSP_DEMOLISH_AREA:
					GUIPlaceProcDragXY(select_proc, start_tile, end_tile);
					break;
			}
		}
	}

	EventState OnCTRLStateChange() override
	{
		switch (this->last_user_action) {
			case WID_ETT_PLACE_ROCKS:
			case WID_ETT_PLACE_DESERT:
			case WID_ETT_PLACE_ROUGH:
				if (this->IsWidgetLowered(this->last_user_action)) {
					SetSelectionRed(IsCtrlPressed());
					return EventState::Handled;
				}
				break;
		}
		return EventState::NotHandled;
	}

	void OnPlaceObjectAbort() override
	{
		this->RaiseButtons();
		this->SetDirty();
	}

	/**
	 * Handler for global hotkeys of the ScenarioEditorLandscapeGenerationWindow.
	 * @param hotkey Hotkey
	 * @return EventState::Handled if hotkey was accepted.
	 */
	static EventState TerraformToolbarEditorGlobalHotkeys(int hotkey)
	{
		if (_game_mode != GameMode::Editor) return EventState::NotHandled;
		Window *w = ShowEditorTerraformToolbar();
		if (w == nullptr) return EventState::NotHandled;
		return w->OnHotkey(hotkey);
	}

	static inline HotkeyList hotkeys{"terraform_editor", {
		Hotkey('D' | WKC_GLOBAL_HOTKEY, "dynamite", WID_ETT_DEMOLISH),
		Hotkey('Q' | WKC_GLOBAL_HOTKEY, "lower", WID_ETT_LOWER_LAND),
		Hotkey('W' | WKC_GLOBAL_HOTKEY, "raise", WID_ETT_RAISE_LAND),
		Hotkey('E' | WKC_GLOBAL_HOTKEY, "level", WID_ETT_LEVEL_LAND),
		Hotkey('R', "rocky", WID_ETT_PLACE_ROCKS),
		Hotkey('T', "desert", WID_ETT_PLACE_DESERT),
		Hotkey('O', "object", WID_ETT_PLACE_OBJECT),
	}, TerraformToolbarEditorGlobalHotkeys};
};

/** Window definition for the landscaping toolbar for he scenario editor. */
static WindowDesc _scen_edit_land_gen_desc(
	WindowPosition::Automatic, "toolbar_landscape_scen", 0, 0,
	WindowClass::ScenarioGenerateLandscape, WindowClass::None,
	WindowDefaultFlag::Construction,
	_nested_scen_edit_land_gen_widgets,
	&ScenarioEditorLandscapeGenerationWindow::hotkeys
);

/**
 * Show the toolbar for terraforming in the scenario editor.
 * @return The allocated toolbar if the window was newly opened, else \c nullptr.
 */
Window *ShowEditorTerraformToolbar()
{
	return AllocateWindowDescFront<ScenarioEditorLandscapeGenerationWindow>(_scen_edit_land_gen_desc, 0);
}

/**
 * Is Brush the tool in use (round 11 design, 1.4)? A drag then paints rather than moving the map.
 * @return \c true while Brush is selected in the mobile Landscaping toolbar.
 */
bool IsMobileBrushSelected()
{
	const MobileTerraformToolbarWindow *w = dynamic_cast<const MobileTerraformToolbarWindow *>(FindWindowById(WindowClass::ScenarioGenerateLandscape, 0));
	return w != nullptr && w->last_tool == WID_TT_MOBILE_BRUSH && w->IsWidgetLowered(WID_TT_MOBILE_BRUSH);
}

/**
 * Is Corner the tool in use (round 11 design, 1.5)?
 * @return \c true while Corner is selected in the mobile Landscaping toolbar.
 */
bool IsMobileCornerSelected()
{
	const MobileTerraformToolbarWindow *w = dynamic_cast<const MobileTerraformToolbarWindow *>(FindWindowById(WindowClass::ScenarioGenerateLandscape, 0));
	return w != nullptr && w->last_tool == WID_TT_MOBILE_CORNER && w->IsWidgetLowered(WID_TT_MOBILE_CORNER);
}
