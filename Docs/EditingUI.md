# Editing Heavy Targets 2 UI

Open **Content → Artillery → UI** in Unreal, open a Widget Blueprint and switch to **Designer**. Compile and save after changes. Run Play to check live data and input.

| Widget | What to edit |
| --- | --- |
| WBP_MainMenu | Logo, menu panel, buttons, room code entry and credits. Select **Pages** and change **Active Widget Index** to preview Title (0), Play (1) or Credits (2). |
| WBP_MenuButton | Shared button states. Select **States** to switch between normal (0) and selected (1). Edit each Button's Style and the nested Text Block. On a button instance, edit Caption, Label Scale and Highlighted. |
| WBP_Lobby | Team columns, room information, choice grids, ready/start controls and spacing. |
| WBP_LobbySlot | Player name, details, readiness and bot controls. C++ toggles bot controls based on slot contents and host permissions. |
| WBP_InGameHUD | Score panels, wind, round, turn order, player bars, terrain toggle and result. Temporarily set ResultPanel visible to preview the end screen. |
| WBP_TankStatus | One marker per tank. Edit the nameplate, team swatch, health bar and aim dial here. |
| WBP_AimDial | Dial, pointer and angle. Edit Range Color and Range Thickness in Class Defaults. The sector follows the projected barrel limits in play. |

**F_StardosStencil** is the selectable composite font, with Regular and Bold typefaces. **FF_StardosStencil_Regular** and **FF_StardosStencil_Bold** hold the original typefaces. **T_HeavyTargets2** is the transparent logo.

## Connections to gameplay

- Keep names and types for widgets bound with `BindWidget`. Unreal checks those during Blueprint compilation. Other decorative widgets can be rearranged or added.
- Keep the three menu pages in order. Each button state is a direct Button child of States. The caption comes from each instance. C++ supplies live values such as scores, names and selected options.
- Each team has four WBP_LobbySlot children under RedPlaces or BluePlaces. The choice grids read their buttons in hierarchy order. Maps and vehicles follow Room Settings. Extra choices reuse the first button class.
- MarkerPreview is the first in-game tank marker. Keep it directly inside the full-screen TankLayer with top-left anchors and centered alignment. Its screen position follows the tank. Edit the contents of WBP_TankStatus to change offsets.
- TerrainButton switches between the cutaway and full terrain just like the T key. Edit TerrainLabel in Designer to change the default caption. Keep ScreenRoot hit-testable for children and TerrainButton non-focusable so keyboard input stays with the game.
- Place one Scene Controller per gameplay level. Select it in the Outliner and use Details → Terrain Cutaway → Actors To Hide to assign terrain and foreground decorations. Save the level. T and TerrainButton slice listed destructible terrain at the play plane and hide other listed actors entirely for the local player. Leave background decorations out of the list.
- Move TurnOrderPanel to reposition the turn list. TurnOrderWidth sets its width. Leave TurnOrderList empty in Designer. The HUD adds the heading and player rows during combat, with a gold background for the local player.
- The HUD anchors the inventory at the lower left of TankLayer at runtime. Click the twin shells for Dual or the shovel for Spade before charging. Click the selected icon again to cancel. Hover for a description. Repeated entries share one tile with a count.
- Player State defaults control starting inventory and delay. Dual costs two skipped opportunities and Spade costs one. Game Mode bot settings control Item Use Chance per difficulty. Weapon defaults control the interval between Dual shots, Spade area and Spade depth independently.
- The native controllers create the menu and lobby. AArtilleryHUD owns the in-game screen. No level Blueprint changes are required.
