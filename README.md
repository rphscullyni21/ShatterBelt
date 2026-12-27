# SHATTERBELT

![Shatterbelt gameplay](preview.gif)

**Shatterbelt** is the new version of the Asteroids-style game I made for one of my computer science classes in community college. The original was on dynamic memory and classes
in C++ and SFML
([original code here](https://github.com/rphscullyni21/Computer-Science-II/tree/main/Asteroids)).
After the class, I worked with Claude (Anthropic's AI) to turn it into a full arcade game.

It's the same game at heart. The grey rocks, the yellow photon
torpedoes, the red explosion circle, the 10/20/40 scoring and the `Game Over!` screen with the
pulsing orange Y/N prompt are all still here. Now there are also waves, bosses, power-ups, combos,
screen shake, bloom, synthesized chiptune music and sound effects, and a lot of chaos.

The ship got a redesign too: the original white circle became a twin-engine fighter that keeps
the red nose stripe. It's built to be practical in a busy fight. The arrowhead shape shows your
heading at a glance, the hull matches the hitbox so what you see is what can get hit, bullets
come out of the nose gun, flames come out of the two engine nozzles, and red/green wingtip nav
lights show which way you're turning.

It's still C++ and SFML 3, like the original.

## How this was made

I want to be upfront about this: **A large chunk of the new version of this game was written by AI and at my direction, I'm not
so delusional to act like I did all of it myself**. I wrote the original Asteroids project for CS 162 on my own
([that code is here](https://github.com/rphscullyni21/Computer-Science-II/tree/main/Asteroids)).

The point of this project was an experiment. I wanted to see how far I could close the gap
between what my class project was and what it *could* be by working with an AI, since there's no
rule saying I can't. I'm not a game developer and I'm not trying to become one. This isn't a
portfolio piece claiming to show my own game dev skills. If you want to see what I can write on
my own, look at the original assignment. If you want to see what that same idea turned into
with an AI collaborator, that's this repo.

*Shatterbelt is an independent fan project and isn't affiliated with or endorsed by Atari.
"Asteroids" is a trademark of its owner and is used here only to describe the class
assignment this game grew out of.*

---

## Controls

Keyboard, mouse and gamepad all work. Every menu can be clicked with the mouse.

**Solo** (these are the defaults. Every action can be rebound, see Button map below)
| Keyboard | PlayStation pad | Xbox pad | Action |
|----------|-----------------|----------|--------|
| A D / ← → | Left stick / d-pad | Left stick / d-pad | Rotate |
| W / ↑ | R2 | RT | Thrust |
| Space / Z (hold) | Cross | A | Fire |
| Left Shift | Circle | B | Dash (you're invincible while dashing) |
| Q / X | Square | X | Bomb: screen-clearing shockwave |
| E / C | Triangle | Y | OVERDRIVE (when the meter is full) |
| S / ↓ | L1 | LB | Hyperspace (or the Wormhole once you buy it) |
| P / Esc | Options | Menu (Start) | Pause |
| F | R1 | RB | Tractor Beam (once you buy it in the Hangar) |
| F2 / F11 / M | | | CRT filter / fullscreen / mute |

**Mouse**: a crosshair follows the cursor and the ship turns to face it. Left click fires, right
click thrusts. You can turn the crosshair off in Settings > Controls.

**Weapon bar**: the square boxes along the bottom of the screen are Fire (crosshair), Dash
(double arrow), Bomb, Overdrive (lightning bolt), Hyperspace (spiral) and, once bought, Tractor
Beam (magnet). Each box fills up as it recharges and shows ammo or charge where that matters.
The tag on top of each box is the key or button it's bound to: a keycap on keyboard, a mouse
for click-to-fire, the cross / circle / square / triangle shapes on a PlayStation pad, and the
coloured A / B / X / Y on an Xbox pad. It follows whatever you last touched.

**Button map**: Settings > Controls > Button Map lists every action with a keyboard column and a
controller column. Pick one, press Enter, then press the new key or button. There's a Reset to
defaults row. PS4/PS5 and Xbox pads are detected and get their own layouts, on Windows and Linux.

**Couch co-op (2 players, one screen)**: pick PLAYERS: 2 on the title screen.
| | Player 1 | Player 2 |
|---|---|---|
| Fly | W A D | Arrow keys |
| Fire | Space | Right Ctrl, / or Numpad 0 |
| Dash | Left Shift | Right Shift or Numpad 1 |
| Bomb | Q | . or Numpad 2 |
| Overdrive | E | , or Numpad 3 |
| Hyperspace | S | ↓ |
| Tractor Beam | F | Numpad 4 or ' |

With one gamepad plugged in, it controls Player 2 (Player 1 keeps the keyboard). With two
pads, the first is Player 1 and the second is Player 2. In co-op you share lives (you get one
extra), bombs, score and power-ups. If one of you dies, the other keeps going while you respawn.
Each player can wear their own skin: in the Hangar, press 2, right-click or press Y on a pad to
equip a skin for Player 2.

On the title screen, use ↑/↓ and Enter (or the mouse, or a pad) to pick from START, MODE,
PLAYERS, HANGAR, ACHIEVEMENTS, SETTINGS and QUIT. Space always starts a run.
Leave it alone for a few seconds and an attract-mode demo plays itself.

---

## What's in it

### The title screen
Laid out like an old console title screen: a chunky pixel logo with a deep drop shadow (and a
shine that sweeps across it now and then), a header strip with your pilot level, the top
score and your shards, and one framed menu box with an arrow cursor. START GAME sits on top,
then the three pickers for the run (MODE, PLAYERS, DIFFICULTY: left/right to change), then
Hangar, Scoreboard, Achievements, Settings and Quit Game. Pixel-art planets hang in the
background, your ship idles next to the menu in its current paint job, and the Legends of the
Belt and logbook entries take turns on a ticker along the bottom. Under the box, a line explains whatever is
highlighted (the mode, co-op, the difficulty's taunt and rules...), with a random tip below it
that changes as you move around. The Hangar shows a tip for the selected upgrade too.

### Game modes
| Mode | What it is |
|------|------------|
| Arcade | Endless waves, a boss every 5th wave. The original. |
| Boss Rush | Nothing but bosses, back to back, getting stronger each round. You start at the life cap and get resupplied between fights. Its own high score table. |
| Daily Challenge | Two wave mutators stacked on every wave, and the combo changes every day (the title screen shows today's). Each day gets its own high score table. |

### Difficulty
Pick it on the title screen (DIFFICULTY, left/right). It's remembered between sessions.

| Level | Lives | What changes | Score |
|---|---|---|---|
| Easy | 4 (cap 4) | Slower rocks and enemy shots, bosses have 30% less health, twice the health pack drops | x0.75 |
| Medium | 3 | The standard game | x1 |
| Hard | 2 | Rocks and enemy shots 20% faster, bosses 30% tougher, half the health pack drops | x1.25 |
| Veteran | 1, ever | Like Hard and a bit more (bosses 50% tougher), **no health packs and no extra lives at all** | x1.5 |

Veteran means one life, period (even in co-op or Boss Rush): no extra lives from score, no 1UPs
(they turn into shields), no Extra Life or Second Wind perks. Each level sizes you up on the
title screen too ("DO YOU WANT A SIPPY-CUP TOO, YOU WIMP?"), and Veteran's line is in red.

### Achievements
23 achievements. Some pay out shards, and most unlock a ship skin you can't buy:
| Achievement | How | Reward |
|---|---|---|
| First Contact | Destroy your first rock | 25 shards |
| Rock Bottom | Destroy 1,000 rocks (all runs) | 300 shards |
| Combo King | Reach the x16 multiplier | Combo King skin |
| Motherslayer | Defeat the Motherrock | Lil Motherrock skin |
| Saucer Hunter | Defeat Saucerzilla | Stolen Saucer skin |
| Worm Food | Defeat the Rockworm | Rockworm Jr skin |
| Chain Reaction | Destroy 10 rocks in one second | Inferno skin |
| Untouchable | Clear 5 waves in a row without a hit | Ghost skin |
| Team Player | Reach wave 5 in co-op | Twin Star skin |
| Boss Rusher | Beat 3 bosses in one Boss Rush | Gladiator skin |
| Daily Grind | Score 10,000 in a Daily Challenge | 250 shards |
| Overdriven | Trigger Overdrive 10 times | 150 shards |
| Hoarder | Earn 5,000 shards in total | Diamond skin |
| Special Delivery | Beat 3 bosses in one Arcade run | Parcel Hauler skin |
| Mad Science | Defeat The Mirror | Garage Saucer skin |
| Pantheon | Defeat Zeus, Odin, Hera and Anubis (across any runs) | Starfarer skin |
| Boss Collector | Defeat 10 different bosses (across any runs) | Pulp Rocket skin |
| Snivelled | Make Lord Snivelton stop talking | 300 shards |
| Ad Blocker | Close 15 pop-up ads (all runs) | 300 shards |
| Good Samaritan | Rescue a stranded ally | 200 shards |
| Tourist | Land on 3 planets in one run | 250 shards |
| Grudge Match | Finish off a boss that ran away | 400 shards |
| Antivirus | Shoot down 25 computer viruses (all runs) | 400 shards |

### Pilot levels and level-up perks
Every kill earns XP at twice its base points (combo multipliers don't count, and wave bonuses count only a little), and XP carries over between runs. Your pilot level and XP bar
are in the top-left of the title screen. When you level up **mid-run, the game pauses** and
offers three perks. Buy one with shards, or skip and keep your shards for the Hangar. Cheap
perks or expensive ones, or nothing at all: it's your call.

| Tier | Perk | Effect | Cost |
|---|---|---|---|
| Ammo (this run) | Heavy Rounds | bullets hit 25% harder | 35 |
| | Overclock | fire 15% faster | 35 |
| | Bomb Hoarder | +1 bomb now, bombs drop more often | 45 |
| | Long Fuse | power-ups last 30% longer | 40 |
| | Combo Fuse | +0.6 s on the combo timer | 40 |
| | Piercing Rounds | bullets go through 1 more rock (max 2) | 50 |
| | Big Bullets | bullets 35% bigger (max 2) | 35 |
| | Long Range | bullets fly 30% farther (max 2) | 30 |
| | Shard Splitter | every rock drops +1 shard (max 3) | 45 |
| | Lucky Drops | power-ups drop 35% more often (max 2) | 40 |
| | Overcharge | Overdrive meter fills 25% faster (max 3) | 40 |
| Ship (this run) | Afterburners | +20% thrust and top speed | 140 |
| | Quick Dash | dash recharges 40% faster | 130 |
| | Wave Shield | free shield at the start of every wave | 180 |
| | Extra Life | +1 life right now (never offered when you're at the life cap) | 200 |
| | Rear Gunner | also fires a shot behind you | 120 |
| | Side Cannons | also fires left and right | 150 |
| | Shock Dash | dashing blasts nearby rocks and saucers (max 2) | 140 |
| | Second Wind | once per run, a hit that would end your last life gives you a shield instead | 220 |
| | Armor Plate | +1 armor hit every wave, stacks with Hull Plating (max 2) | 160 |
| | Big Boom | bombs hit bosses twice as hard and refill 30% Overdrive | 130 |
| Fallback | Salvage | +30 shards, free. Only shows up when everything else is maxed | 0 |
| Special (forever) | Wormhole Drive | offered from pilot level 10 (see below) | 1200 |
| | Wormhole Mk II | offered from pilot level 20 once you own the Drive | 2500 |

Run perks stack if you're offered the same one again, up to their max level, and the three cards are always three different perks. Shards you've picked up this run are
spent first, then your bank.

**Wormhole Drive:** the hyperspace button stops being a random teleport. It tears a wormhole
open and drops you 380 pixels straight ahead of your nose (wrapping around the screen), with
swirling portals at both ends, a "WORMHOLE!" callout and its own sound. Coming out of the exit
sends a blast that shatters small rocks, cracks big ones, hurts saucers and bosses and wipes out
enemy bullets. You're invincible for a moment after you come out. 4 second recharge.
**Mk II** makes the blast bigger and harder and the recharge 2.5 seconds.

### Tractor beam
Buy it in the Hangar (500 / 900 / 1600 shards for its three levels), then press F, R1 or RB. The ship
locks onto the nearest rock (never the biggest one, since that's the target), swings it around once,
and flings it. No aiming: the thrown rock homes in on the biggest rock on screen, or the boss if
there is one, or a saucer if it's the last rock. On impact it smashes the target, blasts anything
nearby, and pays out the points for both rocks. It gets its own slot on the weapon bar.

### Weapon evolutions
Perks from the level-up pop-up now have levels (ammo perks go to 3, Afterburners and Quick Dash
to 2, Wave Shield to 1). Max out both perks of a pair in one run and they fuse into an evolved
weapon for the rest of that run. Each perk card shows its level and which evolution it feeds, and
perks that are halfway to an evolution show up more often.

| Evolution | Recipe | What it does |
|---|---|---|
| Railstorm | Heavy Rounds 3/3 + Overclock 3/3 | Your gun fires rapid rail slugs that pierce every rock in line (not bosses) |
| Cluster Mortar | Bomb Hoarder 3/3 + Long Fuse 3/3 | Every 1.6 s it lobs a shell at the biggest rock (or the boss); it bursts into 8 mini bombs |
| Storm Crown | Combo Fuse 3/3 + Wave Shield 1/1 | 3 orbs circle your ship and chain lightning to nearby rocks; the chain grows with your combo |
| Comet Drive | Afterburners 2/2 + Quick Dash 2/2 | Your dash lasts longer, smashes through anything, and leaves a fire trail that burns rocks |

The concept art is in [packaging/weapon-evolutions.png](packaging/weapon-evolutions.png), and
Settings > Guide > Evolutions lists the recipes in game.

### Boss cutscenes
Every boss gets a short in-engine cutscene when it arrives: letterbox bars, a warning sweep, the
camera pushing in on the boss as it enters, and a name card with its own tagline. Press Enter
(or View/Back on a pad) to skip it.

### Pause menu
Esc, P or Start pauses at any time: Resume, Settings, Quit to Title or Quit Game (your shards from the run are kept either way). Both quits, and Quit Game on the title screen, ask "are you sure?" first (NO is selected by default).

### Settings
Open from the title screen or the pause menu. Six tabs (Tab, Q/E or the pad's bumpers switch):
- **Video**: fullscreen or windowed, window size (720p up to 1440p), CRT filter, bloom, particles
  (low for older PCs), FPS counter.
- **Audio**: music and sound volume.
- **Controls**: button map, steering speed (turning sensitivity), stick deadzone, mouse crosshair.
- **Gameplay**: trash talk (filthy / clean / off, see below), ghost wingman on/off, instant replay on/off.
- **Accessibility**: Reduced Flash Mode (see below), color-blind filter (protanopia, deuteranopia, tritanopia), screen shake
  (off / low / full), screen flashes (turn off for softer flashes), color fringing, motion blur.
- **Guide**: How to Play (shows your current bindings), Power-ups, and The Story.

Saved to `shatterbelt_settings.txt`. If the game stutters on your PC, turn bloom off and particles
to low.

### Loot boxes
Every so often a glowing crate drifts in (gold rocks drop them more). Shoot it or ram it to crack
it open, then fly over the star that pops out to grab the prize. Prizes: a shard jackpot, a double
power-up drop, +2 bombs, a full Overdrive meter, a shield, or an extra life. And, rarely:

- **GOD MODE**: 15 seconds of invincibility, ramming, double damage and faster fire. It can show up
  once per run. The odds go up when you need it and have earned it: 3% per box normally, 8% if
  you're on your last life *or* past half your best score, and 35% if both.
- **GHOST WINGMAN**: a translucent CPU ship that flies and shoots beside you for 30 seconds. It's
  most likely during boss fights (35%), rarer in normal waves (10%) and rare in Boss Rush (5%).
  It's strongest in Arcade, weaker in the Daily, and weakest in Boss Rush. In Arcade you can give
  it Hangar upgrades (below). Turn it off in Settings > Gameplay.
- **THE ANTIMATTER BOMB**: a legendary weapon only spoken about in myth. Roughly 1 box in 400,
  at most once per run. Grab it and the screen whites out for a few seconds, every enemy on
  screen is destroyed (you get all their points), you get a 20,000 point bonus, and your lives,
  bombs and Overdrive are topped off. With screen flashes turned off, the white-out is much softer.

### Instant replay
The game keeps the last 12 seconds of every run. On the Game Over screen, press R (or click
WATCH REPLAY) to watch it, then SAVE AS GIF writes `shatterbelt_replay_<date>_<time>.gif` next to
the game, ready to post anywhere. Turn recording off in Settings > Gameplay if you want.

### The story
The title screen now shows **Legends of the Belt** (the rare stuff worth chasing) and pages from
**the logbook**. The short version: Kessra was a planet until somebody built the first antimatter
bomb. What was left became the Shatterbelt, a ring of rock that never stops moving. Pilots fly it
for shards, crystal from Kessra's core. The big ones came later, and one of them ate a whole
planet. Old pilots swear a second bomb was built, and nobody knows where it drifts. The full
version is in Settings > Guide > The Story.

### Difficulty after the first boss
From wave 6 on (Arcade), each wave brings extra rocks that move faster, big rocks take more hits
(one extra per boss you've beaten, up to 3), and saucers show up sooner and shoot faster.

### Seeing what matters
Your ship is drawn on top of every effect, with a dark backing and a thin marker ring, so it
never gets lost in the glow. Lights and bloom are toned down overall, and they automatically
dim further when the screen gets crowded. **Reduced Flash Mode** (Settings > Access.) goes much
further: far fewer and softer lights, calmer colors, no screen flashes, no color fringing, no
motion blur, gentler shake, and no Disco mutator. It's meant to make the game easier on the eyes,
but it is not a medical guarantee for people with photosensitive epilepsy.

### Combos and scoring
- Original scoring kept: large rock 10, medium 20, small 40.
- Kill rocks within 1.6 s of each other to build a combo. Every 5 kills adds to the
  multiplier, up to **x16**.
- Combo milestones get shouted at you (ROCK AND ROLL!, STONE COLD!, GEOLOGICAL EVENT!...).
- Wave clear bonus, tripled if you didn't get hit, plus a speed bonus for beating par time.
  Clearing a wave brings up an arcade bonus tally (rocks smashed, wave bonus, time, no damage,
  total) that counts up line by line. Settings > Gameplay > WAVE RESULTS turns it off for a
  quick banner instead, if you just want to keep playing. Extra life every 30,000.
- **CONTINUE?** (Arcade mode): when your last life goes, a 10-second countdown lets you pay
  shards to keep going (250, then 500, then 1,000; three per run). You keep the wave, your
  upgrades and perks, but your score starts over. Your best stretch is what goes on the
  scoreboard. Any other key counts down faster; Esc or N gives up. Not on Veteran (obviously),
  and not in Boss Rush or the Daily.
- **Lives are capped at 3** (4 in co-op). Any extra life you'd get past the cap (score, 1UP, loot, perk) becomes a 15-second shield instead.
- Top 10 high scores per mode with 3-letter initials (type them, or pick letters with
  up/down on a pad), saved to `shatterbelt_scores.txt` and friends. SCOREBOARD on the title
  menu shows them, with left/right to flip between Arcade, Boss Rush and today's Daily.

### OVERDRIVE
Kills fill the meter. Press **C** when it's full: 8 seconds of invincibility, a 7-way
rainbow auto-fire plus homing missiles, ramming kills, double score, faster music and
the whole screen turns into a rave.

### Rock types
| Rock | What it does |
|------|--------------|
| Grey | The classic. Splits in two. |
| Explosive (red, glowing) | Blows up and takes nearby rocks with it. Chain reactions! It can hurt you too. |
| Gold | Takes 4 hits, runs away from you, worth 250 and always drops a power-up. |
| Ice | Shatters into 6 fast shards. |
| Angry (has a face) | Chases you. Its kids are also angry. |
| Splitter (purple) | Splits into 4 instead of 2. |
| MEGA | Huge, 7 hits, splits into 3 large rocks. |

### Power-ups (hexagons)
| | Power-up | |
|---|---|---|
| W | Spread Shot | 5-way fan |
| R | Rapid Fire | bullet hose |
| L | Mega Laser | continuous beam that pierces everything |
| H | Homing Swarm | seeking missiles |
| Z | Ricochet | bounces off walls and rocks |
| O | Black Hole Gun | fires an orb that collapses into a singularity and eats rocks |
| ? | Chaos Cannon | random weapon every shot, random colors, random everything |
| S | Shield | absorbs one hit |
| T | Time Warp | everything but you slows down |
| M | Mega Ship | your ship gets 3x bigger and rams rocks to death |
| D | Drones | two orbiting turrets |
| X | +1 Bomb | |
| 1 | 1UP | |
| C | Overdrive Charge | fills the meter |
| + | Health Pack | a white case with a green cross. +1 hull plating (up to 3 extra); if that's full, a life; if that's full too, a shield |

Health packs never come out of the random hexagon roll. Big rocks sometimes drop one (twice as
often when you're on your last life), saucers sometimes do, a boss always leaves one behind,
shooting down a boss's pit crew drops one, and some detours and allies hand them out.

### Shards, the Hangar, upgrades and skins
Smashed rocks, saucers and bosses drop **shards** (little glowing crystals). Fly near them to
collect them. Gold rocks and bosses drop a lot. You also get a wave bonus when a run ends.
Shards are saved between runs (in `shatterbelt_save.txt`), and you spend them in the
**Hangar** from the title menu.

**Upgrades** (permanent):
| Upgrade | Effect | Levels |
|---|---|---|
| Hull Plating | armor: shrug off 1 hit per wave per level (shown as orange pips next to your lives) | 3 |
| Bomb Bay | +1 starting bomb | 2 |
| Thrusters | +12% engine power and top speed | 3 |
| Hair Trigger | fire 10% faster | 3 |
| Power Cell | power-ups last 25% longer | 3 |
| Shard Magnet | pull shards and loot from farther away | 3 |
| Overdrive Core | Overdrive meter fills 25% faster | 3 |
| Dash Coils | dash recharges 25% faster | 2 |
| Auto-Shield | start every life with a shield | 1 |
| Wingman Firepower | ghost wingman hits 25% harder (Arcade only) | 3 |
| Wingman Shifts | ghost wingman stays 10 seconds longer (Arcade only) | 3 |
| Wingman Beacon | ghost wingman shows up more often in loot boxes (Arcade only) | 2 |
| Tractor Beam | grab a nearby rock, swing it round, and fling it at the biggest rock (or the boss). Recharges in 9 / 6.5 / 4.5 s | 3 |

**Ship skins** (cosmetic): Standard Issue, The Original (the CS 162 white circle with the red
line, for old times' sake), Crimson Ace, Stealth, Neon Runner, Gold Plated, Prism (rainbow),
plus 13 more that you can only unlock with achievements (see below), like Stolen Saucer, Lil
Motherrock (you're a rock with a face), Ghost and Diamond. Four of them are nods to classic sci-fi
ship types (all original designs): the **Parcel Hauler** (a scrappy delivery ship), the **Garage
Saucer** (a mad inventor's junk saucer), the **Starfarer** (a stately exploration cruiser with a
ring drive) and the **Pulp Rocket** (a 1950s fin-and-porthole rocket).

### UFOs
Big saucers spray bullets randomly. Small saucers aim. Both drop loot.

### Wave mutators
From wave 3 on, a wave can roll a modifier:
DISCO INFERNO, GRAVITY WELL, BULLET HELL, MEGA ROCKS, SPEED DEMON, EVERYTHING EXPLODES,
BOUNCE HOUSE, METEOR SHOWER, PINATA, LIGHTS OUT.

### Bosses (every 5th wave, seventeen of them, then they come back stronger)
The Motherrock always comes first. After that the other sixteen come in a shuffled order, a new
one every 5 waves with no repeats, until you've met them all and they start coming back as
stronger "MK2" versions. Boss Rush works the same way, just back to back.

Every boss has **its own voice and personality**. The voices are synthesized cartoon-style babble
(like characters "talking" in old adventure games, no recorded audio), each with its own pitch,
timbre and speed, and the boss's lines show up in a speech bubble. Each one also has a
**signature sound** that plays right before its unique attack, so you learn to hear what's coming.

- **THE MOTHERROCK.** A giant asteroid with a face and a deep rumbling growl. Spits rocks, fires
  rock rings, and charges at you.
- **SAUCERZILLA.** A mothership with an alien warble. Bullet spirals, a sweeping death ray, saucer
  reinforcements.
- **THE ROCKWORM.** A giant snake of asteroids that hisses like gravel. Only the head takes real
  damage, but you can shoot segments off it (and they turn into rocks).
- **THE DREADNOUGHT.** A warship the size of a town that sounds like one: klaxons, hydraulics, a
  booming ship's PA and hull-shaking clanks. Turret broadsides, a bow fan, launches saucers, and a
  keel cannon that sweeps straight down.
- **THE MAW.** A space monster that's all teeth. Its deep-sea moans pan around so you can't tell
  where they're coming from. Get close and its tentacles reach out and **slap** you: a slap knocks
  your armor clean off and still costs a life (or your shield). It also has a vortex that drags you
  toward its mouth, and it spits chunks.
- **ZEUS.** A deep, booming voice and a storm cloud. Lightning strikes are marked with a thin line
  a second before they hit, thunderbolts, a storm spiral, and a cross of lightning when he's angry.
  No screen flashes.
- **BARON VON BILLINGS.** A made-up billionaire villain with a posh laugh. Coin spirals, slow
  "eviction notices", lawyer drones, and a stock-crash chart that turns into a laser.
- **LORD SNIVELTON.** A tiny top hat, enormous dark brown sideburns, a greying beard and a nasal, whiny voice that never stops
  complaining about you ("WHY WOULD YOU DO THAT?!", "NOT THE SIDEBURNS!"). Teacup tantrums, streams
  of tears, homing complaint forms, and a stomping meltdown that sends out shockwaves.
- **ODIN.** One eye, a gravelly old voice, two ravens that circle and dive at you, rune circles
  that close in, and Gungnir: a spear throw that's marked before it flies.
- **HERA.** Queen of the gods, with an operatic voice and a peacock's shriek. Feather fans, peacock
  eyes that pop up around the screen and shoot at you, and a jealous glare beam.
- **ANUBIS.** A whisper and a temple gong. Scarab swarms, a sandstorm that blows you sideways, and
  circles of judgment: get out before they close.
- **THE HIVE QUEEN.** A buzzing chitter. Drone swarms, eggs that hatch into more drones if you
  don't shoot them in time, and acid spit.
- **IRONJAW.** A rude, boastful scrap robot head with a robotic voice and smoking exhaust stacks. Rocket fists you can't destroy (they
  hit like the Maw's slap), a sweeping optic beam, and a ground pound shockwave.
- **THE STARWHALE.** A cosmic whale that sings. Sonic rings, clouds of krill, and full-speed
  swim-bys across the screen.
- **THE FLYING DUTCHMAN.** The ghost ship of sailors' legend with a howling wind and a tolling bell. Broadsides, ghostly
  skulls, and it fades out (you can't hit it) and reappears somewhere else.
- **THE MIRROR.** A glass copy of your own ship that mirrors your position, fires your blaster
  back at you, sends out clones, and puts up a shield that reflects your shots.
- **SOLARIS.** A living star with a roaring voice. Curved solar flares (marked first), corona
  bursts and sunspots it flings at you. Every so often it winds up a **SOLAR FLARE**: the screen
  goes almost completely white (you can just make out faint outlines) and you're stunned for a
  few seconds. It throws out a couple of rocks first: hide behind one and you're in its shadow.
  A shield also burns away instead of you getting stunned. Reduced Flash Mode makes the white-out
  slower, dimmer and cream-coloured.

The bosses are our own characters; Zeus, Odin, Hera, Anubis and the Flying Dutchman come from
myth and legend.

### Pop-up ads (yes, really)
From wave 2, a pop-up ad now and then appears in the middle of space, because of course it does.
They're spoofs of things everybody hates, from made-up companies: a subscription for your
thrusters, a CAPTCHA that wants every square with an asteroid, the extended warranty people,
cookie banners, surge pricing, printer ink, "you are the 1,000,000th pilot!", a 48 GB shield
update, an ad-free plan that has ads, the space DMV, shrinkflation chips, hold music, a parking
meter that only takes coins from 1987, the 1% battery, reply-all email, terms and conditions,
"hot single stars in your area" (they're 6,000 kelvin) and a survey about being hit by a rock.
- **Shoot the little red X** to close it: points, shards and a "CLICK!".
- **Shoot the ad itself** and you've "clicked" it: thanks for your interest, here's another ad.
- They never hurt you, they fade out after a while, and they clear away when a boss shows up.
- Sometimes a wave ends with **an ad break**: "A WORD FROM OUR SPONSORS", a big billboard and a
  SKIP AD button that counts down from 3. Press fire to skip and you get 5 shards for watching,
  like every mobile game ever.

### Detours: the star chart, planets, allies and skills
After wave 2, and every few waves after that, a **STAR CHART** offers a side trip before the next
wave. Pick one of three, or fly straight on for 40 shards. Each detour is short and happens in
the same arena, so it stays an asteroids game:
- **Land on a planet.** Fly into the landing ring and a comic-book panel opens: somebody to meet
  and two or three things to say or do. There are seven places, all made up: Grandma Gorp's
  space diner (three-eyed grandma, mystery stew), Captain Kessler on Rock 7B (retired pilot,
  very long stories about the war with the space geese), the Department of Space Vehicles on
  Planet Bureaucra, Blorp's yard sale at the Shattermall, the Serenity Rock Spa, the Oracle on
  Kessra's last moon, and Truck Stop 9. Choices can give shards, hull plating, lives, bombs,
  shields, a skill or an ally, or send a couple of angry saucers after you next wave.
- **Distress call.** Fly into a stranded escape pod to hook it, then tow it to the beacon. Whoever
  was inside joins you for the rest of the run.
- **Space Post mail run.** Grab 6 parcels in 25 seconds. The last one needs a signature.
- **Master Zoomba's flight dojo.** Fly through 6 gold rings in time to learn a new skill.
- **Rubber duck season.** A bonus stage: four flocks of harmless rubber space ducks fly patterns
  across the screen. Shoot all 24 for a PERFECT bonus of 10,000.

**Allies** stay for the run and talk now and then:
| Ally | What they do |
|---|---|
| Barnaby, a space barnacle | +1 hull plating at the start of every wave |
| Byte, a robo-pup | fetches shards and power-ups toward you |
| Big Rig Bertha, a trucker | bolts a turret on your wing that shoots the nearest rock |
| Dr. Fizz, a space medic (has a website) | drops a health pack every 40 seconds |

**Skills** also last the run: Barrel Roll (dashing sprays a ring of shots), Scrap Sense (+50%
shards), Echo Shot (every 6th shot is a big piercing bolt) and Bomb Pockets (+1 bomb every wave).

### Arcade extras: challenge stages, warp holes, versus
- **Challenge stages** (Arcade, waves 3, 8, 13 and so on): no rocks, just 40 target drones
  swooping through in five formations. They don't shoot and can't hurt you. 100 points a hit,
  +1,000 for a whole formation, and hitting all 40 is a PERFECT: +10,000 and 60 shards.
- **Warp holes** (Arcade): sometimes one big rock hides a warp hole. It glitters a little if you
  look closely. Break it and fly into the swirl within 8 seconds to skip up to 3 waves (it never
  skips a boss; it drops you at the boss's door) and collect 120 shards and 1,500 points per wave skipped.
  At most two per run.
- **2-player VERSUS** (PLAYERS on the title: 1, 2 CO-OP, 2 VERSUS): both pilots fly the same
  rock field with their own lives, scores, shields and armor, and your shots hit the other ship (+2,500 a kill).
  No bosses, detours, level-up pauses or continues. The last pilot flying wins; Y is a rematch.
- **Boss themes**: every boss has its own chiptune theme, composed in code from a key, scale,
  tempo, chord loop, instruments and drum feel picked to suit it (the Baron gets a pompous
  march, the Starwhale something slow and sad, the Flying Dutchman a ghostly sea shanty).
- **A new sky every wave**: each wave gets its own random backdrop (pixel planets, some ringed,
  moons, a distant galaxy, the odd comet), drawn dim so it never looks like something to dodge.
  Reduced Flash Mode leaves it out.
- **God mode** flashes your ship through a palette of colours (gently in Reduced Flash Mode),
  and both the 1UP and god mode have their own sounds now.
- **Cheat codes**: Settings > CHEATS (from the title or the pause menu). The codes aren't written
  down anywhere, here included. Some hard achievements hand you one; the rest you'll have to guess.
  Cheats that change the gameplay switch off high scores and achievements while they're on.
  There may also be one or two easter eggs. We're not saying where.
- **Bestiary**: a second tab on the Achievements screen (left/right). Every boss you've beaten
  gets an entry with a jokey bit of lore; the rest stay as question marks.

### Bosses that heal and bosses that run away
- Once a boss is below about two thirds of its health, it now and then calls its **PIT CREW**: a
  little medic drone flies in with a battery. If it reaches the boss, the boss gets 12% of its
  health back. Shoot it down first and it drops a health pack for you.
- Sometimes a beaten boss doesn't blow up. It yells something ("I'M TELLING MY MOTHER!!"),
  limps, then rockets off the top of the screen. You get half the points and some loot, and it
  **comes back at the next boss wave**, 20% tougher and holding a grudge. Finish it that time
  for extra shards and the Grudge Match achievement. (Not in Boss Rush, and never the
  Motherrock or the Rockworm.)

### Computer viruses
The electronic bosses (Saucerzilla, the Dreadnought, Baron Von Billings, Ironjaw and the Mirror)
fire volleys of **virus packets**: little angry floppy-disk bugs that home in on you. Shoot one
for 150 points (DELETED!), or let your shield block it (FIREWALL!). If one gets you, a fake
"critical error" box pops up and your ship is infected for 8 seconds with one of these:

| Virus | What it does |
|---|---|
| REVERSE.EXE | Left and right swap (mouse pilots: the ship faces away from the crosshair) |
| LAG.DLL | Engines and steering slow way down |
| POPUP.VBS | Pop-up ads keep opening around you, even mid-boss |
| JAMMED.SYS | Your guns fire slower and sometimes just go *click* |
| GLITCH.SCR | The screen tears and your ship blinks a few pixels sideways |
| MINER.BAT | Mines "RockCoin" with this run's shards and drains your overdrive |
| STICKY.KEY | Thrust is stuck on |

Every dash **defrags** 2.5 seconds off, a health pack cures it on the spot, and Byte the space
dog chews through viruses faster (5.5 s).

### Trash talk
Everybody is rude now. Bosses taunt you when they hit you, kill you, infect you, get healed, or
when you bomb them or stop shooting. Your allies are on your side but still give you hell, and
when nobody else is around, **DEBBIE**, your ship's onboard computer, heckles you herself.
It swears a lot, so there's a setting (Settings > Gameplay > Trash Talk):
**FILTHY** (default), **CLEAN** (the swears become comic-book grawlix like #@$%!) or **OFF**.
No slurs and nothing sexual: it's cartoon villains yelling at a spaceship.

### Comic-book sound effects
Big explosions now and then throw up a comic-book starburst: KRAK!, BLAMMO!, KA-POW!, ZZZAP!,
KABLOOIE! and friends. Bombs go WHOOOOM!, closing an ad goes CLICK!, an armor hit goes CLANK!, dying goes OOF!

### Juice
Screen shake, hit-stop, slow motion on death, particles everywhere, bloom, chromatic
aberration, an optional CRT filter, and a parallax starfield. Every sound and both music
tracks are synthesized in code at startup (including every boss's voice), so there are no audio files.

---

## Building

### Easiest: CMake (any OS)
```
cmake -S . -B build
cmake --build build --config Release
```
If SFML 3 isn't installed, CMake downloads and builds it for you (takes a few minutes the
first time). Run `build/shatterbelt` (or `build\Release\shatterbelt.exe`).

### Same way as the original assignment (g++ with your own SFML 3)
```
g++ -std=c++20 -O2 src/main.cpp src/game.cpp src/render.cpp src/meta.cpp src/audio.cpp -I "SFML/include" -L "SFML/lib" -lsfml-graphics -lsfml-window -lsfml-audio -lsfml-system -o shatterbelt
```
Keep the `assets` folder next to the executable. On Windows, copy the SFML `.dll` files next
to the `.exe` too (including `sfml-audio-3.dll`, which the original didn't need).

### Testing flags
`--wave N` starts on wave N (every 5th wave is a boss), `--demo` starts an autopilot run,
`--mutator N` forces a mutator (1 to 10), `--lives N`, `--hangar 0|1` opens the Hangar, `--mute`,
`--players 2` (co-op), `--level N` (start at pilot level N), `--mode 0|1|2` (arcade, boss rush, daily), `--bot` (a real run flown by
the autopilot, so saves and achievements count), `--screen settings|achievements|scores`,
`--pad-labels 1|2` (show the weapon bar's PlayStation or Xbox button symbols without a pad),
`--prize N` (the first loot box opens early with prize N: 6 god mode, 7 wingman, 8 antimatter bomb),
`--evo N` (start with evolution N: 0 Railstorm, 1 Cluster Mortar, 2 Storm Crown, 3 Comet Drive),
`--end-after S` (end the run after S seconds, to test game over and the replay),
`--boss N` (the run's first boss is boss N, 0 to 16 in the order listed above; try `--mode 1 --boss 7`),
`--quest N` (start with a detour: 1 planet, 2 distress call, 3 mail run, 4 dojo, 5 ducks),
`--event N` (open planet N's comic panel, 0 to 6; with `--quest 1` it picks the planet),
`--screen chart` (with `--bot`, opens the star chart), `--ad N` (pop-up ad N appears at once, 0 to 17),
`--ad-break` (every wave clear has an ad break), `--flee` (beaten bosses always run away), `--boss-hp F` (bosses start at fraction F of their health),
`--ally N` (start with ally N: 0 Barnaby, 1 Byte, 2 Bertha, 3 Dr. Fizz), `--eyes` (a secret, you'll see),
`--virus N` (start infected with virus N, 0 to 6), `--talk N` (trash talk 0 filthy, 1 clean, 2 off),
`--difficulty N` (0 easy, 1 medium, 2 hard, 3 veteran), `--challenge` (every Arcade wave is a challenge
stage), `--warp` (every Arcade wave hides a warp hole; with `--bot` the autopilot takes it),
`--players 2 --versus` (versus mode), `--dump-themes DIR` (writes all 17 boss themes to WAV files and quits).
Every number on the command line is range-checked; a bad value is ignored.

---

## Project structure
```
src/
  constants.h   tuning values
  util.h        math, random, colors
  draw.h        batched shape drawing (circles, lines, glows, polygons)
  tables.h      power-ups, mutators, upgrades, skins, achievements, modes
  audio.h/.cpp  synthesizer, sound effects, the two music tracks
  game.h        all game objects and the Game class
  game.cpp      game flow, ship, weapons, rocks, UFOs, bosses, scoring
  render.cpp    world, HUD, menus, bloom + CRT post-processing
  meta.cpp      gamepad layouts + button map, mouse menus, modes, achievements, settings, save file
  replay.cpp    instant replay recording and the GIF encoder
  evolve.cpp    weapon evolutions (cluster mortar, storm crown, comet trail, the fusion banner)
  tractor.cpp   the tractor beam
  bosses2.cpp   the Dreadnought, the Maw, Zeus and Baron Von Billings
  bosses3.cpp   the ten newest bosses, plus speech bubbles, minions and hazards every boss shares
  ads.cpp       pop-up ads, the ad break, comic-book sound effects, a secret
  quests.cpp    the star chart, detours, comic panels, allies, skills, the boss pit crew
  virus.cpp     computer viruses from the electronic bosses
  talk.cpp      trash talk (bosses, allies, DEBBIE) and the clean-mode filter
packaging/
  shatterbelt.ico / .rc    the Windows .exe icon (icon_1024.png is the full-size art)
  main.cpp      command line + startup
assets/
  PressStart2P-Regular.ttf  (OFL, see OFL.txt)
  icon.png                  window and taskbar icon
```

## Save files and safety
The game never goes online and never runs other programs. It only writes a few text files next
to itself: `shatterbelt_save.txt`, `shatterbelt_settings.txt`, the score tables and any replay
GIFs you save. Saves are written to a temporary file first and then swapped in, so a crash or
power cut can't leave you with a half-written save. When the game reads those files back, it
checks every value (oversized files, negative or huge numbers, bad key bindings and junk lines
are ignored or clamped), so a damaged or hand-edited file can't crash it.

## What changed from the original under the hood
The assignment required raw `new`/`delete` and fixed pointer arrays, so that's how the
original was written. The remake uses `std::vector` of plain objects instead, since there
can be thousands of particles and hundreds of bullets at once. The `SpaceObject` class was
split into dedicated structs (Ship, Rock, Bullet, Ufo, Boss...) so each kind can have its
own behavior. Physics moved from per-frame to per-second units on a fixed 60 Hz timestep,
and the screen grew from 800x600 to 1280x720 (it scales to any window size).
