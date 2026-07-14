Game Design Document

BLACKWATER RIFT

Original Game Boy Pocket Top-Down Shooter

Genre: Top-down forced-scrolling shooter
Platform target: Original Game Boy / Game Boy Pocket, monochrome
Perspective: Overhead, vertical scrolling
Core inspirations: Classic hard-pattern shooters, charge-shot combat, detachable drone weapon, environmental hazards
Design goal: A simple but complete black-and-white shooter that feels tactical rather than chaotic, using few buttons, readable sprites, and memorable enemy patterns.

⸻

## Implementation status

This is the original design document, not the acceptance contract for the shipped ROM. The implementation pivoted from the Anchor Pod to a bomb mechanic: default A fires/charges, default B detonates a bomb, and Options can swap the roles. Anchor Pod sections and checklists below are retained as historical design material and are superseded by [ADR 0010](docs/adr/0010-bomb-mechanic-replaces-anchor-pod.md), `CONTEXT.md`, `README.md`, and the automated tests.

1. High Concept

Blackwater Rift is a monochrome top-down shooter for the Game Boy Pocket. The player pilots a small experimental skimmer craft through flooded ruins, machine swamps, dead cities, and alien growth zones. The game combines traditional vertical shooting with a special detachable weapon drone called the Anchor Pod.

The player can fire rapidly, charge powerful shots, and launch or recall the Anchor Pod to block bullets, damage enemies, and control space. The game is built around simple controls, strong enemy silhouettes, limited bullets, and readable black-and-white environments.

The game should feel tense, precise, and learnable. Instead of filling the screen with bullets, it uses deliberate enemy waves, terrain chokepoints, destructible hazards, and bosses with clear phases.

⸻

2. Design Pillars

2.1 Readability First

The Game Boy Pocket screen is small, monochrome, and low resolution. Every object must be immediately readable.

The player, bullets, enemies, terrain, pickups, and hazards each need distinct shapes and contrast levels. The game should never rely on color.

2.2 Simple Controls, Tactical Depth

The player only needs the D-pad, A, B, Start, and Select. The depth comes from when to charge, when to use the Anchor Pod, and how to position during enemy waves.

2.3 Pattern-Based Challenge

Enemies are dangerous because of their movement and timing, not because of random chaos. Stages are meant to be replayed and mastered.

2.4 Terrain Matters

The game is top-down, so the landscape is part of the challenge. Reefs, walls, gates, ruins, trenches, turrets, and destructible barriers shape movement.

2.5 Bosses Are Set Pieces

Each boss should be recognizable, readable, and built around one strong mechanic. Bosses use large background tiles plus a few sprite parts to fit Game Boy limitations.

⸻

3. Target Hardware Constraints

3.1 Screen

Resolution: 160 × 144 pixels
Tile size: 8 × 8 pixels
Visual mode: 4 shades of monochrome
Camera: Vertical scrolling, mostly upward
Game speed: Designed for stable 60 FPS feel, with slow scrolling and limited object counts

3.2 Practical Object Limits

The game should be designed around conservative sprite usage.

Recommended active object budget:

Object Type	Target Limit
Player craft	1
Anchor Pod	1
Player bullets	4–6
Enemy bullets	8–12
Small enemies	6–8
Large enemies	1–2
Pickups	2–3
Boss sprite parts	4–8

Avoid placing too many sprites on the same horizontal scanline to reduce flicker.

3.3 Visual Style

Use four shade values:

Shade	Usage
White	Empty space, bullet interiors, highlights
Light gray	Water, ground, distant terrain
Dark gray	Enemy fills, shadows, UI panels
Black	Outlines, hazards, player core, boss weak points

⸻

4. Core Game Loop

1. Player enters a stage with three lives.
2. Stage scrolls upward automatically.
3. Player dodges terrain, enemies, and bullets.
4. Player collects weapon capsules, speed chips, score items, and pod upgrades.
5. Mid-stage hazard or mini-boss tests the stage mechanic.
6. Player reaches the boss.
7. Boss is defeated.
8. Player receives score bonus and advances.
9. Password is shown after every two stages or after each stage on easier difficulty.

⸻

5. Player Fantasy

The player controls a fragile but highly maneuverable skimmer craft called the S-09 Wisp. It is fast, small, and experimental. Its unique weapon is the Anchor Pod, a remote weapon core that can be attached to the craft or launched forward.

The fantasy is not “giant warship.” It is “tiny craft threading through impossible danger with precise control.”

⸻

6. Story

Decades after the ocean swallowed the old industrial cities, a black organic-machine substance called Rift Matter began rising from flooded ruins. It corrupts machines, mutates sea life, and forms strange towers that broadcast a signal across the planet.

The player is a skimmer pilot sent into the flooded exclusion zone. The mission is to destroy six Rift Nodes before they link together and awaken the central organism beneath the old capital.

The story is light and mostly shown through stage names, boss designs, and short intro text.

Intro Text

The sea rose.
The cities sank.
Then the machines below began to wake.

Pilot the Wisp.
Break the Rift before it opens.

⸻

7. Game Modes

7.1 Main Mission

Six stages, each with a boss.

7.2 Practice Mode

Unlocked after reaching Stage 3. Allows replaying any stage previously reached using default weapons.

7.3 Boss Trial

Unlocked after beating the game once. Fight all bosses with limited lives.

7.4 Difficulty Options

Difficulty	Lives	Continues	Enemy Bullets	Passwords
Cadet	5	5	Slower	Every stage
Pilot	3	3	Normal	Every two stages
Ace	2	1	Faster	None

⸻

8. Controls

Input	Action
D-pad	Move craft
A tap	Fire primary weapon
A hold	Charge shot
A release	Fire charged shot
B	Detonate a screen-clearing bomb
Select	Confirm / context-dependent in menus
Start	Pause
Start + Select on pause	Quit to title

8.1 Movement

The player moves freely within the screen while the stage scrolls upward. The craft has slight acceleration but should remain responsive.

Movement options:

Upgrade Level	Description
Speed 0	Slow but precise
Speed 1	Standard
Speed 2	Fast
Speed 3	Very fast, rare

Speed pickups increase movement speed. Losing a life reduces speed by one level, but never below Speed 0.

⸻

9. Player Craft

9.1 Name

S-09 Wisp

9.2 Size

Sprite size: 16 × 16 pixels
Collision box: 8 × 8 pixels centered inside sprite

The small hitbox helps the game feel fair on the Game Boy screen.

9.3 Lives and Damage

The player dies in one hit unless protected by a Shield Cell.

On death:

* Player loses one life.
* Current weapon drops by one power level.
* Anchor Pod remains owned but loses its active upgrade.
* Screen briefly clears most small bullets.
* Player respawns near the lower center of the screen.

9.4 Shield Cell

A rare pickup that lets the player survive one hit. The shield is shown as a blinking outline around the craft.

⸻

10. Anchor Pod System

The Anchor Pod is the signature mechanic.

It is a detachable drone that can block some bullets, damage enemies on contact, and modify weapons.

10.1 Basic Behavior

When attached, the pod mounts to the player craft.

When launched, it travels forward until:

* It reaches a set distance,
* It hits a solid wall,
* It hits a large enemy,
* Or the player presses A again to recall it.

When detached, the pod fires a weak stream automatically and damages enemies touching it.

10.2 Pod States

State	Description
Attached Front	Blocks frontal bullets and strengthens forward shots
Attached Rear	Protects from chasing enemies and fires backward support shots
Detached	Floats ahead, damages enemies, blocks small bullets
Returning	Flies back to the player and can still damage enemies

10.3 Select Button: Mount Switching

When the pod is attached, pressing Select switches it between:

1. Front mount
2. Rear mount

This keeps the mechanic simple enough for Game Boy controls.

10.4 Bullet Blocking

The Anchor Pod can absorb:

* Small round bullets
* Weak energy pellets
* Basic turret shots

It cannot absorb:

* Lasers
* Mines
* Explosions
* Boss body contact
* Heavy black-core bullets

10.5 Pod Contact Damage

The pod damages enemies it touches. It is especially useful against:

* Shielded enemies
* Turrets
* Slow crawlers
* Boss weak points

10.6 Pod Upgrades

Upgrade	Effect
Spike Core	More contact damage
Lens Core	Stronger attached shots
Guard Core	Better bullet absorption
Pulse Core	Detached pod emits short shockwaves
Chain Core	Pod shots link to nearby small enemies

The player can carry only one pod upgrade at a time.

⸻

11. Weapons

The player has one active weapon type. Weapon capsules replace the current weapon but preserve power level when possible.

Each weapon has three power levels.

11.1 Weapon Capsule Types

Symbol	Weapon	Role
N	Needle Cannon	Balanced straight shooter
F	Fan Shell	Wide spread weapon
D	Drill Beam	Piercing precision weapon
M	Mine Wake	Area-control bomb weapon
S	Spark Net	Short-range high damage weapon

⸻

11.2 Needle Cannon

Role: Default weapon, reliable and easy to understand.

Power	Effect
Level 1	Single forward shot
Level 2	Twin forward shots
Level 3	Twin shots plus small center pulse

Charge Shot:
Fires a large straight lance that pierces small enemies.

Pod Interaction:
When the pod is front-mounted, the Needle Cannon fires through the pod and becomes slightly wider.

⸻

11.3 Fan Shell

Role: Good for crowd control and wide enemy formations.

Power	Effect
Level 1	Two diagonal shots
Level 2	Three-way spread
Level 3	Five-way spread, slower fire rate

Charge Shot:
Releases a burst fan that clears small enemies in front of the player.

Pod Interaction:
When detached, the pod fires a narrow center shot while the player covers the sides.

⸻

11.4 Drill Beam

Role: High damage, narrow aim, pierces armor.

Power	Effect
Level 1	Short piercing bolt
Level 2	Longer bolt
Level 3	Fast piercing beam with brief cooldown

Charge Shot:
A black-and-white screen-shaking beam that pierces through enemies and destructible terrain.

Pod Interaction:
When front-mounted, the pod focuses the beam and increases boss damage.

⸻

11.5 Mine Wake

Role: Tactical weapon for terrain-heavy stages.

Power	Effect
Level 1	Drops small mines behind the craft
Level 2	Mines drift upward slightly before exploding
Level 3	Mines split into two small blasts

Charge Shot:
Places a large timed mine that explodes in a cross pattern.

Pod Interaction:
When rear-mounted, the pod launches mines backward to protect against chasing enemies.

⸻

11.6 Spark Net

Role: Risk-reward close-range weapon.

Power	Effect
Level 1	Short electric arc
Level 2	Wider arc
Level 3	Arc chains to one nearby target

Charge Shot:
Creates a temporary electric ring around the player.

Pod Interaction:
When detached, the pod becomes a second Spark Net source, allowing trap setups.

⸻

12. Power-Ups

12.1 Common Pickups

Pickup	Effect
Weapon Capsule	Changes weapon type
Power Chip	Raises weapon power level
Speed Chip	Raises movement speed
Score Pearl	Adds points
Shield Cell	Survive one hit
Pod Core	Restores or upgrades Anchor Pod
1UP	Extra life
Rift Medal	Hidden collectible for bonus ending

12.2 Pickup Movement

Pickups drift downward slowly. Some bounce horizontally off walls. Important pickups blink before disappearing.

12.3 Hidden Pickups

Certain destructible terrain objects contain secret items. Examples:

* Cracked reef stones
* Rusted generator pods
* Black growth sacks
* Sunken signal buoys

⸻

13. Scoring

The scoring system should be simple but satisfying.

Action	Points
Small enemy destroyed	100
Medium enemy destroyed	300
Turret destroyed	500
Mini-boss defeated	2,000
Boss defeated	10,000
Perfect boss phase	3,000 bonus
Extra weapon capsule collected while fully powered	1,000
Rift Medal collected	5,000

13.1 Chain Bonus

Destroying enemies quickly builds a small chain.

Chain	Multiplier
3 kills	×2
6 kills	×3
10 kills	×4

The chain timer is short. This rewards aggressive play but is not required to finish the game.

13.2 End Stage Bonus

At the end of each stage:

* Remaining lives × 5,000
* Remaining shield × 3,000
* Boss time bonus up to 10,000
* Rift Medal bonus if found

⸻

14. User Interface

14.1 In-Game HUD

The HUD uses the top 16 pixels of the screen.

Layout:

L×3  P2  SPD1     012350

HUD Element	Meaning
L×3	Lives
P2	Weapon power level
SPD1	Speed level
Score	Current score

14.2 Charge Indicator

Since screen space is limited, the charge indicator appears beside the player craft as a small blinking dot.

Charge Level	Visual
No charge	No dot
Half charge	Light gray dot
Full charge	Black blinking dot

14.3 Boss Health

Boss health appears as a small segmented bar at the bottom of the screen during boss fights.

⸻

15. Enemies

Enemy designs should use strong silhouettes and limited animation frames. Each enemy has one readable behavior.

15.1 Enemy Categories

Category	Purpose
Swarm	Weak enemies that teach positioning
Turret	Stationary threat tied to terrain
Hunter	Tracks the player
Shielded	Encourages pod use
Carrier	Releases smaller enemies
Mine	Controls space
Heavy	Slow, durable obstacle
Mini-boss	Tests stage mechanic

⸻

15.2 Enemy Roster

1. Skim Dart

Small fast enemy that enters from the top and dives straight down.

* HP: 1
* Attack: Contact only
* Purpose: Basic movement test
* Points: 100

2. Split Gull

Flying machine that enters in pairs, then splits left and right.

* HP: 1
* Attack: One weak bullet before exiting
* Purpose: Teaches reading formations
* Points: 150

3. Mud Crawler

Ground enemy that moves along terrain edges.

* HP: 2
* Attack: Fires slow pellets sideways
* Purpose: Makes the landscape feel alive
* Points: 200

4. Reef Turret

Stationary turret mounted on rocks or ruins.

* HP: 3
* Attack: Fires aimed pellets
* Purpose: Encourages pod blocking and careful movement
* Points: 500

5. Iron Leech

Enemy that curves toward the player.

* HP: 2
* Attack: Contact
* Purpose: Forces movement under pressure
* Points: 250

6. Shellback

Armored enemy vulnerable from behind or to pod contact.

* HP: 4
* Attack: Slow forward bullet
* Purpose: Teaches flanking and pod launching
* Points: 400

7. Spore Pod

Floating organic sack that bursts into small bullets when destroyed.

* HP: 2
* Attack: Death burst
* Purpose: Risk-reward target
* Points: 300

8. Chain Mine

Stationary hazard connected by black chain tiles.

* HP: 1
* Attack: Explosion
* Purpose: Terrain control
* Points: 200

9. Signal Wasp

Fast enemy that appears from screen sides.

* HP: 1
* Attack: Diagonal bullet
* Purpose: Punishes tunnel vision
* Points: 250

10. Gate Walker

Large mechanical walker that blocks narrow paths.

* HP: 8
* Attack: Alternating left/right shots
* Purpose: Mini obstacle
* Points: 800

11. Rift Larva

Organic enemy that crawls out of black growth.

* HP: 2
* Attack: Seeks player slowly
* Purpose: Stage 5 and 6 pressure unit
* Points: 300

12. Core Eye

Stationary eye that opens before firing.

* HP: 5
* Attack: Straight laser
* Purpose: Teaches timing and cover
* Points: 700

⸻

16. Level Structure

The game contains six main stages. Each stage has a distinct landscape, enemy theme, hazard, mini-boss or set piece, and boss.

Approximate stage length: 4–6 minutes.

⸻

17. Stage 1: Sunken Docks

Theme

Flooded industrial dockyard. Broken piers, half-submerged cranes, oil slicks, and rusted platforms.

Visuals

* Light gray water
* Black dock outlines
* Dark gray machinery
* Small white wave highlights

Main Enemies

* Skim Dart
* Split Gull
* Reef Turret
* Mud Crawler

Hazards

* Narrow dock channels
* Small floating mines
* Turrets on pier edges

Stage Gimmick

The player learns to move through simple terrain lanes. Turrets are positioned near safe paths, encouraging the use of the Anchor Pod.

Mid-Stage Set Piece

A ruined crane sweeps a heavy hook across the screen. The hook is not instant death but damages the player on contact. The player can shoot the crane motor to stop the hook.

Boss: Dockmaw Barge

A corrupted salvage barge shaped like a mechanical alligator.

Boss Size

Large background-tile body with sprite-based jaw, turrets, and weak point.

Phases

Phase	Behavior
1	Opens front jaw and fires slow pellets
2	Side turrets activate
3	Charges upward and creates narrow safe lanes

Weak Point

Black engine core inside the mouth.

Strategy

Use the Anchor Pod to block pellets while firing into the open jaw.

⸻

18. Stage 2: Glass Reef

Theme

A shallow reef of sharp crystal coral and broken research stations.

Visuals

* White crystal edges
* Light gray sand
* Dark gray coral shadows
* Black reef cracks

Main Enemies

* Iron Leech
* Shellback
* Chain Mine
* Signal Wasp

Hazards

* Crystal walls
* Reflective laser crystals
* Mine chains

Stage Gimmick

Some shots bounce off crystal mirrors. Enemy laser beams may reflect once, creating simple angle puzzles.

Mid-Stage Set Piece

A narrow coral canyon filled with Chain Mines. The player can destroy mines to open safer routes, but explosions may trigger nearby mines.

Boss: Mirror Manta

A large manta-shaped Rift creature with crystal wings.

Phases

Phase	Behavior
1	Sweeps left and right, dropping crystal shards
2	Reflects player shots from wing crystals
3	Opens center eye and fires a bouncing beam

Weak Point

Center eye, exposed after wing crystals are damaged.

Strategy

Avoid shooting blindly during reflection phase. Use charged Drill Beam or pod contact damage against wing crystals.

⸻

19. Stage 3: Bone Canal

Theme

A canal through old city ruins filled with skeletal towers, collapsed bridges, and dead transit lines.

Visuals

* Dark gray water channels
* Black building outlines
* White bone-like bridge remains
* Light gray cracked roads

Main Enemies

* Mud Crawler
* Gate Walker
* Core Eye
* Spore Pod

Hazards

* Collapsing bridges
* Wall-mounted laser eyes
* Moving gates

Stage Gimmick

Destructible gates block the safest routes. The player can shoot gates open or use the Anchor Pod to damage them while handling enemies.

Mid-Stage Mini-Boss: Canal Jaw

A wall-mounted crusher that scrolls downward with the stage.

Behavior

* Opens and closes side jaws
* Fires from the center
* Forces the player into alternating safe lanes

Boss: Lockjaw Engine

A giant canal gate machine with rotating teeth.

Phases

Phase	Behavior
1	Rotating teeth create moving safe gaps
2	Side cannons fire aimed shots
3	Central engine opens and pulls player upward

Weak Point

Central gear core.

Strategy

Stay calm during the suction phase. Rear-mounted pod protects from smaller enemies entering from below.

⸻

20. Stage 4: Ash Flats

Theme

Dry industrial wasteland where the water has drained away, revealing buried machines and cracked reactor fields.

Visuals

* Light gray dust
* Black reactor cracks
* Dark gray tank husks
* White heat shimmer lines

Main Enemies

* Gate Walker
* Shellback
* Signal Wasp
* Reef Turret variant: Ash Cannon

Hazards

* Steam vents
* Moving tank wrecks
* Reactor cracks that emit pulses

Stage Gimmick

Steam vents fire at timed intervals. Their pattern is shown by blinking ground tiles before eruption.

Mid-Stage Set Piece

A convoy of dead tanks moves downward as scrolling obstacles. Turrets on the tanks can be destroyed, but the hulls remain as terrain.

Boss: Cinder Tread

A massive corrupted tank with four tread pods.

Phases

Phase	Behavior
1	Fires slow aimed shells
2	Tread pods detach and move independently
3	Opens reactor cannon for a long beam attack

Weak Points

First the four tread pods, then the exposed reactor.

Strategy

Use Fan Shell or Mine Wake to handle detached treads. Launch the Anchor Pod into the reactor when it opens.

⸻

21. Stage 5: Night Relay

Theme

A dark signal tower field in permanent storm. Tall antennae, electric rain, and corrupted relay stations.

Visuals

* Mostly black sky/ground contrast
* White lightning flashes
* Dark gray tower silhouettes
* Light gray rain lines

Main Enemies

* Signal Wasp
* Core Eye
* Rift Larva
* Spore Pod

Hazards

* Lightning rods
* Signal pulses
* Temporary screen-darkening flashes

Stage Gimmick

Relay towers broadcast circular pulse waves. The waves are not bullets, but they disable the Anchor Pod briefly if touched.

Mid-Stage Mini-Boss: Relay Spine

A vertical tower that moves with the scroll and exposes weak nodes one at a time.

Behavior

* Emits pulse waves
* Spawns Signal Wasps
* Opens three weak nodes in sequence

Boss: Storm Wraith

A stealth-like aircraft made of signal noise and Rift Matter.

Phases

Phase	Behavior
1	Appears briefly, fires diagonal shots
2	Splits into two shadows, only one is real
3	Charges lightning beam across screen lanes

Weak Point

Visible only during attack wind-up.

Strategy

Watch the shadow pattern. The real boss has a black core flash one beat before attacking.

⸻

22. Stage 6: Rift Heart

Theme

The final zone beneath the old capital. Organic tunnels, machine veins, pulsing black pools, and living walls.

Visuals

* Black organic outlines
* Dark gray pulsing floors
* White vein highlights
* Light gray bone-machine structures

Main Enemies

* Rift Larva
* Core Eye
* Spore Pod
* Shellback elite
* Gate Walker elite

Hazards

* Closing organic walls
* Black pools that spawn larvae
* Living turrets
* Tentacle gates

Stage Gimmick

The stage alternates between narrow tunnel sections and open arena sections. In tunnels, the player must use precise movement. In arenas, enemy waves attack from multiple sides.

Mid-Stage Mini-Boss: Heart Gate

A living door with two tentacle arms.

Behavior

* Arms sweep across the screen
* Door eye opens to fire
* Larvae spawn from side pools

Final Boss: The Blackwater Core

The central Rift organism.

Boss Structure

Three-part final boss:

1. Outer Shell
2. Rift Brain
3. Escape Core

⸻

Phase 1: Outer Shell

A giant stationary organism embedded in the floor.

Attacks

* Opens side vents that shoot slow pellets
* Spawns larvae
* Uses tentacle sweeps

Goal

Destroy four shell nodes.

⸻

Phase 2: Rift Brain

The screen stops scrolling. The brain floats in the center with rotating shields.

Attacks

* Rotating shield orbs
* Spiral pellets, limited count
* Aimed black-core bullets
* Short laser lines

Goal

Use pod launch timing to slip damage through shield gaps.

⸻

Phase 3: Escape Core

The boss shrinks into a fast core and the screen begins scrolling downward, creating an escape sequence.

Attacks

* Core dashes across screen
* Fires desperate pellet bursts
* Terrain closes in from sides

Goal

Destroy the core before the escape tunnel collapses.

Ending

If the player has fewer than all Rift Medals:

The signal fades.
The sea is quiet.
For now.

If the player collected all Rift Medals:

Below the silence,
the old city lights return.
The Rift is sealed.

⸻

23. Boss Design Rules

Each boss must follow these rules:

1. Always show a clear weak point.
2. Use no more than three major attack types.
3. Give every dangerous attack a visible wind-up.
4. Avoid filling the screen with too many bullets.
5. Use body movement, terrain, and timing instead of bullet spam.
6. Make the Anchor Pod useful but not mandatory.
7. Keep boss phases visually distinct.

⸻

24. Landscape and Terrain System

24.1 Terrain Types

Terrain	Collision	Notes
Open water/ground	No	Normal movement
Wall/reef/building	Yes	Blocks player and pod
Low obstacle	No	Visual only
Destructible block	Yes	Can be shot open
Hazard tile	No/Yes	Damages on contact
Turret mount	Yes	Holds enemy turrets
Gate	Yes	Opens by shooting switch
Black pool	No	Spawns larvae

24.2 Collision Philosophy

The player should rarely die because of unclear terrain. Solid objects need black outlines. Dangerous tiles should blink or animate.

24.3 Stage Scrolling

Stages scroll upward at a controlled pace. Some sections may slow down for mini-bosses or tight terrain.

Recommended scroll speeds:

Section Type	Scroll Speed
Normal	1 pixel every 2 frames
Tight terrain	1 pixel every 3 frames
Boss warning area	Slow stop
Escape sequence	1 pixel every frame

⸻

25. Enemy Wave Design

Enemy waves are scripted by scroll position.

Example wave script format:

Scroll 0120: 4 Skim Darts enter center, straight path
Scroll 0180: 2 Split Gulls enter left/right, split outward
Scroll 0240: 1 Reef Turret appears on left dock
Scroll 0300: 3 Skim Darts + 1 Iron Leech

25.1 Wave Principles

* Introduce one new idea at a time.
* Combine enemies only after the player has learned them.
* Give safe space after difficult waves.
* Use pickups after major threats.
* Avoid surprise side attacks unless telegraphed.

⸻

26. Difficulty Curve

Stage 1

Teaches movement, shooting, pod blocking, and basic boss patterns.

Stage 2

Introduces reflected shots, mines, and shielded enemies.

Stage 3

Adds gates, lasers, and route decisions.

Stage 4

Adds timed hazards and heavier enemies.

Stage 5

Tests reaction, memory, and pod management.

Stage 6

Combines all mechanics with tighter terrain and final boss phases.

⸻

27. Checkpoints and Continues

Each stage has two checkpoints:

1. Mid-stage checkpoint
2. Boss checkpoint

On losing all lives, the player may continue from the latest checkpoint if continues remain.

On Ace difficulty, continuing restarts the current stage.

⸻

28. Password System

The game should use a simple password system instead of battery save.

Password stores:

* Highest stage reached
* Difficulty
* Lives count
* Weapon type
* Weapon power level
* Speed level
* Rift Medals collected

Example password format:

WISP-2D7-K9M

The password can be shown after each stage on Cadet, every two stages on Pilot, and never on Ace.

⸻

29. Art Direction

29.1 Overall Style

The art should look like small monochrome industrial horror mixed with ocean ruins. Designs should be chunky, readable, and iconic.

The screen should never become visually noisy. Large black shapes are used sparingly so bullets remain visible.

29.2 Player Craft

The Wisp should have:

* White nose highlight
* Black center cockpit
* Dark gray wings
* Two-frame engine animation

29.3 Anchor Pod

The pod should be a small 8 × 8 or 8 × 16 sprite.

Visual states:

State	Look
Attached	Locked against craft
Detached	Small blinking core
Blocking bullets	Brief white flash
Upgraded	Different center pixel pattern

29.4 Enemy Silhouettes

Each enemy should be identifiable by outline alone.

Examples:

Enemy	Silhouette
Skim Dart	Small triangle
Split Gull	Winged V shape
Shellback	Rounded shield body
Spore Pod	Lumpy circle
Core Eye	Square/round eye shape
Gate Walker	Wide block with legs

29.5 Boss Art

Bosses should mostly be made from background tiles with sprite overlays for:

* Eyes
* Guns
* Weak points
* Moving jaws
* Explosions
* Small appendages

This reduces sprite load and flicker.

⸻

30. Animation Budget

Player

Animation	Frames
Idle/flying	2
Moving left	1
Moving right	1
Death explosion	4

Common Enemies

Animation	Frames
Small enemy flying	2
Turret aiming	2–4
Spore pulsing	2
Explosion	3

Bosses

Bosses use simple animation:

* Opening/closing parts
* Blinking weak points
* Moving sprite overlays
* Background tile swaps for damage states

⸻

31. Audio Design

The Game Boy sound design should be punchy and sparse. Sound effects must not overwhelm music.

31.1 Music Tracks

Track	Usage
Blackwater Launch	Title screen
Drowned Steel	Stage 1
Crystal Current	Stage 2
City of Bones	Stage 3
Ash Engine	Stage 4
Relay Storm	Stage 5
Rift Heart	Stage 6
Node Guardian	Boss theme
Collapse Run	Final phase
Quiet Sea	Ending
Signal Lost	Game over

31.2 Music Style

* Short looping melodies
* Strong bass pulse
* Minimal percussion using noise channel
* Stage 5 uses stuttering signal-like rhythm
* Stage 6 uses slower, darker pulse

31.3 Sound Effects

SFX	Description
Player shot	Short click pulse
Charge start	Rising tone
Charge full	Bright ping
Pod launch	Low snap
Pod recall	Reverse snap
Enemy hit	Tiny tick
Enemy destroyed	Noise burst
Player death	Harsh descending noise
Boss damage	Heavy thud
Pickup	Two-note chirp
Warning	Repeating beep

⸻

32. Game Flow

32.1 Title Screen

Title logo:

BLACKWATER
  RIFT

Menu:

START
PASSWORD
OPTIONS

32.2 Options

* Difficulty
* Sound test, unlocked after game clear
* Button layout

32.3 Button Layouts

Current shipped default:

* A = Fire/Charge
* B = Bomb

Current alternate:

* B = Fire/Charge
* A = Bomb

The original Anchor Pod labels in this section are superseded by ADR 0010.

⸻

33. Stage Start Format

Each stage begins with a simple screen:

STAGE 1
SUNKEN DOCKS
RIFT NODE:
ACTIVE

Then gameplay starts immediately.

⸻

34. Death and Respawn

When the player dies:

1. Player explosion plays.
2. Enemy bullets clear.
3. Screen scroll continues slowly.
4. Player respawns with brief invincibility.
5. Weapon power is reduced by one level.

Respawn invincibility lasts about two seconds and is shown by blinking.

⸻

35. Game Over

Game Over screen:

SIGNAL LOST
SCORE 042500
CONTINUE?
YES  NO

If no continues remain:

THE SEA CLOSES

⸻

36. Balancing Targets

36.1 Player Fire Rate

Weapon	Fire Rate
Needle Cannon	Fast
Fan Shell	Medium
Drill Beam	Slow
Mine Wake	Medium-slow
Spark Net	Continuous short burst

36.2 Charge Time

Recommended full charge time: about 1.5 seconds.

This is long enough to be a commitment but short enough to use often.

36.3 Enemy Bullet Speed

Enemy bullets should be slow enough to read on the small screen.

Difficulty	Bullet Speed
Cadet	Slow
Pilot	Moderate
Ace	Moderate-fast

Avoid extremely fast bullets except for clearly telegraphed lasers.

⸻

37. Level Detail: Stage-by-Stage Enemy Introduction

Stage	New Mechanic	New Enemy
1	Pod blocking	Reef Turret
2	Reflection and mines	Shellback, Chain Mine
3	Gates and lasers	Core Eye, Gate Walker
4	Timed vents	Ash Cannon
5	Pod-disabling pulses	Signal Wasp, Relay Spine
6	Combined pressure	Rift Larva elite variants

⸻

38. Enemy Variants

To save memory, later stages reuse enemies with small visual and behavior changes.

Skim Dart Variants

Variant	Change
Basic	Straight dive
Ash Dart	Faster
Rift Dart	Leaves small pellet on death

Turret Variants

Variant	Change
Reef Turret	Aimed pellet
Ash Cannon	Fires arcing shell
Core Eye	Fires laser after opening

Shellback Variants

Variant	Change
Shellback	Armored front
Black Shellback	Reflects weak shots
Hive Shellback	Spawns larva on death

⸻

39. Boss Damage Feedback

Bosses need clear feedback despite monochrome visuals.

Use:

* Flashing weak point
* Small explosion sprites
* Brief screen shake
* Sound thud
* Boss part cracks
* Health bar segment loss

Avoid full-screen flashes too often because the Game Boy Pocket screen can blur.

⸻

40. Weapon Balance Philosophy

No weapon should be strictly best.

Weapon	Strength	Weakness
Needle Cannon	Reliable	Narrow
Fan Shell	Wide coverage	Lower focused damage
Drill Beam	High boss damage	Requires aim
Mine Wake	Controls space	Awkward in open areas
Spark Net	Huge close damage	Risky range

⸻

41. Anchor Pod Balance Philosophy

The Anchor Pod should be powerful but not automatic.

It should:

* Reward positioning
* Block limited bullets
* Create offensive setups
* Help against shielded enemies
* Give advanced players more control

It should not:

* Block all damage
* Make bosses trivial
* Replace dodging
* Require complex button combinations

⸻

42. Sample Gameplay Moment

The player enters a narrow canal. Two Reef Turrets sit on the left and right walls. Skim Darts enter from above. The safest route is center, but the turrets fire aimed shots.

The player launches the Anchor Pod forward. It blocks the first turret shot and damages the left turret. The player charges the Needle Cannon while dodging the Skim Darts, then releases the shot through the pod to destroy the second turret.

This is the intended rhythm: movement, pod placement, charge timing, and terrain awareness.

⸻

43. Technical Implementation Notes

43.1 Object System

Use a fixed-size object pool.

Recommended object types:

OBJ_PLAYER
OBJ_POD
OBJ_PLAYER_SHOT
OBJ_ENEMY
OBJ_ENEMY_SHOT
OBJ_PICKUP
OBJ_EXPLOSION
OBJ_BOSS_PART

Each object stores:

type
state
x position
y position
x velocity
y velocity
hp
timer
sprite index
collision box

43.2 Fixed-Point Movement

Use 8.8 fixed-point position values for smooth movement.

Example:

x_hi = screen pixel position
x_lo = subpixel fraction

43.3 Collision

Use simple rectangle collision.

Player collision should be smaller than sprite.

Suggested boxes:

Object	Sprite Size	Collision Box
Player	16 × 16	8 × 8
Pod	8 × 8	8 × 8
Small enemy	8 × 8	8 × 8
Medium enemy	16 × 16	12 × 12
Bullet	8 × 8	4 × 4

43.4 Stage Data

Use metatiles made from 2 × 2 tile blocks.

Each metatile contains:

top-left tile
top-right tile
bottom-left tile
bottom-right tile
collision type
special behavior

43.5 Stage Scripting

Stage events trigger based on scroll position.

Example:

120: spawn SKIM_DART at x=40
128: spawn SKIM_DART at x=80
136: spawn SKIM_DART at x=120
200: spawn REEF_TURRET at x=24 y=-8
260: spawn POWER_CHIP at x=80

43.6 Boss Construction

Bosses should use background tiles for large static bodies and sprites for animated parts.

This allows big bosses without exceeding sprite limits.

⸻

44. Memory-Saving Design Choices

Use shared assets across stages:

* Common explosion sprites
* Common bullet sprites
* Reused small enemy base shapes
* Recolored-by-shade variants through tile changes
* Bosses built from background tiles
* Reused UI tiles
* Reused pickup icons

Since the game is monochrome, enemy variation comes from silhouette, movement, and animation rather than color.

⸻

45. Sprite and Tile Priority Rules

Highest Priority

* Player
* Enemy bullets
* Player bullets
* Anchor Pod

Medium Priority

* Enemies
* Pickups
* Boss parts

Lowest Priority

* Decorative particles
* Small explosions
* Terrain animation

If the sprite budget is exceeded, decorative effects should disappear first.

⸻

46. Accessibility and Fairness

Even though the game is difficult, it should be fair.

Rules:

* No unavoidable enemy patterns.
* No instant terrain deaths without warning.
* Lasers must show a warning line first.
* Side enemies should have an entry cue.
* Boss weak points must be visible.
* Pickups should not drift immediately into danger.
* The player should respawn into a safe area.

⸻

47. MVP Version

A smaller first version of the game could contain:

* Three stages
* Three weapons
* Anchor Pod basic mode
* Nine enemy types
* Three bosses
* Password system
* One difficulty mode

Recommended MVP stages:

1. Sunken Docks
2. Glass Reef
3. Rift Heart

Recommended MVP weapons:

1. Needle Cannon
2. Fan Shell
3. Drill Beam

⸻

48. Full Version Content Checklist

Player Systems

* Movement
* Shooting
* Charge shot
* Anchor Pod launch/recall
* Front/rear pod mounting
* Weapon capsules
* Power levels
* Speed chips
* Shield cell
* Lives and continues
* Passwords

Enemies

* 12 base enemy types
* 6–8 variants
* Mini-bosses
* Bosses

Stages

* 6 full stages
* Unique terrain per stage
* Unique boss per stage
* Final multi-phase boss
* Hidden Rift Medals

UI

* Title screen
* Pause screen
* HUD
* Password screen
* Game over screen
* Ending screens

Audio

* Title music
* 6 stage tracks
* Boss music
* Final boss/escape music
* Ending music
* Sound effects

⸻

49. Example First 60 Seconds of Stage 1

0–10 Seconds

Open water path. Player can move and shoot freely. Two Skim Darts enter from the top.

Purpose: teach basic shooting.

10–20 Seconds

Four Skim Darts enter in a staggered line. A Power Chip appears after they are defeated.

Purpose: teach enemy waves and reward.

20–30 Seconds

First dock walls appear. Player must move through a wide center lane.

Purpose: introduce terrain.

30–40 Seconds

One Reef Turret appears on the left dock. It fires slow aimed pellets.

Purpose: teach dodging and pod blocking.

40–50 Seconds

Two Split Gulls enter from top-left and top-right, then split outward.

Purpose: introduce formation movement.

50–60 Seconds

A Weapon Capsule appears. The path narrows slightly.

Purpose: introduce weapon choice before the stage becomes harder.

⸻

50. Complete Enemy Table

Enemy	HP	Movement	Attack	Best Counter
Skim Dart	1	Straight dive	Contact	Any shot
Split Gull	1	V-pattern	Single bullet	Fan Shell
Mud Crawler	2	Terrain edge	Side pellet	Needle Cannon
Reef Turret	3	Stationary	Aimed pellet	Pod block
Iron Leech	2	Curving chase	Contact	Spark Net
Shellback	4	Slow forward	Armored front	Pod launch
Spore Pod	2	Drifts	Death burst	Drill Beam
Chain Mine	1	Stationary	Explosion	Careful shot
Signal Wasp	1	Side dash	Diagonal shot	Fan Shell
Gate Walker	8	Slow block	Alternating shots	Drill Beam
Rift Larva	2	Slow seek	Contact	Mine Wake
Core Eye	5	Stationary	Laser	Charge shot

⸻

51. Complete Boss Table

Stage	Boss	Core Mechanic
1	Dockmaw Barge	Shoot open mouth while blocking pellets
2	Mirror Manta	Avoid reflected shots, break wings
3	Lockjaw Engine	Navigate moving teeth and suction
4	Cinder Tread	Destroy detached tread pods
5	Storm Wraith	Identify real shadow before attack
6	Blackwater Core	Multi-phase pod timing and escape

⸻

52. Tone and Feel

The game should feel:

* Lonely
* Mechanical
* Oceanic
* Strange
* Precise
* Dangerous but fair

It should not feel:

* Random
* Overcrowded
* Color-dependent
* Overly complex
* Too fast to read

⸻

53. Development Priorities

First Priority

Build the core feel:

* Movement
* Shooting
* Collision
* Scrolling
* Anchor Pod
* One enemy
* One test stage

Second Priority

Add game structure:

* HUD
* Pickups
* Weapon power
* Stage scripting
* Boss framework

Third Priority

Add content:

* More enemies
* More stages
* More bosses
* Music and sound
* Passwords

Fourth Priority

Polish:

* Boss feedback
* Difficulty tuning
* Sprite flicker reduction
* Better terrain readability
* Sound priority tuning

⸻

54. Final Game Summary

Blackwater Rift is a compact monochrome top-down shooter built for the limitations and strengths of the Game Boy Pocket. Its central feature is the Anchor Pod, a detachable weapon and shield that gives the player tactical control without requiring complex inputs.

The game uses six distinct stages, five weapon types, twelve enemy families, terrain-based hazards, and memorable bosses. Its challenge comes from pattern learning, precise movement, weapon choice, and smart pod usage.

The ideal finished game feels like a lost Game Boy cartridge: simple to understand, hard to master, visually readable, and full of strong mechanical identity.

Q1: How would the design change if the game were a horizontal side-scroller instead of top-down?
Q2: What would the first playable prototype need to include to prove the Anchor Pod mechanic is fun?
Q3: How could the weapon and boss systems be simplified further for an actual Game Boy homebrew build?
