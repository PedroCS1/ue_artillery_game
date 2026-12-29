# Artillery game plan

An online, turn-based artillery game in the style of Worms, GunBound and DDTank. It is built in 3D with a side camera, on Unreal Engine 5.9, using Epic Online Services (EOS).

A full multiplayer match should work locally first, then be connected to EOS. Every feature is server-authoritative from the start. Destructible terrain is the riskiest part, so it comes early.

## Requirements

1. Players act only on their own turn. The camera is a side view.
2. The active player can move left or right and aim up or down.
3. Holding Space fills a power bar. The projectile launches with that power, and 100% is maximum power.
4. The projectile falls with gravity.
5. A hit damages players and deforms the ground.
6. Players join a room of up to 4v4 to start a game.
7. Matches are team based: blue against red.
8. There are two game modes:
   - **Score:** players respawn and keep fighting for a fixed number of rounds. Each kill gives the team a point, and the team with the most points wins.
   - **Deathmatch:** dead players do not respawn, and the match ends when a whole team is dead.
9. Players die when their health runs out or when they fall off the map.
10. Empty places in a match can be filled with bots, in single player and online. Each bot is Easy, Medium or Hard.
11. A bot works out the angle and power that hit the closest enemy. Easy has a chance to miss, Medium a smaller one, and Hard never misses on purpose. The chances are editable.

## Technical choices

| Area | Choice | Why |
|---|---|---|
| Hosting | One player hosts (listen server) over EOS P2P | No server costs. The match ends if the host leaves, and a host could cheat. |
| Online | `OnlineServicesEOSGS` with lobbies. `OnlineSubsystemEOS` and `OnlineServicesEOS` are disabled. | It is the only one of the three that can log in with an anonymous Device ID, and only one EOS stack should be in use. |
| Terrain | Any mesh, made solid and split into chunks, then cut at runtime with Geometry Script | Art keeps its shape until it is hit, hollow meshes such as pipes are solid inside, and only the chunks that were hit are rebuilt. |
| Crater shape | A round, uneven bowl dug into the surface that was hit. Radius and depth are set on the shell. | Looks like a real crater. The camera tilts down 25 degrees so that the bowls can be seen. |
| Terrain sync | Send each crater's position, direction, radius and depth, not the mesh | Uses little bandwidth, and reconnecting players can replay the list. |
| Tank | `ACharacter` locked to the side-view plane | Networked movement, slopes and falling are already built in. |
| Projectile | The server simulates gravity and decides hits. Clients show visuals. | Everyone sees the same result. |
| Code | All logic in C++. Blueprints only hold settings and asset references, with no graphs. | Easier to test and review. |

Dedicated servers would probably need a source build of the engine, because the installed 5.9 build appears to have no server binaries.

## Main classes

| Class | Responsibility |
|---|---|
| `ArtilleryGameMode` | Server only: turn order, spawning, scores and who wins, in both modes (`EMatchMode`) |
| `ArtilleryGameState` | Current player, turn phase, timers, wind and team scores |
| `ArtilleryPlayerState` | Team, ready status, kills, deaths and alive status |
| `TankPawn` | Movement and aiming |
| `VehicleStats` | Armor, attack, digging and speed of a vehicle |
| `HealthComponent` | Health, damage and death |
| `WeaponComponent` | Charging and firing |
| `ProjectileBase` | Flight, impact and explosion |
| `WeaponData` | Damage, blast radius, crater size and speed |
| `DestructibleTerrain` | One piece of terrain made from any mesh: chunks, collision and crater list |
| `TerrainMesh` | Makes a mesh solid, splits it and cuts craters out of it |
| `WindComponent` | Lives on the game state: picks, limits and replicates the wind |
| `ArtilleryCameraManager` | Follows the active tank, then the projectile, then the impact. Each player can also focus their own tank, drag and zoom |
| `RoomSubsystem` | Creating, finding, joining and leaving rooms, on the internet or the local network |
| `FEosRooms` | Anonymous login and internet rooms through EOS |
| `LobbyGameMode` | Host only: teams, bots, map choice and starting the match |
| `LobbyGameState` | Room code, chosen map and bots, which everyone sees |
| `RoomSettings` | The maps and vehicles a room offers |
| `BotController` | Server only: picks a target, turns, aims and fires a bot's tank |
| `BallisticSolver` | Finds the angle and power that hit a point, including wind, and checks the path is clear |

## Turn flow

`Waiting → Turn start → Move/aim → Charging → Projectile flying → Resolving → Next turn`

- The server ignores move, aim and fire requests from anyone but the active player.
- Holding Space fills the bar and releasing it fires. At 100% the shot fires automatically at maximum power.
- Outside the player's own turn, holding Space shows their own tank instead. Holding the left mouse button drags the view. Releasing either goes back to the default view. The mouse wheel zooms, and the zoom stays.
- Resolving waits for explosions and falling tanks to finish before checking for a win.
- If the turn timer runs out, the player disconnects or their tank falls off the map, the turn is skipped. A charge in progress is cancelled.
- After a shot, the next turn starts 1 second after the shell hits something or is removed. A shell that hits nothing destroys itself after 20 seconds (`MaxFlightTime` on `BP_Shell`) or on leaving the map. The turn length and the delay are set on the game mode Blueprints (`TurnDuration`, `NextTurnDelay`).

## Default rules

These are assumptions and can be changed.

- **Teams:** turns alternate blue and red, rotating through each team's living players. The host can start with fewer than 4v4 if both teams have someone.
- **Turn:** 25 seconds. A tank can drive 8 m per turn, shown as a bar that empties as it moves. At zero it can still turn around, aim and fire.
- **Health and damage:** 100 health. Damage is 40 at the center of the explosion and fades evenly to nothing 2.5 m away. Friendly fire and self-damage are on.
- **Vehicles:** each has four stats, where 1 is the standard tank. Armor divides damage taken. Attack multiplies damage dealt. Digging multiplies crater radius and depth. Speed multiplies driving speed and the distance per turn. They are set on each vehicle's Blueprint (`Stats`). In play only the server's copy counts: it works out damage, craters and movement, and sends its stats to the clients. The host chooses the vehicles of the bots in a room. Bots added without a choice drive the standard tank.

| Vehicle | Armor | Attack | Digging | Speed |
|---|---|---|---|---|
| Tank | 1 | 1 | 1 | 1 |
| Scout | 0.75 | 0.85 | 0.8 | 1.6 |
| Digger | 1 | 0.75 | 1.6 | 0.9 |
| Heavy | 1.5 | 1.25 | 0.8 | 0.6 |

- **Score mode:** 10 rounds, or 5, 15 or 20 if the host chooses. In a round both teams get the same number of turns, enough for everyone to play. An enemy kill gives +1, and a team kill or suicide gives -1. A tank that falls off the map within 6 seconds of being hurt counts as a kill for whoever hurt it. Equal scores are a draw.
- **After a match:** the result stays on screen for 10 seconds, then everyone returns to the menu.
- **Respawning (Score mode):** a player returns at a safe spawn point when their next turn begins.
- **Deathmatch:** the last team alive wins. If both teams die on the same shot, it is a draw.
- **Wind:** changes direction and strength every 15 to 30 seconds and pushes shells constantly. A shell keeps the wind it was fired in. Wind blows left, right, up and down. Blowing towards or away from the camera is built but off, for future camera rotation tests.
- **First version:** one weapon and one map.
- **Bot miss chance:** Easy 50%, Medium 20%, Hard 0%, rolled once per shot. A miss lands visibly short or long of the target.
- **Bot arcs:** bots always use the highest angle that works, for hits and deliberate misses, because high shots look better.
- **Bots in rooms:** only the host adds or removes them. A player joining a full room takes a bot's place, before the match starts.

## Phases

### Phase 0: Project setup
- [x] Create the git repository
- [x] Set up Git LFS for binary assets
- [x] Keep one EOS stack and disable the other
- [x] Create the new code folder and a test map

**Done when:** the project compiles and opens cleanly.

### Phase 1: Tank and shooting
- [x] Split the Fab tank mesh so the barrel can rotate
- [x] Tank movement locked to the side-view plane
- [x] Side camera
- [x] Aiming up and down
- [x] Power bar on Space
- [x] Projectile with gravity
- [x] Movement limit per turn, with a bar
- [x] Wind that affects shells, with a dial at the top of the screen showing direction and force

**Done when:** a second client sees the same movement and shots.

### Phase 1B: Bots
Comes before terrain, so there are opponents to test against. Only the basic team assignment is brought forward from Phase 4.

- [x] Blue or red team on `ArtilleryPlayerState`, so a bot knows who its enemies are
- [x] Ballistic solver with gravity, wind, hull tilt and muzzle position
- [x] Path check that rejects shots blocked by the ground or a teammate, trying the highest angle first and working down
- [x] Fire at an exact power, because releasing the bar on a frame overshoots slightly
- [x] `BotController`: closest enemy, turn to face it, think, aim, charge, fire
- [x] Drive closer when no shot can reach. If there is still no shot, fire the one that lands nearest
- [x] Difficulty settings on `BP_ArtilleryGameMode`: miss chance, miss distance and think time for each level
- [x] Fill the match with bots of chosen levels, from match options and a console command
- [x] Shells pass through each other, since many can be in the air until turns exist
- [x] Camera shows the tank whose turn it is, then its shell, and stays on the impact until the next turn
- [x] Camera controls: focus on the player's own tank, drag and zoom (`Artillery.Camera.Controls`, which needs `-RenderOffscreen` to test dragging)
- [x] Automated test that measures each level's real miss rate (`Artillery.Bots.MissRate`)

**Done when:** with a clear shot in range, a Hard bot hits a still tank every time in any wind, Easy and Medium miss at about their set rates, and a second client sees the same bots and shots.

### Phase 2: Destructible terrain
- [x] Terrain actor that accepts any mesh, turned and scaled freely, floating or not
- [x] Hollow meshes made solid, so holes never show an empty inside
- [x] Mesh split into chunks
- [x] Collision that updates after each crater
- [x] Craters are uneven 3D bowls with a set radius and depth (`BP_Shell`), and the camera tilts down to show them
- [x] Automated test that a tank can drive out of a single crater (`Artillery.Terrain.DriveOut`)
- [x] Craters are traps: a tank can drive out of a single crater, but steep holes from repeated hits can hold it. Every shot digs the same crater, and nothing helps players build a way out
- [x] Crater replication, including players who join late
- [x] Bots check their shots against the changed terrain
- [x] Test map with islands, pipes and a ramp (`Lvl_TerrainTest`)
- [x] Playable map with one player, one bot and terrain (`Lvl_PlayerVsBot`). Its bots are set in `BP_ArtilleryGameMode_VsBot`
- [x] Observatory map in simple shapes, to test its layout before the final art (`Lvl_Observatory`)

**Done when:** after 100 craters, the host and client terrain match with no visible hitch.

### Phase 3: Damage and death
- [x] Health, with a bar and the player's name below every tank, and the player's own health on the HUD
- [x] Blast damage, decided only by the distance from the center of the explosion to the tank. Set on `BP_Shell` (`MaxDamage`, `BlastRadius`)
- [x] Death from losing all health or falling off the map. In Score mode the player returns with full health when their next turn begins
- [x] Automated tests (`Artillery.Damage`)

**Done when:** direct hits, splash damage and falls all work.

### Phase 4: Turns, teams and game modes
- [x] Turn system and timers, with the current turn and time left on the HUD
- [x] Automated test of the turn rules (`Artillery.Turns.Flow`)
- [x] Bots take turns under the same rules and timer as players
- [ ] Wind does not change while a tank is charging
- [x] Team turn order
- [x] Team scores, shown at the top of the screen
- [ ] Team spawn points (teams themselves come from Phase 1B)
- [x] Score mode with respawning and a fixed number of rounds
- [x] Deathmatch mode
- [x] Automated tests of both modes and of a draw (`Artillery.Match`)

**Done when:** full matches of both types finish correctly with multiple local clients.

### Phase 5: Interface
- [ ] In-match HUD
- [x] Aim dial around the tank: reachable angles, a needle and the angle of the shot above the horizon
- [x] Main menu map with play, credits and exit (`Lvl_MainMenu`)
- [x] Room screen with teams, ready status, map and vehicle lists (`Lvl_Lobby`). Maps and vehicles are set in Project Settings > Game > Rooms
- [x] Game mode and number of rounds chosen in the room
- [x] Automated tests of the room rules (`Artillery.Room.Rules`) and of two games playing together (`Artillery.Room.TwoGames`)
- [x] The host can add bots to each team, change their level and vehicle, and remove them
- [ ] Leave a match without closing the game
- [ ] Single player, using the same room screen without going online
- [ ] Results screen

**Done when:** players can go from menu to match and back without console commands.

### Phase 6: EOS
- [x] Create a product in the Epic Developer Portal and enter its credentials (done by the project owner). See [the guide](Docs/EOS_SETUP.md)
- [x] Login with an anonymous Device ID, so players need no Epic account (`EosRooms`)
- [x] Create rooms and join them by code, on the local network (`RoomSubsystem`)
- [x] The same over EOS, falling back to the local network without credentials or internet
- [x] P2P travel into the match
- [x] Teams, vehicles and bots chosen in the room carry over into the match

**Done when:** two PCs on different networks finish a match. This needs a second PC.

### Phase 7: Testing and polish
- [ ] 4v4 testing
- [ ] Disconnect handling
- [ ] Effects and sound
- [ ] Balance

**Done when:** eight players finish matches in a packaged build.

## Not in the first version

Extra weapons, items, progression, matchmaking, host migration and dedicated servers.
