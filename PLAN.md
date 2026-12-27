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
   - **Score:** players respawn and keep fighting until time runs out.
   - **Deathmatch:** dead players do not respawn, and the match ends when a whole team is dead.
9. Players die when their health runs out or when they fall off the map.

## Technical choices

| Area | Choice | Why |
|---|---|---|
| Hosting | One player hosts (listen server) over EOS P2P | No server costs. The match ends if the host leaves, and a host could cheat. |
| Online | `OnlineSubsystemEOS` with lobbies. Disable `OnlineServicesEOS` and `OnlineServicesEOSGS`. | It fits Unreal's standard session and travel flow, and only one EOS stack should be in use. |
| Terrain | A 2D solid/empty grid, turned into a 3D mesh in chunks | Craters are cheap, and only the chunks that were hit are rebuilt. |
| Terrain sync | Send each crater's position and radius, not the mesh | Uses little bandwidth, and reconnecting players can replay the list. |
| Tank | `ACharacter` locked to the side-view plane | Networked movement, slopes and falling are already built in. |
| Projectile | The server simulates gravity and decides hits. Clients show visuals. | Everyone sees the same result. |
| Code | All logic in C++. Blueprints only hold settings and asset references, with no graphs. | Easier to test and review. |

Dedicated servers would probably need a source build of the engine, because the installed 5.9 build appears to have no server binaries.

## Main classes

| Class | Responsibility |
|---|---|
| `ArtilleryGameMode` | Server only: turn order, spawning and damage rules. Score and Deathmatch are subclasses. |
| `ArtilleryGameState` | Current player, turn phase, timers, wind and team scores |
| `ArtilleryPlayerState` | Team, ready status, kills, deaths and alive status |
| `TankPawn` | Movement and aiming |
| `HealthComponent` | Health, damage and death |
| `WeaponComponent` | Charging and firing |
| `ProjectileBase` | Flight, impact and explosion |
| `WeaponData` | Damage, blast radius, crater size and speed |
| `DestructibleTerrain` | Grid, chunk meshes, collision and crater list |
| `WindComponent` | Lives on the game state: picks, limits and replicates the wind |
| `ArtilleryCameraManager` | Follows the active tank, then the projectile, then the impact |
| `OnlineSessionSubsystem` | Login, and creating, finding, joining and leaving rooms |

## Turn flow

`Waiting → Turn start → Move/aim → Charging → Projectile flying → Resolving → Next turn`

- The server ignores move, aim and fire requests from anyone but the active player.
- Holding Space fills the bar and releasing it fires. At 100% the shot fires automatically at maximum power.
- Resolving waits for explosions and falling tanks to finish before checking for a win.
- If the turn timer runs out or the player disconnects, the turn is skipped.

## Default rules

These are assumptions and can be changed.

- **Teams:** turns alternate blue and red, rotating through each team's living players. The host can start with fewer than 4v4 if both teams have someone.
- **Turn:** 25 seconds. A tank can drive 8 m per turn, shown as a bar that empties as it moves. At zero it can still turn around, aim and fire.
- **Health and damage:** 100 health, with damage falling off from the blast centre. Friendly fire and self-damage are on.
- **Score mode:** 10 minutes. The current shot finishes when time expires. An enemy kill gives +1, and a team kill or suicide gives -1. Equal scores are a draw.
- **Respawning (Score mode):** a player returns at a safe spawn point when their next turn begins.
- **Deathmatch:** the last team alive wins. If both teams die on the same shot, it is a draw.
- **Wind:** changes direction and strength every 15 to 30 seconds and pushes shells constantly. A shell keeps the wind it was fired in. Wind blows left, right, up and down. Blowing towards or away from the camera is built but off, for future camera rotation tests.
- **First version:** one weapon and one map.

## Phases

### Phase 0: Project setup
- [x] Create the git repository
- [x] Set up Git LFS for binary assets
- [ ] Keep one EOS stack and disable the other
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

### Phase 2: Destructible terrain
- [ ] Terrain grid and chunked mesh
- [ ] Collision that updates after each crater
- [ ] Crater replication, including players who join late

**Done when:** after 100 craters, the host and client terrain match with no visible hitch.

### Phase 3: Damage and death
- [ ] Health
- [ ] Direct-hit and blast damage
- [ ] Death from falling off the map

**Done when:** direct hits, splash damage and falls all work.

### Phase 4: Turns, teams and game modes
- [ ] Turn system and timers (replaces the temporary rule that a tank's turn restarts after its own shot)
- [ ] Blue and red teams
- [ ] Score mode with respawning
- [ ] Deathmatch mode

**Done when:** full matches of both types finish correctly with multiple local clients.

### Phase 5: Interface
- [ ] In-match HUD
- [ ] Room screen with teams, ready status and game mode
- [ ] Results screen

**Done when:** players can go from menu to match and back without console commands.

### Phase 6: EOS
- [ ] Create a product in the Epic Developer Portal and enter its credentials (done by the project owner)
- [ ] Login
- [ ] Create, list and join rooms
- [ ] P2P travel into the match

**Done when:** two PCs on different networks finish a match. This needs a second PC and a second Epic account.

### Phase 7: Testing and polish
- [ ] 4v4 testing
- [ ] Disconnect handling
- [ ] Effects and sound
- [ ] Balance

**Done when:** eight players finish matches in a packaged build.

## Not in the first version

Extra weapons, items, progression, matchmaking, host migration and dedicated servers.
