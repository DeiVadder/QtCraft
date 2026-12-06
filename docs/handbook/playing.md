# Basics

[Back to the contents](index.md)

**QtCraft:** [Getting started](#chapter-qtcraft-basics) · [Adventure guide](#chapter-qtcraft-advancements) · [Controls](#chapter-qtcraft-controls) · [Mining](#chapter-qtcraft-mining) · [Lush caves](#chapter-qtcraft-lush_caves) · [Building](#chapter-qtcraft-building) · [Crafting](#chapter-qtcraft-crafting) · [Furnace and fuel](#chapter-qtcraft-smelting) · [Brewing](#chapter-qtcraft-brewing) · [Food and hunger](#chapter-qtcraft-hunger) · [Farming](#chapter-qtcraft-farming) · [Bees and Honey](#chapter-qtcraft-bees) · [Boats](#chapter-qtcraft-boats) · [Signal Dust](#chapter-qtcraft-signal) · [Rails and Minecarts](#chapter-qtcraft-rails) · [Health and damage](#chapter-qtcraft-health) · [Fire](#chapter-qtcraft-fire) · [Weather](#chapter-qtcraft-weather) · [Villages](#chapter-qtcraft-villages) · [Villagers](#chapter-qtcraft-villagers) · [Trading](#chapter-qtcraft-trading) · [Archery](#chapter-qtcraft-archery) · [Explosives](#chapter-qtcraft-explosives) · [Nether blocks](#chapter-qtcraft-nether_blocks) · [Portals](#chapter-qtcraft-portals) · [Death and respawn](#chapter-qtcraft-death) · [The Nether](#chapter-qtcraft-nether) · [Experience](#chapter-qtcraft-experience) · [Starting in the Nether](#chapter-qtcraft-nether_start) · [Enchanting](#chapter-qtcraft-enchanting) · [Netherite](#chapter-qtcraft-netherite) · [The Charred Hydra](#chapter-qtcraft-charred_hydra) · [The Beacon](#chapter-qtcraft-beacon) · [The End](#chapter-qtcraft-end) · [Creatures](#chapter-qtcraft-creatures) · [The world](#chapter-qtcraft-world) · [Maps](#chapter-qtcraft-maps) · [Switching a world to a new generator](#chapter-qtcraft-generator_switch) · [Backpack](#chapter-qtcraft-backpack) · [Creative mode](#chapter-qtcraft-creative) · [Spectator mode](#chapter-qtcraft-spectator) · [Adventure mode](#chapter-qtcraft-adventure) · [Game rules](#chapter-qtcraft-rules) · [Commands](#chapter-qtcraft-commands) · [Multiplayer](#chapter-qtcraft-multiplayer) · [Texture packs](#chapter-qtcraft-texture_packs) · [Music](#chapter-qtcraft-music)

## QtCraft

### <a id="chapter-qtcraft-basics"></a>Getting started

**What to do**

QtCraft is a world of blocks. Collect them, build with them, craft tools, smelt metal and stay alive: creatures come out at night and hunger grows while you work. Once you have diamonds, mine obsidian and build a portal into the Nether. There you search a fortress for ember rods to brew potions and for the skulls of charred skeletons, dig for ancient debris to make netherite, and with three skulls you summon the Charred Hydra, whose star lights a beacon.

**The first day**

- Break a few logs of a tree with your hand (hold the left mouse button).
- Open the inventory (E) and turn the logs into planks, then planks into sticks and a crafting table.
- Place the crafting table and use it (right mouse button) to make a wooden pickaxe.
- Mine stone for a stone pickaxe and look for coal: coal and a stick make torches.
- Build a shelter before the night; a day lasts 600 s.

**This handbook**

Press H / F1 at any time. Every block, item, creature and biome has a page with its values, its recipes and links to where it comes from and what it is used for. In the inventory, the furnace and chests, point at an item and press H / F1 or click the small ? on it.

**See also**

[Oak log](blocks.md#block-qtcraft-oak_log), [Crafting table](blocks.md#block-qtcraft-crafting_table), [Wooden pickaxe](tools.md#item-qtcraft-wooden_pickaxe), [Torch](blocks.md#block-qtcraft-torch)

### <a id="chapter-qtcraft-advancements"></a>Adventure guide

**Your next step**

The adventure guide is a tree of advancements that leads you from your first log of wood through tools, shelter, iron and farming to villages, enchanting and diamonds, and from there through a portal of obsidian into the Nether: to its fortresses and bastions, to ember rods and brewing, to netherite, to the Charred Hydra and the beacon. Each advancement says what to do and links to the page of the handbook that explains it. The server notes what you have reached and keeps it with your player, also in multiplayer.

**Reaching an advancement**

When you reach an advancement a small notice slides in at the top right: "Advancement made!" for an ordinary step, "Goal reached!" for a goal and "Challenge complete!" for a challenge. The other players read in the chat that you made it (the game rule announceAdvancements switches this off). The whole tree opens with J (a key of its own in the controls) or Advancements in the pause menu: the tabs Overworld, The Nether, The End, Adventure and Husbandry on the left with how many of their advancements you reached (Ctrl+Tab or the shoulder buttons switch them), a check mark on what you reached, a count like 2/4 on what you reached in part, and hidden advancements only once you reach them. Point at an advancement or move the focus to it to see its description and criteria, click it to open its handbook page; drag or scroll to move the tree, Ctrl and the wheel or + and - zoom.

**The /advancement command**

Operators grant or take back advancements with /advancement grant <player> <advancement> and /advancement revoke <player> <advancement> (everything for all of them) and see what a player has reached with /advancement query <player> [advancement].

**See also**

[Crafting table](blocks.md#block-qtcraft-crafting_table), [Iron ingot](items.md#item-qtcraft-iron_ingot), [Diamond](items.md#item-qtcraft-diamond)

### <a id="chapter-qtcraft-controls"></a>Controls

**Keys and mouse**

- **Mouse**: look around (click into the window first), or **↑ ← ↓ →**
- **W A S D**: walk, **Space**: jump or swim up, **Shift**: sneak, **Ctrl**: sprint
- **Left mouse** or **F**: mine, attack a creature
- **Right mouse** or **R**: place, use, eat
- **Middle mouse** or **B**: pick the block you look at
- **Q**: throw one item, **Ctrl+Q**: the whole stack
- **1–9**, mouse wheel: choose the hotbar slot; hold **G** for the hotbar wheel and choose a slot by moving the mouse
- **E**: inventory, **T / Enter**: chat, **/**: command, **V / F5**: camera view, **H / F1**: handbook, **I / F3**: debug display (off, compact, full), **O / F4**: debug options, **Esc**: menu; in a single-player world it pauses the game until you return to it, unless other players are connected (the handbook and settings opened from the menu keep the pause)
- Every key except Esc can be changed under Settings → Controls.

**Mac keyboards**

On a Mac the keys F1–F12 control the brightness, Mission Control, the search and other system features, so the game does not receive them. Every action therefore has a letter key, for example **V** for the camera view and **H** for the handbook pages. To use the function keys in the game, hold fn or switch on “Use F1, F2, etc. keys as standard function keys” in the system settings (Keyboard → Keyboard Shortcuts → Function Keys). No key of the game uses Cmd, and keys pressed with Cmd do nothing in the game, because macOS keeps Cmd+Q, Cmd+H, Cmd+W, Cmd+Space and Cmd+Tab for itself: sprint is Option on a Mac, and Control+Q throws the whole stack. If you put an action on Control, note that Control with the arrow keys or Space switches desktops or the input source. Option+E, U, N and I are dead keys only while typing text; in the world they work as sprint plus that key.

**Gamepad**

A gamepad (Xbox, PlayStation, Switch Pro and most others) steers the player while the game window has the focus, together with keyboard and mouse: a pushed stick moves you, otherwise the keys do. Buttons are named by their place, so the lower face button is A on an Xbox pad, Cross on a PlayStation pad and B on a Switch pad.
- **Left stick**: walk; the further you push it, the faster you walk
- **Right stick**: look around
- **Right trigger**: mine, attack a creature; **left trigger**: place, use, eat
- **Lower face button**: jump or swim up; press it twice quickly in creative mode to fly or land
- **Press the left stick**: sprint while walking forward
- **Press the right stick**: sneak on or off; while flying, hold it to descend
- **Left and right shoulder buttons**: previous and next hotbar slot
- **Right face button**: drop one item; hold it to drop the stack
- **Left face button**: take the block you look at into your hand: from your inventory, in creative mode from the catalogue as well
- **Upper face button**: inventory; **Start**: pause menu; **Back**: hold to see the players; while holding it, the upper face button takes a screenshot and the left one hides the HUD
- **D-pad**: up switches the camera view, down opens the chat, right the handbook; hold left for the hotbar wheel: point at a slot with the right stick and let go to take it

In the menus, the inventory and every other screen the d-pad or the left stick moves a golden ring from button to button and slot to slot; the lower face button presses or picks up and puts down, the right one goes back, the left one puts down a single item, the upper one moves a stack across, the shoulder buttons switch tabs and the right stick scrolls. On a slider or a number field, left and right change the value. A text field opens a keyboard on the screen (Shift gives each key its second character, for example ! and ? or capitals): the left face button deletes, the upper one types a space, Start finishes. As soon as you use the mouse or the keyboard again, the ring goes away.

The hints at the bottom show the buttons as your controller labels them: letters for Xbox and Switch pads, cross, circle, square and triangle for PlayStation pads, and for other pads a small diamond with the place of the button lit. When a controller connects or disconnects, a short notice says so; if the controller you play with disconnects in the world, the pause menu opens (not for a controller that only lies connected while you play with keyboard and mouse). With several controllers, the one you last pressed a button on is used.

**Settings → Controller** sets look speed, inverted looking, the dead zone and response curve of the sticks, the dead zone of the triggers and how far you pull them before they act, and vibration (the controller you play with rumbles when you are hurt, if it can). Each controller model can have its own settings (*Own settings*); otherwise it uses the settings for all controllers. The same controller over USB and over Bluetooth counts as two models. On Switch pads, too, the lower button (B) confirms and the right one (A) goes back, as the buttons sit on every other pad. Under *Buttons*, choose *Change* and press the new button on the controller; a button another action had is swapped. A key or a click cancels. In menus the buttons keep their places. *Radial menu only* hides the hotbar but for the slot in your hand: the hotbar wheel shows all slots.

**Moving**

You walk at 4.3 m/s, sprint at 5.6 m/s and sneak at 1.3 m/s; sneaking crouches (your view drops a little) and keeps you from walking off an edge higher than a slab, though not while jumping, flying, swimming or on a ladder. To sprint, press **Ctrl** while walking forward or tap **W** twice; the sprint lasts as long as you keep walking forward. The view widens a little while you sprint (Settings → FOV effects). Steps up to 0.5 m are climbed without jumping. In water you swim at 2.2 m/s.

**Screens**

In the inventory, furnace and chest screens a left click picks a stack up and puts it down (merging or swapping), a right click puts down a single item. The list on the right of the inventory crafts recipes directly.

**Interface size**

**Settings → General → Interface size** makes the HUD and every screen larger or smaller: 75 % to 200 % in steps of 25, or *Auto*, which picks the size from the window (a window of 1920 × 1080 gives 150 %, 2560 × 1440 gives 200 %). A screen never grows beyond the window: in a small window the screens stay as large as fits, and the number next to the choice shows the size in use; the HUD needs less room and may grow further. Screen readers find every button, slider, list and slot by its name (a slot by its item and count).

**Display**

**Settings → Display** sets how the window shows: *Window*, *Borderless fullscreen* (a window without frame covering the screen) or *Fullscreen*, and with several monitors the screen it uses; the game remembers the window's place. **F11** switches fullscreen on and back to the mode before. *VSync* waits for the monitor and avoids tearing; it applies after a restart. The *frame rate limit* (30 to 144 frames a second, or unlimited) keeps the graphics card cooler and quieter; VSync without a limit gives the smoothest picture. A second limit, 30 unless you change it, applies to the world behind the pause menu, to the character previews and while another window has the focus. The compact debug display names the limit in force.

**Settings → Graphics → Render mode** chooses the look of the world. *Classic* draws it as it always was. *Realistic* draws it with a wider range of brightness: mist gathers in valleys and low land and thins out above them, light sources, lava and the sun glow softly into their surroundings, and the brightest light rolls off gently instead of clipping. Caves stay clear of the mist. The sun casts shadows: trees, houses, creatures and cliffs darken what lies behind them, light falls through the gaps of leaves, the shadows grow long towards evening, and on clear nights the moon casts faint ones; the shaded side turns slightly blue, sunlight at dusk warm. Corners, the ground under creatures and the shade under overhangs darken softly, and a torch or lantern in your hand lights the area around you as you walk; so do lights other players carry and glowing fireflies. This light is only drawn: the light level of the world stays the same. *Realistic quality* chooses how much the graphics card spends: *Low* without the glow and the soft shade, with short shadows and a few moving lights, *Medium* and *High* with a wider glow, finer shade, sharper and longer shadows and more moving lights. *Exposure* makes the realistic picture darker or brighter. The realistic mode costs more graphics power than the classic one.

**Photo mode**

**P / F6** hides the HUD: the crosshair, the hotbar, the hearts, the chat lines, the labels and the outline of the block you look at, and the hand as well unless you switch that off under Settings → General. Press it again to show everything. **K / F2** saves a picture of the window as a PNG file in the folder *screenshots* next to your worlds, named after the date and time; a short notice tells you its name. On a gamepad hold **Back** and press the upper face button for a screenshot or the left face button to hide the HUD; the player list shows meanwhile, and the two buttons do nothing else.

### <a id="chapter-qtcraft-mining"></a>Mining

**Breaking blocks**

Hold the left mouse button on a block within 5 m. Each hardness point takes 1.5 s by hand; the right tool divides that time by its speed. Broken blocks drop their items, which you pick up by walking over them.

**Tools and levels**

Stone and ores need a pickaxe of a certain level: wood is level 1, stone 2, iron 3, diamond 4. With a weaker tool or none, mining takes 5 s per hardness point and drops nothing. Tools wear out with every block.

**Ores and raw metal**

Iron, gold and copper ore do not drop themselves but **raw metal**: raw iron, raw gold and two to five pieces of raw copper. A furnace smelts each piece into an ingot. Nine pieces of raw metal pack into a block of raw metal for storage, which crafts back into nine. Copper ore is common from deep below up into the mountains, iron lies below the middle heights, gold only deep down. Coal, diamonds, lapis lazuli, emeralds and Signal Dust drop their gems and dust directly.

**Dripstone caves**

Far inland and deep under the surface some caves are **dripstone caves**: thick columns of dripstone block hang from their ceilings and stand on their floors, clusters of stalactites and stalagmites cover the rock around small pools of water, and single spikes of pointed dripstone grow on every wall. A stalactite under a dripstone block with water above it slowly grows longer, or the stalagmite below it grows towards it until the two tips merge. Water or lava above the block a stalactite hangs from drips from its tip: a cauldron up to eleven blocks below fills with water level by level, an empty one with lava at once. Mud above a stalactite dries into clay. A stalactite falls when its hold breaks and hurts whatever it hits for six points; landing on the tip of a stalagmite adds two and a half blocks to the fall and doubles its damage.

**Amethyst geodes**

Deep underground, about one chunk in 24 holds an **amethyst geode**: a hollow ball in a shell of smooth basalt, calcite and amethyst, often cracked open to one side. Some of its walls are **budding amethyst**: on random ticks it grows buds into the free cells around it, from a small, a medium and a large bud to an **amethyst cluster**, which glows faintly. A cluster broken with a pickaxe drops four **amethyst shards** (fortune adds more), otherwise two; buds drop nothing without silk touch, and budding amethyst never drops, not even with silk touch, and breaks when a piston pushes it. Four shards make a block of amethyst, which chimes when a projectile hits it. Four shards around a glass make two **tinted glass**, which lets you see through but keeps all light out. Two shards over a copper ingot make a **spyglass**: hold the use button to look ten times closer.

**See also**

[Wooden pickaxe](tools.md#item-qtcraft-wooden_pickaxe), [Stone pickaxe](tools.md#item-qtcraft-stone_pickaxe), [Iron pickaxe](tools.md#item-qtcraft-iron_pickaxe), [Diamond pickaxe](tools.md#item-qtcraft-diamond_pickaxe), [Iron ore](blocks.md#block-qtcraft-iron_ore), [Diamond ore](blocks.md#block-qtcraft-diamond_ore), [Copper ore](blocks.md#block-qtcraft-copper_ore), [Raw iron](items.md#item-qtcraft-raw_iron), [Raw copper](items.md#item-qtcraft-raw_copper), [Dripstone block](blocks.md#block-qtcraft-dripstone_block), [Pointed dripstone](blocks.md#block-qtcraft-pointed_dripstone), [Lava cauldron](blocks.md#block-qtcraft-lava_cauldron), [Amethyst shard](items.md#item-qtcraft-amethyst_shard), [Amethyst cluster](blocks.md#block-qtcraft-amethyst_cluster), [Budding amethyst](blocks.md#block-qtcraft-budding_amethyst), [Tinted glass](blocks.md#block-qtcraft-tinted_glass), [Spyglass](items.md#item-qtcraft-spyglass)

### <a id="chapter-qtcraft-lush_caves"></a>Lush caves

**Finding lush caves**

Lush caves lie deep below damp land, from about 25 to 115 blocks under the surface. Above them an azalea tree often stands on the grass; its rooted dirt and hanging roots reach down through the rock into the cave.

**Moss**

Moss covers floors and ceilings. Bone meal on a moss block spreads moss over the stone and dirt around it and grows grass, moss carpets and azaleas on it. Two moss blocks side by side make three moss carpets; moss with cobblestone or stone bricks makes their mossy kind.

**Azaleas**

Azaleas only grow into a tree with bone meal, then into an azalea tree with a bent oak trunk, azalea leaves and flowering leaves, standing on rooted dirt. A hoe turns rooted dirt into dirt and drops hanging roots; bone meal on rooted dirt grows hanging roots below it.

**Cave vines and glow berries**

Cave vines hang from mossy ceilings and grow downwards; now and then a new piece carries glow berries, which shine with light 14. Use a vine with berries to pick them; bone meal makes a vine bear berries. Glow berries are a snack and plant a new vine on a ceiling.

**Dripleaves and spore blossoms**

Clay pools hold small and big dripleaves. A big dripleaf carries you, but stand on it and after half a second it tilts, after one more it drops you, and five seconds later it rises again. Bone meal makes it grow a block taller; on a small dripleaf it grows a big one. Spore blossoms hang from the ceilings and drop green spores.

**Axolotls**

Axolotls live in the water of lush caves. On land they dry out after five minutes. Catch one with a water bucket and pour it out elsewhere; a bucket of cod or salmon makes two of them fall in love.

**Glow lichen**

Glow lichen grows in every cave deep below the surface, not only in the lush caves: thin glowing patches on the walls and ceilings that light the dark a little (light level 7). It breaks into nothing; mined with silk touch it can be placed on any side of a block, and bone meal spreads it to a free side nearby.

**See also**

[Lush caves](biomes.md#biome-qtcraft-lush_caves), [Moss block](blocks.md#block-qtcraft-moss_block), [Moss carpet](blocks.md#block-qtcraft-moss_carpet), [Azalea](blocks.md#block-qtcraft-azalea), [Flowering azalea](blocks.md#block-qtcraft-flowering_azalea), [Azalea leaves](blocks.md#block-qtcraft-azalea_leaves), [Flowering azalea leaves](blocks.md#block-qtcraft-flowering_azalea_leaves), [Rooted dirt](blocks.md#block-qtcraft-rooted_dirt), [Hanging roots](blocks.md#block-qtcraft-hanging_roots), [Cave vines](blocks.md#block-qtcraft-cave_vines), [Cave vines with glow berries](blocks.md#block-qtcraft-cave_vines_lit), [Glow berries](food.md#item-qtcraft-glow_berries), [Spore blossom](blocks.md#block-qtcraft-spore_blossom), [Big dripleaf](blocks.md#block-qtcraft-big_dripleaf), [Big dripleaf stem](blocks.md#block-qtcraft-big_dripleaf_stem), [Small dripleaf](blocks.md#block-qtcraft-small_dripleaf), [Axolotl](creatures.md#mob-qtcraft-axolotl), [Bucket of axolotl](items.md#item-qtcraft-axolotl_bucket), [Glow lichen](blocks.md#block-qtcraft-glow_lichen)

### <a id="chapter-qtcraft-building"></a>Building

**Placing blocks**

Use the held block on a face (right mouse button) to place it next to that face. Stairs and furnaces turn by your view, slabs and stairs go high or low by where you click, torches and ladders hang on the face you click. Tall grass is replaced by what you place into it.

**Support**

Torches, ladders, lamps, doors and plants need something to stand or hang on. When it goes, they break and drop. Sand and gravel fall when nothing is below them.

**Building parts**

Many materials come as stairs, slabs, walls, fences and gates. Fences, walls and panes connect to their neighbours. Doors, trapdoors and gates open and close when used; sneak to place a block against them instead.

**Stair corners**

Stairs next to stairs form corners by themselves, as roofs need them: a stair turned across in front of another (on the side it climbs to) makes that one an outer corner with a quarter step, a stair turned across behind it an inner corner with three quarters. Stairs in a straight row stay straight, and only stairs of the same half (both upright or both upside down) join. Every corner keeps changing with its neighbours.

**Vertical slabs**

Every material with slabs also has vertical slabs: three slabs on top of each other in the crafting grid give three, one vertical slab gives a slab back. A vertical slab leans against the face you click; placed on a floor or ceiling it stands on the far side of the cell as you look. A second vertical slab facing the other way, or one placed on the open side, fills the cell; broken, it drops both.

**Lying logs and stripped wood**

Logs, wood, stripped logs and bone blocks lie along the face you click: on a top or bottom face they stand upright, on a side face they lie towards it, with the rings at their ends. Use an axe on a log or on wood to strip its bark; it keeps lying the way it did and nothing drops.

**Signs**

A sign stands on the floor, turned towards you in sixteen steps, or hangs on the side of a block. When you place it, a screen opens for its text: four lines of up to 15 characters each. Everyone near it can read the text; use the sign again to change it, and sneak to place a block against it instead. Use a dye on a sign with text to colour the text in that dye's colour (one dye; none in creative mode, and none if the text already has that colour); the text starts black. Six planks over a stick make three signs.

**See also**

[Oak stairs](parts.md#block-qtcraft-oak_stairs), [Cobblestone wall](parts.md#block-qtcraft-cobblestone_wall), [Oak fence](parts.md#block-qtcraft-oak_fence), [Oak door](blocks.md#block-qtcraft-oak_door), [Ladder](blocks.md#block-qtcraft-ladder), [Torch](blocks.md#block-qtcraft-torch), [Oak vertical slab](parts.md#block-qtcraft-oak_vertical_slab), [Oak log](blocks.md#block-qtcraft-oak_log), [Stripped oak log](blocks.md#block-qtcraft-stripped_oak_log), [Oak Sign](blocks.md#block-qtcraft-oak_sign), [Glow ink sac](items.md#item-qtcraft-glow_ink_sac)

### <a id="chapter-qtcraft-crafting"></a>Crafting

**The crafting grid**

The inventory has a 2 × 2 grid; a crafting table within 5 m opens 3 × 3. Lay out the ingredients as the recipe shows (shaped recipes may sit anywhere in the grid and be mirrored, shapeless ones in any order) and take the result. Leaving the screen puts the grid back into the inventory.

**Recipe list and groups**

The inventory lists what you can make right now; a click crafts it. Some recipes ask for a group such as any planks or coal or charcoal: every item of the group fits.

**The stonecutter**

A stonecutter cuts one stone block at a time into the shapes of its family without loss: two slabs or two vertical slabs, one stair or one wall per block, and the cut and chiseled variants (stone into stone bricks and chiseled stone bricks, sandstone into cut and carved sandstone, and on into their shapes). Use it and put stone into the slot on the left; the middle shows what it becomes. Choose a result and take it from the slot on the right, which uses up one block; shift-click takes as many as the stone and the room in your inventory allow. Another stone in the slot clears the choice. Whatever is left in the slot comes back to you when you close the screen. An iron ingot over three stone makes a stonecutter.

**See also**

[Crafting table](blocks.md#block-qtcraft-crafting_table), [Stick](items.md#item-qtcraft-stick), [Oak planks](blocks.md#block-qtcraft-oak_planks), [Stonecutter](blocks.md#block-qtcraft-stonecutter)

### <a id="chapter-qtcraft-smelting"></a>Furnace and fuel

**Smelting**

A furnace takes something to smelt on top and fuel below; the result appears on the right. It burns one fuel item at a time while it has work, and keeps working while you are away as long as its area is loaded. Breaking it drops what is inside.

**Smoker and blast furnace**

Two furnaces do one job each, twice as fast and burning their fuel twice as fast: the **smoker** (a furnace with four logs around it) cooks only food, the **blast furnace** (a furnace with five iron ingots and three smooth stone) smelts only raw metal. Everything else still needs the ordinary furnace. The table of furnace recipes shows which machines take each recipe.

**Campfire**

A **campfire** (sticks, coal or charcoal and three logs) gives light and cooks without fuel: use raw meat, fish or a potato on it to lay it on the fire, up to four at a time; after 30 seconds each pops off cooked. It hurts whoever stands in it but does not spread fire. Put it out with a shovel or a bucket of water (what lies on it drops) and light it again with flint and steel.

**Metals**

Every metal goes the same way: ore → raw metal → ingot in the furnace. Nine ingots make a storage block and one ingot makes nine nuggets; both craft back. Iron goes into tools, armour, buckets, rails, doors, bars and, with its nuggets, chains and lanterns; gold into golden tools and powered rails; copper into doors and trapdoors that open by hand and by signal, bars, chains and lanterns.

**See also**

[Furnace](blocks.md#block-qtcraft-furnace), [Coal](items.md#item-qtcraft-coal), [Charcoal](items.md#item-qtcraft-charcoal), [Iron ingot](items.md#item-qtcraft-iron_ingot), [Raw iron](items.md#item-qtcraft-raw_iron), [Copper ingot](items.md#item-qtcraft-copper_ingot), [Chain](blocks.md#block-qtcraft-chain), [Smoker](blocks.md#block-qtcraft-smoker), [Blast furnace](blocks.md#block-qtcraft-blast_furnace), [Campfire](blocks.md#block-qtcraft-campfire)

### <a id="chapter-qtcraft-brewing"></a>Brewing

**The brewing stand**

Craft a brewing stand from an Ember Rod and three stones and use it to open its screen. Ember Dust in the fuel slot gives the stand 20 brews. Put an ingredient on top and up to three bottles below: if the ingredient changes at least one of them, the brew runs for 20 seconds, then every bottle it fits changes and one ingredient is used up. Taking the ingredient away, changing it or taking the last fitting bottle stops the brew.

A hopper from above fills the ingredient, a hopper from the side fills bottles and fuel, and a hopper below takes the bottles out. A comparator reads how full the stand is.

**Base and effects**

Nearly every potion starts as a water bottle with nether wart, which makes an odd potion. An odd potion then takes the ingredient of the effect: sugar for swiftness, gilded melon slice for healing, spider eye for poison, magma cream for fire resistance, golden carrot for night vision, Ember Dust for strength, a wailer tear for regeneration and void membrane for slow falling. A fermented spider eye in a water bottle makes a potion of weakness. Other ingredients on water only give a plain potion, glowstone dust a thick one.

**Longer, stronger, thrown, turned**

Signal dust makes a potion last longer, glowstone dust makes it stronger but shorter; a potion is either one or the other. Gunpowder turns a potion into a splash potion, which reaches everyone around where it breaks, less with the distance. A fermented spider eye turns a potion around: swiftness into slowness, healing and poison into harming, night vision into invisibility.

**Lingering potions**

The shade dragon's breath lies on the ground as a violet cloud. Use a glass bottle near the cloud, wherever you aim, to fill it with shade breath; each bottle makes the cloud a little smaller. In a brewing stand, shade breath turns splash potions into lingering potions, and the empty bottle stays in the ingredient slot (or drops out while more breath is left).

A thrown lingering potion leaves a cloud of radius 3 where it breaks. After half a second it gives its effect to everyone in it, the thrower too, once a second at most: lasting effects for a quarter of their time, healing and harming at half strength. Each time it reaches someone it shrinks by half a block, and it shrinks by itself until it is gone after 30 seconds at the latest. Eight arrows around a lingering potion make tipped arrows.

**Water from the cauldron**

A water bucket fills a cauldron, and each glass bottle takes a third of it; a water bottle puts a third back and an empty bucket takes a full cauldron. Glass bottles also fill at any water.

**Witches and clerics**

Witches brew for themselves. Under water a witch drinks water breathing, burning fire resistance, hurt healing, and swiftness when the one she hunts is more than 11 blocks away; she stands still while she drinks. At you she throws slowness from 8 blocks or more while you are not slowed, poison while you have at least 8 health and are not poisoned, now and then weakness up close, and otherwise harming. Water breathing cannot be brewed yet; witches have it all the same.

A villager who claims a brewing stand becomes a cleric in a dark red robe. Churches and temples of villages in worlds of generator version 3 or newer have one at the altar.

**See also**

[Brewing stand](blocks.md#block-qtcraft-brewing_stand), [Ember Dust](items.md#item-qtcraft-ember_dust), [Nether wart](items.md#item-qtcraft-nether_wart), [Glass bottle](items.md#item-qtcraft-glass_bottle), [Bottled Shade Breath](items.md#item-qtcraft-shade_breath), [Lingering potion of poison](items.md#item-qtcraft-poison_lingering_potion), [Arrow of poison](items.md#item-qtcraft-poison_tipped_arrow), [Water bottle](items.md#item-qtcraft-water_bottle), [Cauldron](blocks.md#block-qtcraft-cauldron), [Fermented spider eye](items.md#item-qtcraft-fermented_spider_eye), [Gilded melon slice](items.md#item-qtcraft-gilded_melon_slice), [Golden carrot](food.md#item-qtcraft-golden_carrot), [Magma Cream](items.md#item-qtcraft-magma_cream), [Wailer Tear](items.md#item-qtcraft-wailer_tear), [Witch](creatures.md#mob-qtcraft-witch), [Potion of water breathing](items.md#item-qtcraft-water_breathing_potion)

### <a id="chapter-qtcraft-hunger"></a>Food and hunger

**Eating**

The food bar holds 20 points. Hold food and use it (right mouse button) to eat when you are not full. Walking, sprinting, swimming, jumping, mining, fighting and being hurt make you hungry: every 4 points of exhaustion cost one point of saturation (see below) or, when there is none left, one food point. Without saturation walking empties a full bar in about 124 min, sprinting in about 8 min; jumps, mining and fights cost a little extra. Healing one health point costs 0.5 points of saturation or food; the quick healing at a full bar costs 1.5 points of saturation.

**Saturation**

Besides food points every meal gives **saturation**, which the food bar does not show. Exhaustion uses it up first; only then does the bar go down. Hearty food gives more of it than snacks: cooked meat and fish keep you going much longer than raw meat, apples or melon slices, and the saturation never exceeds your food points. You start and respawn with a full bar and 5 points of saturation. The status effect **Saturation** fills both at once.

**Cake**

A **cake** (three milk buckets, two sugar, an egg and three wheat; the buckets come back empty) is placed like a block and eaten where it stands: each use while you are hungry eats one of its seven pieces for 2 food points, also with something else in your hand. Others can share it. Once placed it cannot be picked up again; breaking it gives nothing.

**Healing and starving**

With a full food bar and saturation left you heal quickly: one health point every 0.5 s, paid from the saturation. Otherwise with at least 18 food points you heal one health point every 4 s. With an empty food bar you lose one health point every 4 s, but hunger alone never takes you below 1.

**See also**

[Cooked porkchop](food.md#item-qtcraft-cooked_porkchop), [Raw porkchop](food.md#item-qtcraft-raw_porkchop), [Pig](creatures.md#mob-qtcraft-pig), [Cake](blocks.md#block-qtcraft-cake)

### <a id="chapter-qtcraft-farming"></a>Farming

**Farmland**

Use a hoe on grass or dirt with air above it to make farmland; every tilled block wears the hoe once (not in creative mode). Water within four blocks around it, at the same height or one above, keeps farmland wet. Without water it dries out; dry farmland without a crop on it turns back into dirt, and so does farmland under a full block. Walking and jumping on farmland do not trample it.

**Crops**

Plant wheat seeds, carrots or potatoes on farmland. Crops grow in stages on random ticks (each block gets one about every 68 s) while their chunk is loaded; time while the world is closed does not count. They grow twice as fast on wet farmland and need light of at least 9, from the sky or from lamps. Break a ripe crop for the harvest; an unripe one only gives back what was planted. Seeds come from tall grass. Growing wheat, carrots and potatoes are found only in the fields of villages: harvest a ripe plant there for your first carrots and potatoes (a zombie now and then drops one too).

**Pumpkins and melons**

Pumpkin and melon seeds grow into stems. A ripe stem puts its fruit onto a free neighbouring block of farmland, dirt or grass, one at a time; harvest the fruit and the stem grows another. Leave a free side next to every stem. A pumpkin gives four seeds, a melon slice one; pumpkins and melons also grow wild.

**Seeds plant themselves**

Seeds, carrots and potatoes lying on free farmland plant one of their stack by themselves (checked every 1 s, with a high chance). A stack whose own block is taken, or that holds more, plants into the free farmland right around it, one seed per check, so drops that merged into one stack still plant the whole patch. Flowing water carries dropped items along its current; still water does not. A field washed off with water from behind replants itself where the drops come to rest; collect the rest of the harvest.

**Bone meal**

A bone from a skeleton makes three bone meal. Used on a crop that is not ripe yet, it grows 2–5 stages at once; on a sapling it has a 45 % chance to let the tree grow right away, if it has room. Each use takes one bone meal, except in creative mode.

**Breeding animals**

Feed pigs with carrots or potatoes and sheep with wheat: a fed adult falls in love for a while and walks towards another one of its kind in love; two that see each other get a young one. Parents rest five minutes before they breed again; a young one grows up in twenty minutes, each feeding takes 10 % of that time off. Young animals leave nothing behind. Crowded places get no more young ones.

**Food from the farm**

Bread from three wheat, baked potatoes from the furnace, pumpkin pie from a pumpkin, sugar and wheat, melon slices and carrots to eat on the way. Carrots and potatoes are planted when used on farmland and eaten elsewhere.

**See also**

[Wooden hoe](tools.md#item-qtcraft-wooden_hoe), [Farmland](blocks.md#block-qtcraft-farmland), [Wheat seeds](items.md#item-qtcraft-wheat_seeds), [Wheat crop](blocks.md#block-qtcraft-wheat_crop), [Carrot](food.md#item-qtcraft-carrot), [Potato](food.md#item-qtcraft-potato), [Pumpkin stem](blocks.md#block-qtcraft-pumpkin_stem), [Melon stem](blocks.md#block-qtcraft-melon_stem), [Bone meal](items.md#item-qtcraft-bone_meal), [Bread](food.md#item-qtcraft-bread), [Pig](creatures.md#mob-qtcraft-pig), [Sheep](creatures.md#mob-qtcraft-sheep)

### <a id="chapter-qtcraft-bees"></a>Bees and Honey

**Bees**

**Bees** live in **bee nests** on oak and birch trees, most often in the plains and the flower valley. By day without rain they fly to flowers near their nest, hover at one until they carry yellow **pollen** and bring it home; on the way a bee with pollen now and then makes a crop below it grow. At night and in the rain they stay inside. A bee follows you when you hold a flower, and two bees fed with flowers get a young one.

**Nests and beehives**

A nest or **beehive** holds up to three bees. Craft a beehive from three planks, three **honeycombs** and three planks; bees without a home move in when they find it. Each bee that comes home with pollen fills the hive with honey, up to five levels; a comparator reads the level.

**Harvest**

A hive is full at the fifth level. Use **shears** on it for three honeycombs, or a **glass bottle** for a **honey bottle**; the hive is empty again. A honey bottle stills six points of hunger and cures **poison**. A dispenser with shears or bottles harvests a full hive in front of it.

**Smoke and anger**

Harvest a hive without a **lit campfire** at most five blocks below it, and the bees come out and attack you, together with every bee around. A bee you hit calls the others too. An angry bee stings once and poisons you; then it has lost its sting and dies within a minute. The smoke rises only through blocks without a solid shape.

**Moving a hive**

Break a nest or beehive with a **silk touch** tool to keep the bees and the honey inside its item; placed again, the hive has them back. Without silk touch the bees come out and the bees around attack you, even over a campfire, and a nest drops nothing. Pistons do not move hives.

**Honey blocks**

Four honey bottles make a **honey block**, and a honey block with four glass bottles gives them back. On honey you walk at two fifths of your speed and jump only half as high, and a fall onto it hurts only a fifth as much. Pressed against its side while you fall, you slide down slowly and the fall starts again where you leave it. One honey bottle also makes three **sugar**, and four honeycombs make a **honeycomb block**.

**Honey, slime and pistons**

Like a **slime block**, a honey block that a piston moves takes every block beside it along, and a sticky piston pulls the whole group back, up to 12 blocks. Honey and slime do not stick to each other: a machine made of a slime half and a honey half comes apart when only one half is pushed. Blocks that break instead of moving, immovable ones and hives stay behind.

**See also**

[Bee nest](blocks.md#block-qtcraft-bee_nest), [Beehive](blocks.md#block-qtcraft-beehive), [Honeycomb](items.md#item-qtcraft-honeycomb), [Candle](blocks.md#block-qtcraft-candle), [Honey bottle](food.md#item-qtcraft-honey_bottle), [Shears](items.md#item-qtcraft-shears), [Glass bottle](items.md#item-qtcraft-glass_bottle), [Campfire](blocks.md#block-qtcraft-campfire), [Honey block](blocks.md#block-qtcraft-honey_block), [Honeycomb block](blocks.md#block-qtcraft-honeycomb_block), [Slime block](blocks.md#block-qtcraft-slime_block), [Sticky Signal Piston](blocks.md#block-qtcraft-sticky_signal_piston)

### <a id="chapter-qtcraft-boats"></a>Boats

**Building and placing a boat**

Five planks of one kind of wood make a boat of that wood, laid out like a bowl. Use the boat on water to set it down on the surface, pointing the way you look; on the ground it goes on top of the block. One hit breaks a boat and it drops itself (not in creative mode). Boats float, rise to the surface when they are under water and fall where there is no water below them. A boat burns in a furnace like other wooden things.

**Driving**

Use a boat to get in and sneak to get out: you step onto the bank beside it, or onto the boat where there is no bank. The forward key paddles, the back key brakes and paddles slowly backwards, left and right turn the boat. A boat keeps its speed and its turn for a while when you let go and glides on, up to about eight blocks a second on water. On land it barely crawls, but on ice it slides faster than on any water. A boat never climbs a bank or a waterfall: it stops against blocks and falls down waterfalls. Your client moves your boat at once, so driving feels direct also on a distant server.

**Creatures in boats**

A boat has a seat in front for one creature. A creature that touches a boat with a free seat climbs in and sits there until the boat is broken. This way you take animals across water, or trap a monster. Fish, flying creatures and creatures wider than a boat stay out. Walking into an empty boat pushes it; boats push each other apart.

**See also**

[Oak Boat](items.md#item-qtcraft-oak_boat), [Birch Boat](items.md#item-qtcraft-birch_boat), [Spruce Boat](items.md#item-qtcraft-spruce_boat), [Jungle Boat](items.md#item-qtcraft-jungle_boat), [Cherry Boat](items.md#item-qtcraft-cherry_boat), [Packed ice](blocks.md#block-qtcraft-packed_ice)

### <a id="chapter-qtcraft-signal"></a>Signal Dust

**The wire**

Signal Dust comes from Signal ore deep below (an iron pickaxe or better). Laid on a block it becomes a wire: it connects to the dust next to it, climbs up the side of a block when nothing opaque lies on it, and runs down the side of a block that is not opaque. The signal only goes down a step from dust on a block that conducts signals (not glass, slabs or the Signal Dust block): dust on glass or an upper slab passes it up a stair but not down. A lone dust is a dot that powers all four sides; one connection makes a straight line that points on; more make corners and crosses. A signal starts with strength 15 and loses one per block of wire, so after fifteen blocks it is gone; a Signal Repeater starts it at 15 again.

**Powered blocks**

Full solid blocks like stone carry power on. A lever or button powers the block it hangs on strongly, a plate the block below, a Signal Torch the block above, a repeater the block in front. A strongly powered block powers dust and slots around it. Dust powers the block it lies on and the blocks its lines point at only weakly: a weakly powered block still powers lamps, pistons, doors, torches and repeaters next to it, but never other dust. Glass, pistons and slabs carry nothing.

**Sources**

A lever stays on or off. A stone button gives a signal for one second, a wooden one for one and a half. A wooden pressure plate is pressed by anything lying or standing on it, a stone one only by players and creatures; it springs back about a second after it is free. A Signal Torch is on unless its block is powered, two ticks after the change: an inverter. Switched on and off more than eight times within three seconds it burns out for eight seconds. A Small Signal Torch does the same with strength 7 and does not power a block above it, only a component sitting right on it. A Signal Repeater passes a signal from back to front after one to four steps of two ticks (use it to change the delay); a short pulse comes out as long as its delay, and a powered repeater pointing at its side locks it.

**Tripwire**

Hang a tripwire hook on the side of a block and a second one facing it up to 40 blocks away at the same height, then lay string between them on the ground: the string becomes tripwire and the hooks click into place. Whatever touches the wire (a player, a creature, an arrow, an item) sets both hooks off: they give strength 15 to the dust and components next to them and strongly into the block they hang on, until about half a second after the wire is free again. Tearing an armed wire off by hand sets the hooks off once; cut it with shears to take it away quietly. An iron ingot over a stick over planks makes two hooks, an iron nugget one.

**Trapped chest**

A trapped chest holds as much as a chest and gives as much signal as players are looking into it (at most 15), to the dust and components next to it and strongly into the block below. A comparator reads its contents like a chest's. Craft it from a chest and a tripwire hook.

**Slots**

What reacts to a signal is called a slot. A Signal Lamp lights at once and goes dark a moment after it loses power. Doors, trapdoors and fence gates open when their power comes and close when it goes; in between players still open and close them by hand. Iron doors and iron trapdoors open only by signal, not by hand.

**Pistons**

A powered Signal Piston pushes up to 12 blocks in front of it by one. Chests, barrels and furnaces move with everything in them. Plants, torches, dust and liquids in the way break; bedrock, obsidian and extended pistons stop it. Players, creatures, items and armour stands in the way are pushed along. A Sticky Signal Piston pulls the block in front of its head back when it retracts. A slime or honey block it moves takes the blocks beside it along; slime and honey do not stick to each other. A piston is not powered through its front. Levers, buttons, torches and dust on its back, sides, top or bottom stay when it extends; what hangs on the first pushed block or on a pulled block drops; on blocks further along it currently stays.

**Hoppers**

A Signal Hopper moves 2.5 items a second: it passes one item from its first slot that fits into the container its spout points at, then takes one from the container above it. Without a container above it collects items lying in its bowl or on the block above it, also through a slab, a carpet, farmland or any block that does not fill its cell; under a full block it collects nothing. Into a furnace it puts items from above into the input and from the side into the fuel slot (fuel only); from below it takes the furnace's output. Any signal locks it. A hopper with nothing to do rests until something around it changes, so idle hoppers cost nothing. Several hoppers that put items into one full container at the same time: the one from above first, then the others by item, equal items all or none.

**Comparators**

A Signal Comparator passes on the strength from its back, two ticks later. A chest, barrel, hopper, dispenser or furnace behind it (also behind one full block) gives its fullness instead: nothing in it is 0, otherwise 1 plus 14 times how full its slots are on average. Ripe wheat, carrots and potatoes are read too (0 to 15 by their stage). In compare mode a stronger side input (dust, a Signal Dust block, a repeater or comparator pointing at it) switches it off; in subtract mode the side input is taken off. Use it to switch the mode. A hopper sorter whose filter is read by a comparator needs an inverter to lock the hopper below the filter: a Signal Torch burns out when one kind of item comes at full hopper speed (eight times off within three seconds) and the filter then drains; a comparator in subtract mode with a lever behind it does not burn out (the showcase's sorter).

**Observers**

A Signal Observer watches the block in front of its face. When that block changes its state (placed, broken, a crop grows, dust changes its strength, a door opens), it sends a pulse of two ticks out of its back, two ticks later. Changes of what is inside a container do not count. Two observers looking at each other make a fast clock.

**Dispensers and droppers**

When their power comes, a Signal Dispenser and a Signal Dropper eject one item from a random slot four ticks later (powered like a piston, also through the block above). A dropper facing a container puts the item into it, otherwise it throws it out. A dispenser pours water and lava buckets, takes a liquid with an empty bucket, puts armour on a player or armour stand in front, shoots arrows and splash potions straight ahead and throws everything else out, also in front of a container. Seeds, carrots and potatoes are thrown, never planted: they plant themselves when they land on free farmland.

**Known quirks**

Pistons are also powered by whatever would power the block above them, but only notice it when a block next to them changes, or a Signal Torch or dust two blocks away (next to one of their neighbours): a piston can sit powered and still until then (a block update detector, BUD). The game rule quasiConnectivity switches this off for a world; a block can refuse it in its data, as the decoupled pistons, dispenser and dropper do: an anvil turns a whole stack of them into the ordinary ones and back for one Signal Dust chunk and one level per started 16 blocks. A pulse shorter than a piston's two-tick extension (down to one that comes and goes within a single tick) pushes the block and lets go of it: a sticky piston leaves its block one further (block spitting). Torch clocks burn out, and repeaters keep their delays.

**Same in every place**

A circuit behaves the same at every coordinate and in every rotation. Everything that switches in the same step decides on the world as it was before the step and switches together. When two pistons want the same block or cell in the same step, both stay where they are.

**On a server**

Circuits run on the server; everyone sees the same states. Levers, buttons and repeaters switch at most 5 times a second per player. The work of all circuits per tick is limited; a huge machine slows down instead of stopping the server.

**See also**

[Signal Dust](blocks.md#block-qtcraft-signal_dust), [Signal Dust chunk](items.md#item-qtcraft-signal_dust_chunk), [Signal ore](blocks.md#block-qtcraft-signal_ore), [Signal Torch](blocks.md#block-qtcraft-signal_torch), [Small Signal Torch](blocks.md#block-qtcraft-small_signal_torch), [Lever](blocks.md#block-qtcraft-lever), [Stone button](blocks.md#block-qtcraft-stone_button), [Oak pressure plate](blocks.md#block-qtcraft-oak_pressure_plate), [Signal Repeater](blocks.md#block-qtcraft-signal_repeater), [Signal Lamp](blocks.md#block-qtcraft-signal_lamp), [Signal Indicator Light](blocks.md#block-qtcraft-signal_indicator_light), [Note Block](blocks.md#block-qtcraft-note_block), [Target](blocks.md#block-qtcraft-target), [Daylight Sensor](blocks.md#block-qtcraft-daylight_sensor), [Tripwire hook](blocks.md#block-qtcraft-tripwire_hook), [Trapped chest](blocks.md#block-qtcraft-trapped_chest), [Signal Piston](blocks.md#block-qtcraft-signal_piston), [Sticky Signal Piston](blocks.md#block-qtcraft-sticky_signal_piston), [Decoupled Signal Piston](blocks.md#block-qtcraft-decoupled_signal_piston), [Decoupled Sticky Signal Piston](blocks.md#block-qtcraft-decoupled_sticky_signal_piston), [Signal Hopper](blocks.md#block-qtcraft-signal_hopper), [Signal Comparator](blocks.md#block-qtcraft-signal_comparator), [Signal Observer](blocks.md#block-qtcraft-signal_observer), [Signal Dispenser](blocks.md#block-qtcraft-signal_dispenser), [Signal Dropper](blocks.md#block-qtcraft-signal_dropper), [Decoupled Signal Dispenser](blocks.md#block-qtcraft-decoupled_signal_dispenser), [Decoupled Signal Dropper](blocks.md#block-qtcraft-decoupled_signal_dropper)

### <a id="chapter-qtcraft-rails"></a>Rails and Minecarts

**Laying track**

Rails need a solid block below them. A rail joins the rails beside it on its own: one neighbour makes a straight piece that points at it, two at a right angle make a curve, a line of three or four keeps the straight line (a branch does not bend it). A rail with a rail one block higher beside it rises towards it, so a track climbs and descends one block at a time. Where the neighbours decide nothing, a new rail runs the way you look. Rails behave the same in every direction.

**Minecarts**

Use a minecart on a rail to set it down. A cart keeps rolling along the track, round curves and over slopes: downhill it speeds up, uphill it slows down and may roll back, and it slowly loses speed on the flat (a ridden cart much more slowly than an empty one). At the end of a track it stops in front of a block and flies on otherwise (see below). Carts that run into each other pass their speed on; walking into a cart pushes it. A cart without rails under it stops after a short slide, or coasts far on ice. One hit breaks a cart; it drops itself.

**Riding**

Use a cart to get in and sneak to get out; you land beside it. While you ride, the forward key pushes the cart along the way you look. The server moves the cart and its rider, so everyone sees you ride the same way.

**Track ends and jumps**

A cart that reaches the end of a track with a block in front of it stops there. At an open end it keeps its speed and flies on: it falls, and off the top of a ramp it jumps. Where it lands it stops after a short slide, coasts far on ice, or, landing on a rail, rolls on along it with its speed along the track (landing across the track it stands until the next cart bumps it on). A rider flies with the cart and takes no fall damage.

**Pistons and carts**

A Signal Piston pushes a cart in front of its head or in front of the block it moves, like any other body; a piston pushing a line of rails moves the rails and the cart on them. A rider stays in the cart.

**Powered, detector and activator rails**

Three rails work with Signal Dust. A powered rail speeds a cart up while it gets power, up to the top speed, and brakes it to a stop while it does not; a cart standing on a powered rail with a block at one end starts away from the block. A detector rail gives a signal while a cart is on it; a Signal Comparator behind it reads the contents of a chest or hopper cart on it. An activator rail with power puts the rider out and stops a hopper cart pulling; without power it lets hopper carts pull again. Power given to one powered or activator rail passes along the line of rails of the same kind for eight rails, also up and down slopes, and goes when the power goes. These rails do not bend: where two rails meet at a corner they keep their line. Everything works the same in every direction.

**Chest and hopper carts**

A chest cart carries a chest: use it to open its screen like a chest. A hopper cart carries a Signal Hopper and pulls one item at a time from a container above its rail, or picks up items lying on its rail; it rests between items like a hopper. A Signal Hopper under a rail takes the items out of a chest or hopper cart standing above it, one at a time, and passes them on; Signal Hoppers can carry rails. Broken, a cart drops itself and what it carried. Carts keep their contents when their chunk is saved or unloaded.

**See also**

[Rail](blocks.md#block-qtcraft-rail), [Powered Rail](blocks.md#block-qtcraft-powered_rail), [Detector Rail](blocks.md#block-qtcraft-detector_rail), [Activator Rail](blocks.md#block-qtcraft-activator_rail), [Minecart](items.md#item-qtcraft-minecart), [Blue ice](blocks.md#block-qtcraft-blue_ice), [Minecart with Chest](items.md#item-qtcraft-chest_minecart), [Minecart with Signal Hopper](items.md#item-qtcraft-hopper_minecart), [Signal Piston](blocks.md#block-qtcraft-signal_piston)

### <a id="chapter-qtcraft-health"></a>Health and damage

**Health**

You have 20 health points, shown as hearts. Falls deeper than 3 m cost one point per further metre; landing in water or on a ladder is safe. Hostile creatures, lava and starving hurt as well. After a hit you cannot be hurt for 0.5 s, unless a later hit is stronger than the strongest so far: it deals only the difference. Creatures are protected the same way.

**Air under water**

With your head under water you hold your breath for 15 s. While you are under water and until your breath is full again, 10 bubbles above the food bar show the air left; each bubble pops as it goes. Once the air is gone you lose 2 health points every second until you surface (death message: drowned). Out of the water the air comes back within 3.75 s. In creative and spectator mode you need no air. Creatures that walk drown as well; creatures that swim or dive, fish, drowned, zombies, husks, skeletons, strays and golems do not. The game rule `drowningDamage` switches the damage off.

**Fighting**

Left-click a creature within 4 m to hit it, at most every 0.4 s. Swords and axes deal more damage than the hand; every hit knocks the target back.

**Status effects**

Some attacks leave an effect that lasts a while. Next to the hearts a box shows each effect with its picture, name and the time left. Poison, from the bite of a cave spider, takes one health point every 1.25 s (faster at higher levels) but never your last one, and turns the hearts green. Armour does not help against it. Effects end with time or when you die; zombies, skeletons and spiders are immune to poison.

**Kinds of effects**

Speed makes you walk 20 % faster per level, slowness 15 % slower. Strength adds 3 points to your blows per level, weakness takes 4 away. Regeneration gives back a point every 2.5 s, twice as often per level. Instant health gives 4 points at once and instant damage takes 6, twice as much per level; on the undead they work the other way round. Resistance takes 20 % off every hit per level. Fire resistance keeps fire, lava and magma from hurting you, water breathing keeps your breath under water, and night vision shows the world as bright as by day. Under invisibility your body vanishes, and creatures notice you only from very close by; every piece of armour you wear gives you away from further off, because armour and what you hold stay visible. Jump boost makes you jump higher and fall one block further unhurt per level, slow falling lets you sink gently without any fall damage, and haste makes you mine 20 % faster per level. Wither hurts like poison, turns the hearts black and can kill. Absorption adds golden hearts above your own, 4 points per level; hits take them first and they do not grow back.

**See also**

[Iron sword](tools.md#item-qtcraft-iron_sword), [Zombie](creatures.md#mob-qtcraft-zombie), [Lava](liquids.md#block-qtcraft-lava), [Drowned](creatures.md#mob-qtcraft-drowned), [Spider eye](items.md#item-qtcraft-spider_eye)

### <a id="chapter-qtcraft-fire"></a>Fire

**Burning**

Fire stands on a solid block or next to a flammable one, and it lights everything around it with light 15. About every 1.5 to 1.95 seconds it takes a step and grows older; after 45 steps at the latest it goes out. Without a flammable block next to it, it goes out after 9 steps, so fire on stone or sand burns down quickly. Fire whose ground or fuel goes away goes out at once, and water flowing in washes it away. Breaking fire puts it out.

**Lighting fire**

Flint and steel lights fire in front of the face of a block you use it on, if fire can stand there: on a solid block or next to a flammable one. Each fire wears it by one use; in creative mode it does not wear. A Signal Dispenser holding flint and steel lights the cell in front of it when it fires; if nothing can burn there, the flint and steel stays inside. Lava now and then sets fire to the air right next to it when that air touches a flammable block, but only when something next to the lava changes or it flows: a still lava lake does not set the woods around it alight. Every new fire is a spark of its own and keeps the limits below. Breaking or punching fire puts it out, also in creative mode.

**Spreading**

Each step may burn away the flammable blocks next to the fire: they turn into fire or into air, and nothing drops. It may also light the air around it next to flammable blocks, most readily above it. How readily a block catches fire and how quickly it burns away depends on the block: leaves, wool, grass and flowers burn readily, logs, planks and coal blocks slowly; stone, earth, glass and metal never burn. Fire on a magma block burns forever without spreading: a hearth. A new fire is as old as the one that lit it, so a fire front always dies out.

**Limits**

Fire spreads at most 12 blocks from the spark it began with, so a single spark never burns down a whole forest or village. It never spreads into chunks that are not loaded. A chunk holds at most 256 fires and the world 4096; beyond, no new fire is lit. The game rule `fireSpread` (`/gamerule fireSpread false`) stops fire from spreading and burning blocks away; fires then only burn where they are until they go out. The showcase world has it off. A server can also switch spreading off for all its worlds with the limit `fireSpreadRadius` 0 in server.json.

**Burning players and creatures**

Whoever walks into fire or lava catches fire and keeps burning for a while after stepping out (fire 8 seconds, lava 15; see the block pages). While burning, a player or creature loses 1 health every 1 second; armour takes part of it like any blow. Water puts the flames out at once, and so does rain falling on you. Players in creative mode do not burn. Items that fall into fire or lava burn up.

**See also**

[Fire](blocks.md#block-qtcraft-fire), [Flint and steel](items.md#item-qtcraft-flint_and_steel), [Flint](items.md#item-qtcraft-flint), [Lava](liquids.md#block-qtcraft-lava), [Magma block](blocks.md#block-qtcraft-magma_block), [Oak log](blocks.md#block-qtcraft-oak_log), [Oak leaves](blocks.md#block-qtcraft-oak_leaves), [White wool](blocks.md#block-qtcraft-white_wool), [Bookshelf](blocks.md#block-qtcraft-bookshelf), [Block of coal](blocks.md#block-qtcraft-coal_block), [Hay bale](blocks.md#block-qtcraft-hay_block)

### <a id="chapter-qtcraft-weather"></a>Weather

**Clear, rain and thunderstorms**

The weather is the same in the whole world. A clear spell lasts 5 to 25 minutes; then it rains for 2.5 to 10 minutes, or, with a chance of 25 in 100, a thunderstorm rages for 2 to 6 minutes; after that it clears up again. Rain and thunder come and go over 10 seconds: clouds cover the sky, it grows darker, the fog comes closer and the sky lights the land less. Each world has its own course of weather, given by its seed.

**Rain and snow**

Rain and snow fall only where the sky is open: not under a roof, a tree or an overhang. In cold biomes (taiga, tundra) it snows instead of raining, and in every other biome it snows from 150 blocks up (in the mountains from their snow line). In the desert it stays dry, although the sky darkens there too. You hear the rain around you, muffled under a roof.

**Thunderstorms**

In a thunderstorm lightning strikes now and then within 48 blocks of a player, on average every 10 seconds per player, only where it rains (not into snow or the desert). The flash lights up the sky at once; the thunder follows as late as sound needs for the distance: about three seconds per kilometre. A strike hurts everyone within 3 blocks by 5 health (armour takes part of it) and sets them alight; it may light a few fires where it strikes, but only while fire spreads (`fireSpread`) and within the limits of fire.

**What rain and snow do**

Rain puts out the fires it falls on, sooner or later (the older the fire, the sooner), and fire does not spread into the rain; fire on a magma block burns on. It also puts out burning players and creatures, and it keeps farmland under the open sky wet like water nearby. It never fills the world with water. Where it snows, a thin snow cover settles bit by bit on the tops of solid blocks under the open sky, not under a roof, on ice, glass or leaves, and only one layer per spot. Snow does not melt again.

**Changing the weather**

`/weather` shows the weather. Operators set it with `/weather clear`, `/weather rain` or `/weather thunder`, for a number of seconds (`/weather rain 120`) or as long as the course of the world says. With the game rule **weatherCycle** off (`/gamerule weatherCycle false`) the weather stays as it is until it is set again; the showcase world starts that way, with a clear sky.

**Powder snow**

Patches of powder snow lie two blocks deep on snowy slopes and in spruce groves. It looks like snow but bears nothing: a body sinks in at a little over two metres a second, moves at less than half its speed and takes no fall damage there. Inside it the cold creeps in: after seven seconds a rim of ice covers the view and the frost deals a point of damage every two seconds; out of the snow it thaws twice as fast. Any piece of leather armour keeps the frost away. Leather boots also let you walk on top of it (sneak to sink in) and climb out by jumping or walking against a wall. Fiery creatures suffer five times the frost, strays none, and silverfish and shade mites walk on top. An empty bucket takes a block of powder snow; snow falling on a cauldron fills it with powder snow now and then.

**Lightning rods**

A lightning rod made from three copper ingots draws the lightning of a thunderstorm: a strike within 128 blocks hits the nearest rod that nothing stands above, not the house or the tree beside it. The struck rod gives a short signal into the block it is fixed to, which can set off a circuit.

**See also**

[Snow block](blocks.md#block-qtcraft-snow_block), [Snow layer](blocks.md#block-qtcraft-snow_layer), [Ice](blocks.md#block-qtcraft-ice), [Farmland](blocks.md#block-qtcraft-farmland), [Fire](blocks.md#block-qtcraft-fire), [Powder snow](blocks.md#block-qtcraft-powder_snow), [Powder snow bucket](items.md#item-qtcraft-powder_snow_bucket), [Powder snow cauldron](blocks.md#block-qtcraft-powder_snow_cauldron), [Lightning rod](blocks.md#block-qtcraft-lightning_rod)

### <a id="chapter-qtcraft-villages"></a>Villages

**Finding villages**

Villages stand on flat land in plains, deserts, taiga and tundra, and on stilts in the wet parts of swamps; never in oceans, mountains or forests. The world is divided into square regions (384 blocks in the base game), and a region holds at most one village, about half a region away from the next. Where a village goes depends only on the seed, so a world of the same seed has its villages in the same places. Operators find the nearest one with `/locate village`; `/village` shows its state.

**Styles**

Each biome builds in its own style. Plains villages are made of oak and cobblestone with pitched roofs of stairs, a well with a bell in the middle, main roads of cobblestone or gravel, side roads of dirt path and lamp posts. Desert villages are made of sandstone and terracotta with flat roofs, main roads of terracotta or packed mud that stand out against the sand, side roads of cut sandstone and fields with sugar cane by the water. Taiga villages are the plains houses in spruce. Snowy villages in the tundra mix igloos of snow blocks with ice windows, spruce cabins under a layer of snow and the larger plains houses in spruce, with main roads of packed ice or gravel. Swamp villages stand in the water on stilts of dark spruce: huts with thatched roofs, a meeting hall with the bell on a large platform in the middle, a fisher's hut, a herb hut with mushrooms and raised fields, all joined by boardwalks at one height above the water, with stairs down where a boardwalk reaches dry land. Around them the swamp is marshland: irregular pools of shallow water ringed by mud, grass between them and sugar cane at the water. A biome that has villages but no style of its own (one a mod adds) builds in the plains style.

**Buildings**

Every village has its own street plan: one long main street through the middle with side streets, four roads from the well to all sides, three in a T or two in an L, a ring road around a square with the well, or roads at all angles that bend; some roads wind along the slopes. Diagonal roads run as staircases, and the houses at them have a forecourt to the road. Roads stop at water and steep slopes. Along them stand small and large houses with beds, fields of wheat, carrots and potatoes, ripe and still growing, with water and paths between the rows, a smithy with furnaces and a church or temple, each with its door to the road. Every kind of house comes in several designs, and no two houses need to look alike: walls of oak, birch or spruce, roofs of wood, cobblestone or brick, a chimney, flowers in front, a shed beside, terracotta in different colours in the desert. Some villages have an animal pen with a pair of pigs or sheep; a village near water has a fisher's hut with a jetty out over the water; large villages have a stone watchtower, taller than every house, with a ladder up to its battlements. Where a main road climbs a terrace by one block, a slab makes the step. Lanterns light the houses inside and lamp posts the roads, so no monsters spawn in them. Houses rest on a foundation where the ground is uneven, and the ground above them is cleared.

**Beds and workstations**

The world remembers every village: its middle, its area, its beds and its workstations (composter: farmer, furnace: smith, barrel: fisher, brewing stand: cleric). Beds and workstations you place or break inside a village count at once; one placed up to 32 blocks from a village's buildings joins it, and the area grows, but never into another village's: every bed and workstation belongs to one village. A bed or workstation farther from every village starts a settlement of its own: villagers without a home move in, and it lives like any village (children, golems). A settlement without beds, workstations and villagers is forgotten. Villagers claim a bed and a workstation each (see Villagers). A village lists at most 64 beds and 64 workstations (one placed beyond that is not listed later either); the server limits `villageBeds`, `villageWorkstations` and `villages` change that.

**Villages in mods**

A style is a file in `villages/`: the biomes it builds in, the well, the lamp post, the kinds of buildings with weights and maximum counts, each with one or several designs, the street plans (main street, cross, T, L, ring road, branching roads, winding or straight), the road surfaces for main roads and side roads (one chosen per village, with an optional slab for steps), the crops of the fields and the foundation block and a palette that swaps blocks of the houses. A kind can have rules: a chance per village, a smallest village size (the length of all its roads) or water within reach (then it gets a jetty). A style can stand over water on stilts, with boardwalks for roads and the swamp around it shaped into marshland with pools, mud and grass. The houses are ordinary structures; `choices` (block swaps, one option per house) and optional `parts` with a chance (chimney, flowers, shed) make every house different. A file with `extends` changes a style or makes a new one from it, and its `add` appends biomes, crops, kinds of buildings and street plans, so several mods can each add a crop to the plains. A mod can add a style for its own biome, a new style from the base game's houses with another palette, or new house designs.

**See also**

[Bell](blocks.md#block-qtcraft-bell), [Bed](blocks.md#block-qtcraft-bed), [Composter](blocks.md#block-qtcraft-composter), [Furnace](blocks.md#block-qtcraft-furnace), [Barrel](blocks.md#block-qtcraft-barrel), [Farmland](blocks.md#block-qtcraft-farmland), [Wheat crop](blocks.md#block-qtcraft-wheat_crop), [Lantern](blocks.md#block-qtcraft-lantern), [Plains](biomes.md#biome-qtcraft-plains), [Desert](biomes.md#biome-qtcraft-desert), [Taiga](biomes.md#biome-qtcraft-taiga), [Swamp](biomes.md#biome-qtcraft-swamp), [Mud](blocks.md#block-qtcraft-mud)

### <a id="chapter-qtcraft-villagers"></a>Villagers

**Homes**

When the part of a village with a bed is seen for the first time, a villager moves into every free bed, up to 32 in one village. Each one claims its bed and keeps it; break the bed and the villager looks for another free one. A villager without a bed, or carried more than 32 blocks beyond its village's buildings (in a minecart, pushed or led away), moves into the village with the free bed nearest to it within 48 blocks. Villagers stay in the world for good: they wait while their part of the world is not loaded and are saved with it. Their clothes follow the style of their village: tunics on the plains, robes and headwraps in the desert, fur in the taiga, pale furs and fur hats in the snow, smocks and waders with reed hats in the swamp, each villager with its own colours.

**Professions**

A villager without work claims a free workstation and takes its profession: the composter makes a farmer (apron and straw hat), the furnace a smith (leather apron), the barrel a fisher (oilskin vest and hat), the brewing stand a cleric (dark red robe) and the lectern a librarian (cream robe). Each workstation belongs to one villager. Farmers harvest the ripe crops of every field within 8 blocks of their composter, yours too, and plant them again at once; the harvest stays with the village (no items drop). With the game rule `mobGriefing` off they leave the crops alone. A villager that loses its workstation before it ever traded is out of work again. Villagers with a profession trade with you (see the chapter on trading).

**A villager's day**

After sunrise villagers stroll about, then go to work. Around noon they meet at the bell and go back to work in the afternoon. Towards evening they stroll once more, at sunset they go home, and at night they lie in their beds until morning. A villager in bed gets up when it is hurt. When it rains in the village, everyone goes home. Monsters within 10 blocks send villagers running home; one that is hit runs away too. They can be hurt like animals and do not fight back.

**Children**

A village grows into its free beds. Two grown-up villagers that meet by day, in dry weather, and each have food (at least 3 crops) get a child when their village has a free bed: the child moves into the free bed nearest to them. Farmers bring in the food: what they harvest stays with them, and a farmer with more than 6 crops shares with the villagers near it that have too little. The parents then rest for 5 minutes. A child is half as tall, has no profession, plays about the village instead of working and does not trade; after 20 minutes it is grown up and takes a free workstation. No child is born at night, in rain, without a free bed or beyond 32 villagers in one village and 1024 in the world. Throw them bread (worth 3 crops), carrots, potatoes or wheat and grown-up villagers pick it up as food until they hold 9 crops (not with the game rule `mobGriefing` off). So placing beds in a village makes it grow, and a bed left by a villager who died is filled again.

**Iron golems**

Villagers call an iron golem when they are in danger or gossip, but only those that slept in their bed within the last 10 minutes. A villager panics when a monster comes within 10 blocks, even in its bed, which wakes it. When a panicking villager has at least 3 villagers that slept lately within 10 blocks of it (itself included) and no iron golem is within 16 blocks, a golem appears somewhere within 8 blocks of it, on solid ground where it fits; glass, panes, leaves and ice carry no golem. Without panic, 5 such villagers together gossip a golem up the same way, with a chance of 10 % every 5 seconds. A village summons at most one golem every 30 seconds, and villagers summon none beyond 256 golems in the world. This works with a handful of villagers, so a small pen with three beds and a monster kept behind glass is a golem farm. Villagers summon golems even when creatures do not spawn by themselves. A village golem strolls within its village and walks back when it strays.

**Building and keeping golems**

Build an iron golem yourself: stand four iron blocks upright in a T (two on top of each other, one on each side of the upper one) and put a carved pumpkin on top, facing any way; the blocks beside the head and the foot must be empty. The blocks turn into the golem. Carve a pumpkin by using shears on it; four pumpkin seeds fall out. Iron golems guard villagers: they hunt monsters they see and throw them into the air with their blows. They leave players alone, but a player who hurts a villager or a golem of a village is its enemy for 5 minutes, and a golem that is hurt is angry with the player for 30 seconds; golems you built never attack players. Repair a hurt golem by using an iron ingot on it. A golem drops iron ingots and sometimes poppies.

**Doors and long ways**

Villagers open wooden doors on their way and close them behind them; iron doors stay shut for them. A long way through the village, say across the boardwalks of a swamp village, goes along the roads in stages, so villagers find their way home from every corner of their village.

**Villagers in mods**

A creature kind lives in villages with `"villager": "<settings>"`, naming its species' file in `villagers/`: the daily routine as steps through the day (wander, work, meet, home, sleep), how far it flees, trading, `breeding` (the food a parent needs, how farmers share, how long children take to grow up and parents rest) and the default look. Each profession is its own file in `professions/`: the blocks it works at, layers laid over the outfit, a hat, whether it tends crops, and optionally its own routine; two mods each adding a profession keep both. A village style dresses its villagers with `look` in its file (an outfit, hair styles and hats to choose from and lists of skin, hair, shirt and trouser colours), may name its own villager kind and golems and lists other residents. `worldgen/villages.json` names the villagers and the golem of all other villages and its thresholds.

**See also**

[Villager](creatures.md#mob-qtcraft-villager), [Bed](blocks.md#block-qtcraft-bed), [Bell](blocks.md#block-qtcraft-bell), [Composter](blocks.md#block-qtcraft-composter), [Furnace](blocks.md#block-qtcraft-furnace), [Barrel](blocks.md#block-qtcraft-barrel), [Oak door](blocks.md#block-qtcraft-oak_door), [Iron door](blocks.md#block-qtcraft-iron_door), [Wheat crop](blocks.md#block-qtcraft-wheat_crop), [Iron golem](creatures.md#mob-qtcraft-iron_golem), [Block of iron](blocks.md#block-qtcraft-iron_block), [Carved pumpkin](blocks.md#block-qtcraft-carved_pumpkin), [Shears](items.md#item-qtcraft-shears)

### <a id="chapter-qtcraft-trading"></a>Trading

**The trading screen**

Use a villager with a profession to open its trading screen. On the left it lists its offers: what you pay, what you get and how often it can still sell before it restocks. Pick an offer and its costs and result show in large slots; a click on the result trades once, a shift-click as often as your inventory pays (at most 64 times). The price comes out of your inventory; what does not fit into it falls at your feet. While the screen is open the villager stands and faces you, and only you can trade with it. The screen closes when you walk away, when a monster comes near or someone hits the villager (it runs home), and at night villagers in bed do not trade. Villagers without a profession only look at you.

**Levels and experience**

Every trade gives the villager experience; the green bar under its name shows the way to its next level. A novice becomes an apprentice at 10 experience, a journeyman at 70, an expert at 150 and a master at 250. With each level it adds 2 offers of that level, chosen once and kept for good, so two villagers of one profession can offer different things. You get experience too: every trade drops a few experience orbs, more for the offers of higher levels.

**Restocking and prices**

An offer can be traded a limited number of times. During work time a villager at its workstation restocks all its offers, up to 2 times a day. An offer that sold out before a restock is in demand: the first thing it asks for costs a little more the next time, at most twice the usual price. Offers that are not sold out get cheaper again by one step at every restock.

**The farmer**

Buys wheat, potatoes and carrots (novice), pumpkins (apprentice) and melons (journeyman) for an emerald. Sells bread, apples, pumpkin pie, baked potatoes, sugar, hay bales and melon seeds, and as a master mushroom stew and a diamond hoe.

**The smith**

Buys coal and iron ingots (novice), gold ingots (apprentice), lapis lazuli (journeyman) and diamonds (expert). Sells iron nuggets, iron pickaxes and axes, an iron helmet and chestplate, a diamond sword, and as a master a diamond pickaxe and single diamonds.

**The fisher**

Buys string and coal (novice), sugar cane (apprentice), slimeballs (journeyman) and leather (expert). Fills your bucket with water for an emerald, sells lanterns, cooked mutton and fireflies in a bottle, and as a master slime blocks and diamond boots.

**The cleric**

Buys rotten flesh (novice), gold ingots (apprentice), glass bottles (expert) and nether wart (master). Sells signal dust and lapis lazuli, as a journeyman glowstone and as an expert shade pearls.

**The librarian**

Buys paper (novice), books (apprentice) and ink sacs (journeyman) for an emerald. Sells bookshelves, lanterns, glass, a clock and a compass, as a master name tags, and at each level from novice to expert maybe an enchanted book: for emeralds and a book, with one enchantment chosen once for that librarian at a random level. Any enchantment can turn up, mending and the curses too. A book costs 2 + 3 × level emeralds plus a random part of up to 4 + 10 × level, twice that for a treasure (mending, the curses), at most 64; its price rises with demand by a fifth of it. Lecterns are the librarians' workstations.

**Emeralds**

Emeralds are the villagers' money. You earn them by selling goods, or mine them: emerald ore lies rarely and in very small veins deep in the stone and needs an iron pickaxe or better. Nine emeralds make a block of emerald and back.

**Offers in mods**

A file in `trades/` lists offers of one profession: for each the level from which it is offered, one or two costs and a result (item and count), how often it can be traded until the next restock (`maxUses`), the experience for the villager and for the player and the price rise for demand; with `"enchant": true` the result (an enchanted book) gets a tradeable enchantment and the first cost the librarian's price for it. A file of another name adds offers to the profession; one of the same name as an earlier pack's replaces it. The experience per level, the number of offers per level and the restocks per day are set under `trading` in the villagers' species file in `villagers/`; a profession may set its own number of offers.

**See also**

[Villager](creatures.md#mob-qtcraft-villager), [Emerald](items.md#item-qtcraft-emerald), [Emerald ore](blocks.md#block-qtcraft-emerald_ore), [Block of emerald](blocks.md#block-qtcraft-emerald_block), [Composter](blocks.md#block-qtcraft-composter), [Furnace](blocks.md#block-qtcraft-furnace), [Barrel](blocks.md#block-qtcraft-barrel), [Brewing stand](blocks.md#block-qtcraft-brewing_stand), [Lectern](blocks.md#block-qtcraft-lectern), [Enchanted Book](items.md#item-qtcraft-enchanted_book)

### <a id="chapter-qtcraft-archery"></a>Archery

**Drawing and shooting**

Hold the use button with a bow in your hand to draw it and let go to shoot. A full draw takes 1 s and sends the arrow off at 60 m/s; a short draw shoots weaker, and a very short one not at all. The bow uses the first arrow of your inventory and wears with every shot. While you draw you move at a fifth of your speed and cannot sprint.

**Arrows in flight**

Arrows fall in an arc and slow down, much faster in water. A hit deals more damage the faster the arrow flies and pushes the target back; armour protects as against blows. Arrows stick in the block they hit and fall when it goes; walk over them to pick them up. They vanish after 60 s. A world holds at most 1024 arrows in flight or stuck, and at most 64 stuck in one chunk (the oldest go first).

**Tipped arrows**

Eight arrows around a lingering potion in the crafting grid make eight tipped arrows of that potion, its long and strong kinds too. The bottle is used up. Bows and dispensers shoot them like any arrow. What a tipped arrow hits takes the arrow's damage and gets the potion's effect for an eighth of its time: a poison arrow poisons for about five and a half seconds, and instant effects like healing and harming act at once. A stuck tipped arrow gives itself back when you pick it up.

**Throwing**

Some items are thrown by hand: press the use button with a snowball in your hand and it flies off at once. You can throw again after a short moment. A bow shoots only arrows, never snowballs. Snowballs fly in an arc like arrows, deal no damage, push the target back and burst where they hit. A shade pearl is thrown the same way and teleports you to where it lands.

**Fishing**

Cast a fishing rod with the use button and its bobber flies off and floats on the water. After 5 to 30 s a fish bites (a quarter sooner in the rain): the bobber dips and splashes, and for 1 s you can reel in with the use button to catch it. Mostly you catch cod and salmon, now and then a stick, string, leather, a bone, a bowl or even a bow. Reel in too early or too late and you catch nothing. The bobber is gone when you select another slot or walk more than 32 m away, and it is never saved with the world.

**See also**

[Bow](items.md#item-qtcraft-bow), [Arrow](items.md#item-qtcraft-arrow), [Arrow of poison](items.md#item-qtcraft-poison_tipped_arrow), [Feather](items.md#item-qtcraft-feather), [Snowball](items.md#item-qtcraft-snowball), [Shade Pearl](items.md#item-qtcraft-shade_pearl), [Fishing rod](items.md#item-qtcraft-fishing_rod)

### <a id="chapter-qtcraft-explosives"></a>Explosives

**Explosives and gunpowder**

Gunpowder comes from coal and flint (two per craft); five gunpowder and four sand make an explosive block. Coastal towers keep some in their chests. An explosive breaks at once and drops itself, so it can be carried away safely.

**Lighting**

Flint and steel used on an explosive lights it, so does a dispenser with flint and steel facing it, any signal power (a lever, a button, a torch, a pressure plate on top of it, a powered block next to it), fire that reaches it and the blast of another explosion. A lit explosive hops up a little, falls like sand, hisses and flashes, and explodes after 4 seconds; one lit by another explosion goes off sooner, after half a second to a second and a half.

**The blast**

The blast reaches out in every direction and each block it meets soaks up some of its force by its blast resistance (see the block pages): dirt, sand, glass and wood break easily, stone and bricks hold more, and obsidian never breaks. Liquids soak up the whole blast: an explosive under water breaks no block. A block that breaks drops its item only now and then (one in four for an explosive); chests drop what they hold. The same explosion in the same place of a world always leaves the same crater.

**Players and creatures**

Players and creatures up to 8 blocks away are hurt and thrown back, the more the closer they are and the more of them the blast can see: right next to it up to 57 damage (armour helps), behind a solid wall nothing at all. In creative mode nothing hurts.

**Limits and the game rule**

However big a field of explosives, the world stays playable: at most 512 explosives burn at once (beyond, a lit one stays a block until there is room), at most 8 explode per tick (the others wait a tick), one explosion breaks at most 1024 blocks, the nearest first, and all explosions together change at most 2048 blocks per tick, the rest in the next ticks. The game rule `explosionBlockDamage` (on by default; `/gamerule explosionBlockDamage false`) keeps every block: explosions still hurt and push, but break and light nothing. Server operators tune the limits in the limits of server.json (`primedExplosives`, `explosionsPerTick`, `explosionBlocks`, `explosionBlocksPerTick`).

**See also**

[Explosive](blocks.md#block-qtcraft-explosive), [Gunpowder](items.md#item-qtcraft-gunpowder), [Flint and steel](items.md#item-qtcraft-flint_and_steel), [Obsidian](blocks.md#block-qtcraft-obsidian), [Stone pressure plate](blocks.md#block-qtcraft-stone_pressure_plate), [Lever](blocks.md#block-qtcraft-lever)

### <a id="chapter-qtcraft-nether_blocks"></a>Nether blocks

**Netherrack and eternal fire**

Netherrack is quick to mine with any pickaxe. Fire lit on top of it never ages and never spreads, so a fireplace of netherrack burns forever, like one on a magma block. Smelted, netherrack becomes a nether brick.

**Soul sand and soul fire**

Soul sand slows down whoever walks on it to less than half the speed; soul soil does not. Fire lit on either becomes blue **soul fire**: light 10 instead of 15, twice the burn, and like fire on netherrack it never goes out. Coal on a stick on soul sand or soul soil makes four **soul torches**, and iron nuggets around a soul torch a **soul lantern**; both give light 10.

**Glowstone**

Glowstone is the brightest block (light 15) and breaks by hand into two to four glowstone dust. Four dust in a square make the block again.

**Quartz and gold**

Nether quartz ore and nether gold ore sit in netherrack and need only a wooden pickaxe. Quartz makes white building blocks: the block of quartz, pillars, chiseled blocks, bricks, slabs and stairs, and smelted, smooth quartz. Nether gold ore drops gold nuggets.

**Nether bricks and basalt**

Four nether bricks make a block of nether bricks; with nether wart in the other corners, red nether bricks. Both give slabs, stairs and walls; nether brick blocks and nether brick items together make a fence that joins its own kind and fence gates, but not wooden fences. Basalt lies like a log along the clicked axis; four make polished basalt, smelted it is smooth.

**Blackstone**

Blackstone counts as stone for stone tools and the furnace, so a player in the Nether can make them without cobblestone. Polished it becomes polished blackstone, bricks and chiseled blackstone; all of them give slabs, stairs and walls, and the stonecutter cuts them in one step.

**Nether wart**

Nether wart grows only on soul sand, needs neither water nor light and ripens in four stages within about half an hour. Ripe it gives two to four wart, unripe one. Bone meal does not help it, and farmers leave it alone.

**See also**

[Netherrack](blocks.md#block-qtcraft-netherrack), [Soul sand](blocks.md#block-qtcraft-soul_sand), [Soul soil](blocks.md#block-qtcraft-soul_soil), [Soul fire](blocks.md#block-qtcraft-soul_fire), [Soul torch](blocks.md#block-qtcraft-soul_torch), [Soul lantern](blocks.md#block-qtcraft-soul_lantern), [Glowstone](blocks.md#block-qtcraft-glowstone), [Glowstone dust](items.md#item-qtcraft-glowstone_dust), [Nether quartz ore](blocks.md#block-qtcraft-nether_quartz_ore), [Nether quartz](items.md#item-qtcraft-quartz), [Block of quartz](blocks.md#block-qtcraft-quartz_block), [Nether gold ore](blocks.md#block-qtcraft-nether_gold_ore), [Nether brick](items.md#item-qtcraft-nether_brick), [Nether bricks](blocks.md#block-qtcraft-nether_bricks), [Red nether bricks](blocks.md#block-qtcraft-red_nether_bricks), [Nether brick fence](blocks.md#block-qtcraft-nether_brick_fence), [Basalt](blocks.md#block-qtcraft-basalt), [Blackstone](blocks.md#block-qtcraft-blackstone), [Gilded blackstone](blocks.md#block-qtcraft-gilded_blackstone), [Nether wart](items.md#item-qtcraft-nether_wart)

### <a id="chapter-qtcraft-portals"></a>Portals

**Building a frame**

A nether portal is an upright frame of obsidian around an empty inside, at least 2 blocks wide and 3 high and at most 21 by 21. The corners are not needed, so 10 obsidian are enough for the smallest frame. Water and lava make obsidian where they meet; mining it needs a diamond pickaxe.

**Lighting it**

Light fire inside the complete frame, for example with flint and steel on the bottom frame block: instead of the fire, the inside fills with the purple portal, which glows with light 11, hums and sparkles. Any fire lights it, also lava or lightning. If a frame block is missing or something else stands inside, only an ordinary fire appears. The ruined portals in the overworld light as soon as their frame is complete again: crying obsidian does not count, so put obsidian where it is missing or crying.

**Travelling**

Stand in the portal for 4 seconds to travel; in creative mode you travel at once. You arrive in a portal on the other side and have to step out of it before it takes you back. Creatures, dropped items and minecarts travel too, at once, and then rest for 15 seconds before they can travel again; a player in a minecart travels on his own and leaves the cart behind. Breaking a frame block puts the whole portal out.

**Where it leads**

One block in the Nether stands for 8 in the overworld. The portal looks for a nether portal near the matching point on the other side, within 128 overworld blocks (16 in the Nether), and leads there. If there is none, it builds a new frame there, on solid ground within 16 blocks if it can, else right at the point on a small floor of obsidian with room around it, also over lava or nothing. Portals you lit, used or arrived at are remembered with the world, so the way back finds the portal you came through. Until the real Nether arrives, it is a flat place of netherrack.

**The end portal**

The end portal is no frame you build from scratch: its twelve frames stand in the portal room of a stronghold and cannot be mined. Fill all of them with shade eyes; the ring lights with the last eye and fills its 3 by 3 middle. It takes you to the End at once, without waiting, to the platform of obsidian 100 blocks east of the middle of the End, which is built anew with room above it on every arrival. No portal is made on the other side, so the way back is a different one (see the chapter on the End).

**See also**

[Obsidian](blocks.md#block-qtcraft-obsidian), [Crying obsidian](blocks.md#block-qtcraft-crying_obsidian), [Flint and steel](items.md#item-qtcraft-flint_and_steel), [Fire](blocks.md#block-qtcraft-fire), [Netherrack](blocks.md#block-qtcraft-netherrack), [End portal frame](blocks.md#block-qtcraft-end_portal_frame), [End portal](blocks.md#block-qtcraft-end_portal), [Shade Eye](items.md#item-qtcraft-shade_eye)

### <a id="chapter-qtcraft-death"></a>Death and respawn

**When you die**

At zero health you die. Respawn takes you back to the spawn point with full health and food. With the game rule keepInventory (on by default) you keep your items; otherwise they scatter where you died.

**The void**

Nothing holds you below the bottom of the world: through a hole in the bedrock or off the edge of an empty world you fall into the void. From 64 blocks below the bottom the void hurts you by 4 points every 0.5 s, whatever armour you wear, and in creative mode too, even while flying. Dying there is “fell out of the world”; items, creatures and anything else that falls that deep are gone for good.

**Dropped items**

Items on the ground vanish after 300 s while their area is loaded. Items you throw can be picked up again after 2 s.

### <a id="chapter-qtcraft-nether"></a>The Nether

**A cave without end**

The Nether is one huge cave of netherrack. Bedrock closes it at the bottom and at height 127; there is no sky, no sun and no weather, only a dim light that never changes. Caverns, shafts and bridges of rock fill the height between, and below height 32 lies a sea of lava. Lava springs break out of the walls and run down as soon as you come near, so watch your step on ledges.

**Wastes and soul sand valleys**

Most of the Nether is **Nether Wastes**: bare netherrack with banks of gravel and soul sand along the lava. In a **Soul Sand Valley** every floor is soul sand and soul soil, which slows you down, and the fires burn blue. A map shows the biomes of the Nether as it does those of the overworld, and `/locate` knows its structures once you stand in it.

**What to look for**

Clusters of glowstone hang from the roofs of the caverns. Nether quartz and nether gold ore lie in the netherrack at every height. Fires burn on the rock here and there; on netherrack and soul soil they never go out, so keep your distance.

**Ruined portals**

Now and then a ruined portal stands on a floor above the lava, with a chest and a broken frame of obsidian and crying obsidian. Finish the frame with obsidian and light it to get a second way home.

**Fortresses**

Between the lava sea and the roof stand fortresses of nether bricks: halls joined by long, straight passages. Over open caverns and the lava sea a passage runs as a bridge on piers, through the rock as a closed gallery with slits and glowstone lamps; stairs climb between floors, and a stairwell leads to an upper floor. One hall is an open platform with a monster spawner on a dais, another a garden where nether wart grows on soul sand around a chest. More chests stand in the halls, with gold, iron, diamonds, obsidian, nether wart, saddles and golden gear. Monsters come inside a fortress at any time. /locate fortress names the nearest one. The spawner brings forth Ember Wraiths. Among the parts of a fortress also come Charred Skeletons and skeletons where the light is low, and at any light Rottusks, Magma Slimes and more Ember Wraiths, in small groups.

**Bastion ruins**

Where no fortress stands, a ruin of blackstone rises from the lava sea: the old seat of the Tusklings, in one of four forms. A bridge carries a causeway over a canal of lava between two towers. In the stables Bristleboars stand in stalls under a loft. In a quarter, houses stand behind a curtain wall, joined by bridges high up. The treasure hall is the richest: bridges lead over a floor of lava to a pillar of gold, magma slimes come from its spawners, and the chest on the pillar holds diamond armour and much gold. There are none in the basalt deltas. Tusklings and Tuskling Bruisers stand in a bastion from the start; what you kill there does not come back, and a Bruiser cares nothing for the gold you wear. Breaking gold or opening chests in sight of Tusklings makes them all turn on you. /locate bastion names the nearest.

**See also**

[Netherrack](blocks.md#block-qtcraft-netherrack), [Lava](liquids.md#block-qtcraft-lava), [Soul sand](blocks.md#block-qtcraft-soul_sand), [Soul soil](blocks.md#block-qtcraft-soul_soil), [Gravel](blocks.md#block-qtcraft-gravel), [Glowstone](blocks.md#block-qtcraft-glowstone), [Nether quartz ore](blocks.md#block-qtcraft-nether_quartz_ore), [Nether gold ore](blocks.md#block-qtcraft-nether_gold_ore), [Fire](blocks.md#block-qtcraft-fire), [Soul fire](blocks.md#block-qtcraft-soul_fire), [Obsidian](blocks.md#block-qtcraft-obsidian), [Crying obsidian](blocks.md#block-qtcraft-crying_obsidian), [Nether bricks](blocks.md#block-qtcraft-nether_bricks), [Blackstone](blocks.md#block-qtcraft-blackstone), [Gilded blackstone](blocks.md#block-qtcraft-gilded_blackstone)

### <a id="chapter-qtcraft-experience"></a>Experience

**Experience orbs**

Mining ores (coal, diamond, lapis lazuli, Signal Dust ore), killing creatures, smelting in a furnace and breeding animals give experience as small glowing orbs. Orbs fly to the nearest player within 8 blocks and are collected with a chime; a furnace keeps the experience of what it smelted until a player takes the result. Orbs close together merge into one, and they vanish after 300 s while their area is loaded. A world holds at most 1024 orbs; beyond that new experience joins the nearest orb, so nothing is lost.

**Levels**

Experience fills the green bar above the hotbar; when it is full you reach the next level, shown by the number in the middle, with a fanfare. Each level costs more than the one before: 7 points for the first, 17 for level 5, 37 for level 15 and 112 for level 30. Levels are what traders and enchanting will ask for.

**Costs at the anvil**

The anvil adds up its price in levels as in the reference game. Repairing with material costs 1 level per item, each item mends a quarter of the durability. Combining two items of the same kind costs 2 levels for the repair (both durabilities plus 12 %) and, for every enchantment the right item gives, its level times its cost per level: 1 for common enchantments, 2, 4 or 8 for rarer ones; a book gives them at half that price (at least 1). Equal levels rise by one up to the highest, otherwise the higher one stays; an enchantment that does not fit the item stays away for free, one that conflicts with enchantments already on the item stays away and costs 1 for each of them. Renaming costs 1 more. Every time an item goes through an anvil its next use costs 1, 3, 7, 15 … levels more (2^n − 1, for both items). From 40 levels on the anvil says "Too expensive!" outside creative mode; renaming alone never gets that expensive.

**Experience and death**

When you die you drop 7 points per level as orbs, at most 100 points; the rest is lost and you start again at level 0. With the game rule keepInventory you keep your experience, and so do players in creative mode.

**The /xp command**

Operators change experience with /xp add <player> <amount> [points|levels] (a negative amount takes away), /xp set <player> <amount> [points|levels] and /xp query <player>.

**See also**

[Lapis lazuli ore](blocks.md#block-qtcraft-lapis_ore), [Furnace](blocks.md#block-qtcraft-furnace), [Anvil](blocks.md#block-qtcraft-anvil)

### <a id="chapter-qtcraft-nether_start"></a>Starting in the Nether

**The start option**

When you create a normal world, "Start in" under World generation lets you begin in the Nether instead of the overworld. You appear on firm ground away from lava and fire, if one is near in a crimson or warped forest. Without a soul anchor you come back there after dying. The overworld lies behind a nether portal; the world keeps its start for good.

**The first steps**

There is no water and no iron ore. Crimson and warped stems give planks, sticks, a crafting table and wooden tools; blackstone counts as stone for stone tools and the furnace. Nether gold ore gives nuggets and ingots, and tusklings barter for gold: obsidian, crying obsidian, iron nuggets, fire charges, water bottles, gravel, soul sand, string and leather. Hoglins give food, and fire burns on netherrack for ever. Ten obsidian make a portal frame, and lava or a fire charge lights it.

**The soul anchor**

Craft a soul anchor from six crying obsidian around three glowstone and charge it with glowstone, up to four charges; it glows brighter with each. Use it charged in the Nether to set your respawn point. Each respawn takes one charge; an empty anchor, a broken one or one without room beside it sends you to the world spawn and is forgotten. Used in the overworld, a charged anchor explodes with power 5 and sets fires.

**Beds**

A bed cannot be slept in where the dimension does not allow it: used in the Nether, it explodes with power 5, stronger than TNT, and sets fires around. Keep beds for the overworld.

**See also**

[Soul anchor](blocks.md#block-qtcraft-soul_anchor), [Crying obsidian](blocks.md#block-qtcraft-crying_obsidian), [Glowstone](blocks.md#block-qtcraft-glowstone), [Crimson stem](blocks.md#block-qtcraft-crimson_stem), [Warped stem](blocks.md#block-qtcraft-warped_stem), [Blackstone](blocks.md#block-qtcraft-blackstone), [Nether gold ore](blocks.md#block-qtcraft-nether_gold_ore), [Bed](blocks.md#block-qtcraft-bed)

### <a id="chapter-qtcraft-enchanting"></a>Enchanting

**The enchanting table**

The enchanting table offers enchantments as in the reference game: use it, put a tool, weapon, piece of armour, bow, fishing rod or single book into the left slot and lapis lazuli beside it, then choose one of three offers. The more bookshelves stand one block away around the table (up to 15), the higher the offers go, up to 30 levels. You need at least the levels an offer shows; it costs 1, 2 or 3 levels and as many lapis. Each offer names one enchantment it gives, more may come with it, the more likely the higher the offer. The table offers an enchantment only for its main items (Sharpness for swords, though an anvil also puts it on an axe) and never a treasure; a book becomes an enchanted book that an anvil puts on an item. Enchanted books and items also come from chests, fishing and trades.

**Enchantments for tools and loot**

Some enchantments change what you get rather than how fast you get it, as in the reference game. **Silk Touch** (pickaxe, axe, shovel, hoe) makes a block drop itself: ores, glass and panes, ice, packed and blue ice, bookshelves, grass blocks, nylium, leaves, glowstone, melons, cobwebs, clay, snow, campfires and stone instead of cobblestone; mined ores then give no experience, and an infested block gives its plain block without a silverfish. A shade chest mined with Silk Touch drops the shade chest instead of 8 obsidian; its contents stay with every player as before. **Fortune** (the same tools, up to III) multiplies ore drops (on average by 1.33, 1.75 and 2.2), adds glowstone dust (at most 4), melon slices (at most 9), Signal Dust, seeds and crops and nether wart, and makes flint from gravel and saplings, sticks and apples from leaves more likely. Silk Touch and Fortune exclude each other. **Looting** (swords, up to III) adds up to one more of each common creature drop per level and 1 % more chance per level for the rare ones (an iron ingot from a zombie, a skull, a creature's weapon); it counts for blows by hand, not for arrows. **Mending** (anything that wears) is a treasure: no enchanting table offers it, it comes from chests and fishing. An experience orb you pick up first repairs a worn item with Mending in your hand or in your armour, chosen at random, by 2 durability per point; only the points left over count as experience. Mending and Infinity exclude each other. On a fishing rod, **Luck of the Sea** (up to III) shifts the catch from fish and junk to treasure (5 % at first, about 11 % at III), and **Lure** (up to III) makes a fish bite 5 seconds sooner per level. Fishing treasure is an enchanted bow, book or rod, a name tag or a saddle.

**Enchantments for weapons**

Swords (and at the anvil also axes) take the damage enchantments as in the reference game, only one of them: **Sharpness** adds 0.5 × level + 0.5 against everything, **Smite** 2.5 per level against the undead (zombies, skeletons, the charred and the rottusk) and **Bane of Arthropods** 2.5 per level against spiders, cave spiders, bees, silverfish and shade mites, which it also slows (Slowness IV for 1.5 s, up to 3.5 s at level V). **Knockback** (up to II) pushes as far as one sprint more per level, **Fire Aspect** (up to II) sets the creature you hit alight for 4 seconds per level unless fire does it no harm. A sword sweeps when you strike standing on the ground and not sprinting: every creature within a block of the one you hit and within 3 blocks of you takes 1 damage and a push; **Sweeping Edge** (up to III) adds 50, 67 or 75 % of the blow, and each creature's own Smite or Bane counts. Tame creatures are spared by the sweep.

**Enchantments for bows**

Bows take four enchantments of their own, as in the reference game. **Power** (up to V) raises the damage of every arrow by 25 % × (level + 1): 50 % at level I, 150 % at V. **Punch** (up to II) pushes what the arrow hits further, by about one and a half blows per level. **Flame** sets the arrow alight: it flies and rests burning for 100 seconds, sets the creature or player it hits on fire for 5 seconds and lights an unlit campfire or an explosive it hits. With **Infinity** a shot uses no plain arrow (one must still be in your inventory; tipped arrows are used up), and the arrow cannot be picked up again; Infinity and Mending exclude each other. Unbreaking and Mending work on bows as on tools.

**Enchantments for armour**

Each armour piece takes one of the four protections, as in the reference game. **Protection** gives its level in protection points against almost every hurt; **Fire Protection**, **Blast Protection** and **Projectile Protection** give 2 points per level against fire and burning, explosions or shots (**Feather Falling** on boots 3 per level against falls). All points of the worn pieces add up to at most 20, and each takes 4 % off what the armour lets through, at most 80 %. Fire protection also makes you burn 15 % shorter per level, blast protection takes 15 % per level off the push of an explosion. **Thorns** (up to III, offered for chestplates) answers a creature's blow with 1 to 4 damage with a chance of 15 % per level and costs the piece 2 durability more each time. On the helmet, **Respiration** (up to III) keeps your breath under water with a chance of 1/2, 2/3 or 3/4 each tick, and **Aqua Affinity** lets you mine with your eyes under water as fast as on land (otherwise five times slower). On boots, **Depth Strider** (up to III) moves you a third of the way from swimming to walking speed in water per level, half of it while you do not touch the ground. Three are treasures that no enchanting table offers: **Frost Walker** (boots, up to II, comes from chests) keeps magma blocks from hurting you; it excludes Depth Strider. **Soul Speed** (boots, up to III) only comes from bastion chests and from bartering: on soul sand and soul soil you walk 40 to 60 % faster instead of slower, and the boots wear with a chance of 4 % each step. **Swift Sneak** (leggings, up to III) lets you sneak at 45, 60 or 75 % of the walking speed instead of 30 %; it only comes from /enchant for now.

**Curses**

Two enchantments are curses: they come only from chests, never from the enchanting table. Armour with the Curse of Binding cannot be taken off until it breaks (except in creative mode). An item with the Curse of Vanishing is gone when you die instead of dropping. An anvil carries curses over like other enchantments, and a grindstone cannot take them off. Tooltips show curses in red.

**The grindstone**

The grindstone takes enchantments off as in the reference game. One enchanted item or book in either slot loses every enchantment but the curses; a book left without any becomes a plain book. Two items of the same kind (one in each slot) become one: both durabilities plus 5 % of the maximum, at most full, with the curses of both and no other enchantment; two items without durability must be exactly alike and both come out. Afterwards an anvil prices the item as new, apart from one use for each curse it keeps. Every enchantment that goes counts the lowest enchanting level at which the table offers it at its level (Sharpness III: 23); of that sum between half and all drops as experience orbs at the grindstone. Grinding costs nothing, and the grindstone never wears.

**All enchantments**

Every enchantment with its highest level, the items it goes on (at the enchanting table only the main ones, if those differ) and what it does.

- **Aqua Affinity** (one level; helmets): Mining with the eyes under water is as fast as on land instead of five times slower.
- **Bane of Arthropods** (up to V; swords, axes, at the table swords): +2.5 damage per level against spiders, cave spiders, bees, silverfish and shade mites, which it also slows (Slowness IV for 1.5 s, 0.5 s longer per level at most). Excludes Sharpness, Smite.
- **Blast Protection** (up to IV; all armour): 2 protection points per level against explosions and 15 % less of their push per level. Excludes Fire Protection, Projectile Protection, Protection.
- **Curse of Binding** (one level; all armour, wings): The armour stays on until it breaks (not in creative mode). Curse: never at the enchanting table, no grindstone takes it off.
- **Curse of Vanishing** (one level; everything that wears): The item is gone when you die instead of dropping. Curse: never at the enchanting table, no grindstone takes it off.
- **Depth Strider** (up to III; boots): A third of the way from swimming to walking speed in water per level, half of it off the ground. Excludes Frost Walker.
- **Efficiency** (up to V; pickaxes, axes, shovels, hoes, shears, at the table pickaxes, axes, shovels, hoes): Mining speed + level² + 1 on the blocks the tool is made for.
- **Feather Falling** (up to IV; boots): 3 protection points per level against falls.
- **Fire Aspect** (up to II; swords): Sets the creature hit alight for 4 s per level.
- **Fire Protection** (up to IV; all armour): 2 protection points per level against fire and burning, and 15 % shorter burning per level. Excludes Blast Protection, Projectile Protection, Protection.
- **Flame** (one level; bows): Arrows fly burning, set what they hit on fire for 5 s and light campfires and explosives.
- **Fortune** (up to III; pickaxes, axes, shovels, hoes): More drops from ores, glowstone, melons and plants, rarer finds from gravel and leaves more often. Excludes Silk Touch.
- **Frost Walker** (up to II; boots): Magma blocks do not hurt. Treasure: never at the enchanting table. Excludes Depth Strider.
- **Infinity** (one level; bows): A shot uses no plain arrow while one is in the inventory; the arrow cannot be picked up. Excludes Mending.
- **Knockback** (up to II; swords): A blow pushes as far as one sprint more per level.
- **Looting** (up to III; swords): Up to one more of each common creature drop per level, 1 % more chance per level for the rare ones.
- **Luck of the Sea** (up to III; fishing rods): Shifts the catch towards treasure.
- **Lure** (up to III; fishing rods): A fish bites 5 s sooner per level.
- **Mending** (one level; everything that wears): Collected experience repairs the item, 2 durability per point. Treasure: never at the enchanting table. Excludes Infinity.
- **Power** (up to V; bows): +25 % × (level + 1) arrow damage.
- **Projectile Protection** (up to IV; all armour): 2 protection points per level against shots. Excludes Blast Protection, Fire Protection, Protection.
- **Protection** (up to IV; all armour): 1 protection point per level against almost every hurt. Excludes Blast Protection, Fire Protection, Projectile Protection.
- **Punch** (up to II; bows): The arrow pushes what it hits about one and a half blows further per level.
- **Respiration** (up to III; helmets): Keeps the breath under water each tick with chance level / (level + 1).
- **Sharpness** (up to V; swords, axes, at the table swords): +0.5 × level + 0.5 damage against everything. Excludes Bane of Arthropods, Smite.
- **Silk Touch** (one level; pickaxes, axes, shovels, hoes): A mined block drops itself instead of its drops. Excludes Fortune.
- **Smite** (up to V; swords, axes, at the table swords): +2.5 damage per level against the undead. Excludes Bane of Arthropods, Sharpness.
- **Soul Speed** (up to III; boots): Faster instead of slower on soul sand and soul soil, at wear of the boots. Treasure: never at the enchanting table. Only from the chests and trades that name it.
- **Sweeping Edge** (up to III; swords): A sweep deals level / (level + 1) of the blow to the creatures around the target.
- **Swift Sneak** (up to III; leggings): Sneaking at 30 % + 15 % per level of the walking speed. Treasure: never at the enchanting table. Only from the chests and trades that name it.
- **Thorns** (up to III; all armour, at the table chestplates): Answers a creature's blow with 1 to 4 damage with chance 15 % per level, at 2 more durability.
- **Unbreaking** (up to III; everything that wears): A use wears the item only with chance 1 / (level + 1); armour 60 % + 40 % / (level + 1).

**See also**

[Enchanting Table](blocks.md#block-qtcraft-enchanting_table), [Bookshelf](blocks.md#block-qtcraft-bookshelf), [Lapis lazuli](items.md#item-qtcraft-lapis_lazuli), [Enchanted Book](items.md#item-qtcraft-enchanted_book), [Anvil](blocks.md#block-qtcraft-anvil), [Grindstone](blocks.md#block-qtcraft-grindstone)

### <a id="chapter-qtcraft-netherite"></a>Netherite

**Ancient debris**

The rarest find of the Nether lies deep down: **ancient debris**, in small clumps of one to three, most often between heights 8 and 24 and now and then up to height 119. It is always buried in netherrack, never beside open air, so dig tunnels low in the Nether rather than looking along the walls of caves. It needs a diamond pickaxe; explosions do not touch it, so explosives can clear the netherrack around it. Chests in bastion ruins hold some too.

**Scrap and ingots**

A furnace smelts ancient debris into **netherite scrap**. Four pieces of scrap and four gold ingots, anywhere in the crafting grid, make one **netherite ingot**; nine ingots pack into a block of netherite, which crafts back into nine.

**The smithing table**

Netherite tools and armour are not crafted but upgraded from diamond at the **smithing table** (two iron ingots over four planks). Put a **netherite upgrade** template into the first slot, the diamond tool or piece of armour into the second and a netherite ingot into the third, then press *Upgrade*: the piece becomes netherite and keeps its enchantments, its name and its wear. Each upgrade uses up one template and one ingot. Templates come from bastion ruins: the treasure hall always has one, other chests now and then. Seven diamonds and a block of netherrack around a template make two.

**Stronger than diamond**

Netherite tools last 2031 uses, mine faster than diamond and break blocks of level 5; the sword deals one point more. Netherite armour gives as many armour points as diamond, but is tougher, so hard hits pierce it less, and every piece holds back a tenth of each push. Nothing made of netherite burns: dropped into lava or fire, it floats up and waits to be picked up.

**See also**

[Ancient debris](blocks.md#block-qtcraft-ancient_debris), [Netherite scrap](items.md#item-qtcraft-netherite_scrap), [Netherite ingot](items.md#item-qtcraft-netherite_ingot), [Block of netherite](blocks.md#block-qtcraft-netherite_block), [Smithing table](blocks.md#block-qtcraft-smithing_table), [Netherite upgrade](items.md#item-qtcraft-netherite_upgrade_smithing_template), [Netherite sword](tools.md#item-qtcraft-netherite_sword), [Netherite pickaxe](tools.md#item-qtcraft-netherite_pickaxe), [Netherite chestplate](tools.md#item-qtcraft-netherite_chestplate)

### <a id="chapter-qtcraft-charred_hydra"></a>The Charred Hydra

**Summoning**

Build a **T** of four blocks of soul sand or soul soil: three in a row and one under the middle, with air on both sides of that foot. Then place three **charred skulls** on top of the row, from the Charred Skeletons of the fortresses. The last skull wakes the hydra, in creative mode too, and every player within 50 blocks gets the advancement. Build it far from your home.

**The fight**

For eleven seconds the hydra gathers its strength: it cannot be hurt and fills its health. Then it bursts with a blast stronger than any explosive, which breaks blocks unless the rule mobGriefing forbids it. After that it flies above whoever it fights and spits **skulls** from its three heads: the middle head at its target, the side heads at targets of their own. The skulls explode and give **wither**: the hearts go dark and drain. Undead creatures are safe from it. Every hurt makes it smash the blocks around it, and it heals a point every second.

**Half its health**

Below half its health the hydra wears **armour**: arrows glance off, so finish it with a sword. It stops keeping its distance and comes down to the level of its target.

**The Nether Star**

A defeated hydra leaves a **Nether Star** and plenty of experience. The star does not burn and survives explosions.

**See also**

[Charred Hydra](creatures.md#mob-qtcraft-charred_hydra), [Charred Skull](blocks.md#block-qtcraft-charred_skull), [Soul sand](blocks.md#block-qtcraft-soul_sand), [Soul soil](blocks.md#block-qtcraft-soul_soil), [Nether Star](items.md#item-qtcraft-nether_star)

### <a id="chapter-qtcraft-beacon"></a>The Beacon

**Building a beacon**

Craft a **beacon** from five glass on top, a **Nether Star** in the middle and three obsidian below; the star comes from the Charred Hydra. On its own a beacon is only a light.

**The pyramid**

Put the beacon on a **pyramid** of blocks of iron, gold, emerald, diamond or netherite, in any mix: a 3 × 3 layer right under it gives level 1, then 5 × 5 for level 2, 7 × 7 for level 3 and 9 × 9 for level 4. Each layer must be full. The beacon looks at its pyramid every four seconds.

**Powers**

Use the beacon, put an iron ingot, a gold ingot, an emerald, a diamond or a netherite ingot into its slot, choose a power and confirm. Level 1 offers **speed** and **haste**, level 2 also **resistance** and **jump boost**, level 3 **strength**. At level 4 a second power is added: **regeneration**, or the first power at level II. Every player within 20 blocks per level plus 10 gets the powers, at any height above, for 9 seconds plus 2 per level, renewed every four seconds.

**The beam**

A beacon shines only with **open sky** above: glass and other clear blocks let the beam through, solid blocks stop it. **Stained glass** or panes in the beam colour it; several colours mix. Without a beam the beacon gives no powers.

**See also**

[Beacon](blocks.md#block-qtcraft-beacon), [Nether Star](items.md#item-qtcraft-nether_star), [Block of iron](blocks.md#block-qtcraft-iron_block), [Block of gold](blocks.md#block-qtcraft-gold_block), [Block of emerald](blocks.md#block-qtcraft-emerald_block), [Block of diamond](blocks.md#block-qtcraft-diamond_block), [Block of netherite](blocks.md#block-qtcraft-netherite_block)

### <a id="chapter-qtcraft-end"></a>The End

**Islands in the void**

The End is a dark void with islands of end stone floating in it. There is no sun, no moon, no weather and no time of day; a dark sky with a faint pattern hangs over everything. Below the islands there is nothing: whoever falls off drops into the void and takes damage until they die. Beds explode here, and compasses and clocks only spin. The main island lies around the middle of the dimension and is about 180 blocks across.

**Arrival**

Every traveller arrives on a small platform of obsidian 100 blocks east of the middle, at height 48, off the edge of the main island. It is built anew on each arrival, and the room above it is cleared, so nobody arrives inside a wall. From there you build or climb your way over to the island.

**The way there**

Every stronghold hides a portal room with twelve end portal frames round a pool of lava; each frame holds an eye already with a chance of one in ten. Craft shade eyes from shade pearls and ember dust and throw them in the overworld: each one flies about 12 blocks towards the nearest stronghold, so following them leads you there; over the stronghold they sink into the ground. Put an eye into every empty frame (use it on the frame). With the twelfth eye the inside of the ring fills with the end portal, provided all frames face into the ring as they do in a stronghold. Step in to reach the End.

**The obsidian pillars**

Ten pillars of obsidian stand on a circle of radius 42 around the middle of the main island, from the bottom of the world up to heights between 76 and 103; which pillar is how tall and how thick follows the seed of the world. On the top of each one stands a block of bedrock, the place of an end crystal. Two of the lower pillars carry a cage of iron bars around their top.

**The outer islands**

Around the main island lies an empty ring of void about a thousand blocks wide. Beyond it, as far as the End goes, the outer islands float: large islands of end stone, often well over a hundred blocks across, with gently rolling tops at heights of about 56 to 70, sides that bulge and slope, steep in places, and undersides that narrow downwards like a bowl to about height 10 in their middles. Their broad middles are the *End Highlands*, their slopes the *End Midlands* and their bare edges the *End Barrens*. In the void between them, the *Small End Islands*, small floating islands of a few blocks hang at heights of 55 to 70, about one in every fourteen chunks. Shadewalkers appear on all of them. Every seed has its own islands; the map of a new world shows them when you switch it to the End and zoom out, and `/locatebiome end_highlands` names the nearest highlands.

**Chorus plants**

On the End Highlands, the broad middles of the outer islands, chorus plants grow in forests of up to four plants a chunk: violet stems that branch out up to seven blocks from where they stand, with a dead flower at the end of each branch. A chorus flower planted on end stone grows a whole plant by itself with random ticks; it climbs while the stems below it are short, then branches out to the sides, each new flower a stage older, and dies at the fifth stage. Every part needs the part below it or a stem beside it that stands: break the stem at the bottom and the whole plant falls. Stems drop chorus fruit, which teleports whoever eats it a few blocks away; flowers drop themselves.

**Purpur and end rods**

Smelted chorus fruit pops. Four popped fruits make four purpur blocks, and from those come purpur slabs, stairs and pillars. End stone gives end stone bricks, which make slabs, stairs and walls. An end rod, an ember rod over a popped fruit, is a slim light source as bright as a torch that points away from the block it stands on.

**End cities**

On the highlands and midlands of the outer islands stand end cities, at most one in every square of 320 blocks, and only where the end stone lies at least 60 blocks high. A city grows from a house of three floors: a tower rises from its roof, and from the towers bridges lead over the void to further houses with towers of their own, or a broad tower with more bridges crowns a tower. Everything is built of purpur, end stone bricks and magenta glass, lit by end rods; ladders run up inside the towers. The crowns of the broad towers and the third floors of the houses hold two chests each with diamonds, iron, gold, emeralds, a saddle and enchanted iron and diamond gear. Shellwards keep watch in the crowns of the towers and the broad towers and in the third floors. `/locate end_city` names the nearest city.

**End ships**

Some end cities have a ship: at the end of a bridge, about seventy blocks out over the void, floats a purpur galleon with a curved hull, a raised stern castle and three masts whose yards are end rods; a city has one ship at most. A dragon head sits on the forecastle behind the bowsprit. A hatch with a ladder in the deck leads down into the hold, where a brewing stand keeps two strong potions of healing. The cabin in the stern castle holds two chests with the treasure of the cities, and a shellward keeps watch there and on the forecastle. The bow cabin, through a door at the front of the hold, holds the prize: a pair of shade wings in an item frame. Every ship has exactly one pair, also in multiplayer; whoever takes them first has them, and they do not come back. Hit the frame to take the wings out.

**The exit portal**

In the middle of the main island stands a basin of bedrock with a column and four torches in its centre: the exit portal. It stays empty while the guardian of the End lives. When the shade dragon dies, the basin fills with the end portal, and the first time the dragon falls a shade egg appears on top of the column.

**The way back**

Until the guardian of the End is beaten, the only way home is to die: you respawn at your soul anchor or at the world spawn and leave your belongings behind in the End, so plan your first trip so that you can afford that. Once the shade dragon is dead, the exit portal in the middle of the main island takes you home with all you carry: to your soul anchor, without using one of its charges, or to the world spawn. Stepping in, you leave the End for the credits, which roll the first time (skip them with Esc or the button); nothing can hurt you meanwhile, and you arrive home when they end.

**Calling the dragon back**

Once the shade dragon is beaten, it can be fought again. Set a shade crystal on the middle of each of the four edges of the open exit portal, on its rim of bedrock. With the fourth the portal closes and the crystals turn their beams to the sky over it; one after the other the ten pillars burst and rise again with a crystal on top that nothing can hurt until the dragon is back. After about thirty seconds the four crystals on the portal burst and the dragon comes. If you break one of the four before that, the call breaks off and the portal opens again; the pillars already rebuilt stay. A dragon called back leaves no egg and gives 500 experience, but every victory opens another end gateway.

**End gateways**

Each victory over the shade dragon opens an end gateway on a ring 96 blocks round the exit portal, at height 75, in an order of its own for every world, up to twenty. Go into one, or throw a shade pearl through it, and you come out on the outer islands, about a thousand blocks out in the same direction; a second gateway there, ten blocks above the highest ground, leads back. Where it finds no land it builds a small island of end stone to stand on. After a trip you wait 15 seconds before a gateway takes you again.

**Shadewalkers**

Shadewalkers are at home in the End and appear on its islands in great numbers, wherever no torch shines. They leave you alone as long as you do not look them in the face.

**Shellwards and mites**

Shellwards sit in their shells on the blocks of the End and do not move. Shut, they take little damage and arrows bounce off; they open to look out now and then and fully when they see you, and then they shoot slow sparks that follow you around corners. A spark hurts and makes you levitate for ten seconds: you rise about a block a second and fall when it ends, so fight them near the ground or with a potion of slow falling at hand. A shellward hurt below half its health may teleport a few blocks away. Half of them drop their shell. Shade mites come out of thrown shade pearls, one in twenty, live two minutes and drop void dust; shadewalkers chase them.

**Shell boxes**

Two shellward shells above and below a chest make a shell box with 27 slots. Break it and everything stays inside: it drops as a single item that you can carry, put in a chest and place again elsewhere. It opens only where it stands. Neither a shell box nor a backpack fits into a shell box, and no shell box fits into a backpack. Craft a shell box with a dye to give it one of 16 colours; a filled one keeps its contents.

**Shade chests**

Eight obsidian around a shade eye make a shade chest. It holds 27 slots that belong to you alone: every shade chest of the world, in the Overworld, the Nether or the End, opens onto the same slots for you, and another player at the same chest sees his own. Breaking the chest gives eight obsidian and leaves your items where they are, waiting in your next shade chest. Hoppers cannot take from it or fill it. Shell boxes and backpacks fit into it like into any chest.

**Shade wings**

Shade wings are worn in the chest slot instead of a chestplate and give no armour. Jump off something high, and while you fall press jump again: the wings spread and you glide. Where you look steers the flight. Looking down you dive and gather speed, looking up you climb and lose it again; level, you sink slowly and glide far. The glide ends when you land or fall into water; a ladder does not stop it. Fly into a wall at speed and the blow hurts you, the harder the faster you were; a steep dive into the ground hurts like a fall, a gentle landing does not. While you glide the wings wear by one point a second; with one point left they no longer spread, but they do not break. Mend them at an anvil with void membranes, each one gives back a quarter. Others see you lying in the air with the wings spread; if you wear a cape, the wings take on its look and the cape itself is hidden.

**Firework rockets**

Paper and one to three gunpowder make three firework rockets; more gunpowder burns longer (flight 1 to 3). Fire one with the use button while you glide and it pushes you along where you look, for about 1.25, 1.75 or 2.25 seconds, up to about 30 blocks a second. On the ground a rocket does nothing yet.

**See also**

[End Stone](blocks.md#block-qtcraft-end_stone), [Obsidian](blocks.md#block-qtcraft-obsidian), [Bedrock](blocks.md#block-qtcraft-bedrock), [Iron bars](blocks.md#block-qtcraft-iron_bars), [Shade Eye](items.md#item-qtcraft-shade_eye), [End portal frame](blocks.md#block-qtcraft-end_portal_frame), [End portal](blocks.md#block-qtcraft-end_portal), [Shade Crystal](items.md#item-qtcraft-shade_crystal), [End gateway](blocks.md#block-qtcraft-end_gateway), [Shade Egg](blocks.md#block-qtcraft-shade_egg), [Shell box](blocks.md#block-qtcraft-shell_box), [Shellward Shell](items.md#item-qtcraft-shellward_shell), [Void Membrane](items.md#item-qtcraft-void_membrane), [Shade chest](blocks.md#block-qtcraft-shade_chest), [Shade Wings](tools.md#item-qtcraft-shade_wings), [Firework Rocket (Flight 1)](items.md#item-qtcraft-firework_rocket), [Firework Rocket (Flight 2)](items.md#item-qtcraft-firework_rocket_2), [Firework Rocket (Flight 3)](items.md#item-qtcraft-firework_rocket_3), [Chorus plant](blocks.md#block-qtcraft-chorus_plant), [Chorus flower](blocks.md#block-qtcraft-chorus_flower), [Chorus fruit](food.md#item-qtcraft-chorus_fruit), [Popped Chorus Fruit](items.md#item-qtcraft-popped_chorus_fruit), [Purpur block](blocks.md#block-qtcraft-purpur_block), [Purpur pillar](blocks.md#block-qtcraft-purpur_pillar), [End stone bricks](blocks.md#block-qtcraft-end_stone_bricks), [End rod](blocks.md#block-qtcraft-end_rod), [Dragon Head](blocks.md#block-qtcraft-dragon_head), [Item frame](items.md#item-qtcraft-item_frame)

### <a id="chapter-qtcraft-creatures"></a>Creatures

**Where creatures appear**

Monsters appear 24–128 m away from players wherever it is dark enough: no torch or lamp may light the spot at all, and the sky above must be dark. At night most open ground passes, the more often the darker it is; by day only caves and the deep shade under roofs and very dense canopies are dark enough, and a thunderstorm darkens the day as much. Like every walking creature they stand on solid, opaque blocks with a full top: never on glass, leaves, ice, a lower slab, a path or farmland, and never in rails. Peaceful animals appear 20–48 m away on grass by day. Creatures that spawn in caves need at least 8 blocks of rock above. Each page lists the blocks, biomes, time and light a creature needs.

**Monsters of the biomes**

Every biome has its list of monsters, each with a weight: zombies, skeletons, spiders, slimes and Kjuts 100 each, shadewalkers 10. Witches are in no list: they spawn only in the footprint of their huts in the swamp, which takes the place of the list there. Each try to spawn a monster picks one of the whole list by weight and then checks whether that kind may appear at the spot; if not, nothing comes. So slimes take their share only in their chunks and caves, and a kind that needs water or the open sky leaves the others' share as it is. In the desert husks take 80 of the zombies' 100 and appear only under the open sky; they do not burn in the sun, and their blows make you hungry. In the snowy plains (tundra) strays take 80 of the skeletons' 100, also only under the open sky; their arrows slow you down. Drowned rise from dark water: in rivers with weight 100, in frozen rivers 1, elsewhere 5 and only in water at least six blocks below the sea level. Cave spiders come only from the spawners of mine shafts. Each biome's page shows the shares of its monsters.

**Burning in daylight**

Zombies, skeletons, strays and drowned catch fire in direct sunlight and burn for 8 s after they leave it. Shade, a roof or leaves above their heads, water and rain protect them, and so do caves. Husks never burn.

**Spiders and cave spiders**

Spiders climb straight up walls and hang on to overhangs, so a wall alone does not keep them out; an overhang of one block at the top stops the wide spider, not the small cave spider. By day in the open a spider leaves you alone until you hit it; at night and in caves it hunts you and leaps at you. Cave spiders live deep in dark caves, always attack and poison you with their bite. They fit through gaps one block high.

**Silverfish and infested stone**

In the mountains some stone is infested: it looks like stone but breaks much faster, even by hand, and drops nothing; a silverfish crawls out. Hit a silverfish and it calls its kin out of the infested blocks up to ten blocks around. Left alone, a silverfish slips into a stone, cobblestone or stone brick block next to it and waits there. Breaking blocks in creative mode lets nothing out.

**Kjuts and their children**

Kjuts float out of dark places like other monsters. Each hit a big Kjut survives splits off a little one, up to four at once and eight in all; a snowball or an egg splits nothing. The little ones circle it on glowing threads until they see you. The little ones belong to it like the children of a Qt object to their parent: when the parent dies, they all pop at once and leave gunpowder; killed one by one, they leave only spark gel. So for gunpowder, hit the big one a few times and then finish it; for gel, fight the little ones first. A Kjut that leaves the world without dying takes its little ones along quietly.

**Creatures of the nether**

Below the bedrock roof it is always midnight: nothing burns in a sun, and the creatures of the overworld stay away unless a biome names them. Rottusks walk the wastes in groups and leave you alone, but a blow to one brings every Rottusk nearby down on you; they carry gold. Magma Slimes hop at what they see and fall apart into smaller pieces, and some of them leave Magma Cream. Wailers drift high over the lava and spit fireballs from far away: strike a fireball in flight and it flies where you look, and sent back it brings a Wailer down at once. Wailer Tears and gunpowder are what is left of them. Lava Waders step over the lava seas and do no harm. A saddle goes on with the use button, a second use mounts it, and while you hold a Fungus on a Stick it goes where you look; sneak to get off. Water hurts it. Tusklings attack anyone without a piece of golden armour; they trade: give or throw them a Gold Ingot and after a few seconds they throw something back, from obsidian and crying obsidian to string, leather, gravel and soul sand. Mining gold or opening a chest in their sight angers all of them nearby. Bristleboars charge on sight in the crimson forests, breed with crimson fungus and flee from warped fungus.

**Chickens and eggs**

Chickens flutter down slowly instead of falling and lay an egg every five to ten minutes. Thrown eggs burst where they land; one in eight hatches a chick, and one hatching in 32 brings four. Chickens fall in love with seeds of any kind. They drop feathers for arrows and raw chicken, which you cook in a furnace.

**Shadewalkers**

Shadewalkers come out on dark nights, rarely and in every biome. Look at their heads and they get angry, and the farther away they are, the more exactly you have to look; look at their legs or past them and they stay calm. One you hit chases you, not whoever stands nearest. They teleport to a safe place nearby: when they stand in water or the rain, when a projectile hits them and sometimes to reach the player they chase. They only ever land on solid ground with room above and only where the world is loaded. With the game rule **mobGriefing** they pick up single blocks and put them down elsewhere; a shadewalker carrying a block stays in the world until it puts it down. Without the rule it changes no blocks and drops a block it carries as an item.

**Cows, milk and fish**

Use an empty bucket on a grown cow to milk it. Drinking the milk with the use button ends every status effect, poison too, and gives the bucket back. Cows fall in love with wheat and drop leather and beef. Cod live in lakes and seas, salmon in the cold waters of taiga, tundra and mountains. Fish swim in schools and only in water; on land they flop about and suffocate after 15 seconds. A water bucket used on a fish catches it alive; pouring the fish bucket out lets it go again, and a released fish stays with the world. Fish have their own spawn limit and take no room from the animals on land.

**Squids and ink**

Squids live in rivers, lakes and seas below the sea level, in groups of up to four. They swim in pushes: the tentacles close, the squid shoots forwards and glides on with its tentacles spread until the next push, its top always leading the way. A hurt squid leaves a dark cloud of ink and flees in quick pushes; it never attacks. Like fish, squids only live in water and suffocate on land after 15 seconds; they share the spawn limit of the fish. A squid drops one to three ink sacs, and an ink sac makes black dye like a coal chunk does.

**Glow squids**

Glow squids live in water in complete darkness far below the sea level, in groups of up to four. They swim like squids and glow as they go, but light nothing around them. A glow squid drops one to three glow ink sacs: used on a sign, glow ink makes its text shine in the dark; with an item frame it makes a glow item frame.

**Wolves, dogs and cats**

Wolves roam forests, taiga and tundra in packs: strike one, and every wolf of the pack nearby chases you. Feed a wolf bones to tame it; each bone works with a chance of one in three, and the tamed wolf becomes your dog with a red collar. Cats live in villages and are tamed the same way with raw cod. A pet belongs to you, not to your character on one login: it stays yours when you leave and waits, standing or sitting, until you come back. Use your pet with an empty hand or any other item to make it sit or stand up. A pet that does not sit follows you when you walk away and, when you are farther than 12 m, teleports next to you, but only onto safe ground in loaded chunks. A dog fights what hurts you and what you hit, never you and never your other pets. Meat heals a dog, fish a cat; a dye colours a dog's collar. Ocelots are shy and run from anyone who comes close, unless you hold raw cod and sneak up slowly.

**Limits**

Monsters share one cap: the world holds at most 70 of them for every 289 loaded chunks within 8 chunks of a player, so players far apart each bring their own share and players close together share one, and a monster only appears where a player nearby has fewer than 70 around. Near each player there are at most 6 peaceful and 10 ambient creatures. Monsters and ambient creatures vanish as soon as every player is farther than 128 m away; once no player has come within 32 m of one for 30 s, it vanishes by chance, after 40 s more on average. Peaceful animals stay: about one in ten new chunks brings a group of them, they wait while their area is not loaded and are saved with the world. New ones only appear near you while no animal is around. Hostile creatures only go after players they see, and follow one they lost sight of for a few seconds. Many creatures in one block cell think less to save work: from 8 on only now and then and without looking for a way, from 24 on not at all; they still fall, are pushed apart and strike a player right next to them.

**Goats**

Goats live on snowy slopes and the jagged and icy peaks, in groups of up to three. Now and then a goat leaps far, up to five blocks across and up or down, to a place where it can stand. Every half minute to five minutes it lowers its head at the nearest player or creature of another kind four to seven blocks away, waits a second and charges: a hit deals two points of damage (one from a kid) and throws the target far back. A goat that charges into stone, ore, packed ice or a log breaks off one of its two horns. A goat horn sounds far over the mountains with the use button and rests seven seconds before it sounds again. Goats are milked with a bucket like cows, fall in love with wheat, and one in fifty is a screaming goat, which rams much more often and breeds with the others.

**See also**

[Zombie](creatures.md#mob-qtcraft-zombie), [Skeleton](creatures.md#mob-qtcraft-skeleton), [Shadewalker](creatures.md#mob-qtcraft-shadewalker), [Husk](creatures.md#mob-qtcraft-husk), [Stray](creatures.md#mob-qtcraft-stray), [Drowned](creatures.md#mob-qtcraft-drowned), [Slime](creatures.md#mob-qtcraft-slime), [Pig](creatures.md#mob-qtcraft-pig), [Sheep](creatures.md#mob-qtcraft-sheep), [Firefly](creatures.md#mob-qtcraft-firefly), [Wolf](creatures.md#mob-qtcraft-wolf), [Dog](creatures.md#mob-qtcraft-dog), [Cat](creatures.md#mob-qtcraft-cat), [Ocelot](creatures.md#mob-qtcraft-ocelot), [Spider](creatures.md#mob-qtcraft-spider), [Cave spider](creatures.md#mob-qtcraft-cave_spider), [Silverfish](creatures.md#mob-qtcraft-silverfish), [Infested stone](blocks.md#block-qtcraft-infested_stone), [Chicken](creatures.md#mob-qtcraft-chicken), [Egg](items.md#item-qtcraft-egg), [Cow](creatures.md#mob-qtcraft-cow), [Milk bucket](items.md#item-qtcraft-milk_bucket), [Cod](creatures.md#mob-qtcraft-cod), [Salmon](creatures.md#mob-qtcraft-salmon), [Bucket of cod](items.md#item-qtcraft-cod_bucket), [Squid](creatures.md#mob-qtcraft-squid), [Ink sac](items.md#item-qtcraft-ink_sac), [Glow squid](creatures.md#mob-qtcraft-glow_squid), [Glow ink sac](items.md#item-qtcraft-glow_ink_sac), [Glow item frame](items.md#item-qtcraft-glow_item_frame), [Kjut](creatures.md#mob-qtcraft-kjut), [Little Kjut](creatures.md#mob-qtcraft-kjut_child), [Spark gel](items.md#item-qtcraft-spark_gel), [Gunpowder](items.md#item-qtcraft-gunpowder), [Rottusk](creatures.md#mob-qtcraft-rottusk), [Tuskling](creatures.md#mob-qtcraft-tuskling), [Tuskling Bruiser](creatures.md#mob-qtcraft-tuskling_bruiser), [Bristleboar](creatures.md#mob-qtcraft-bristleboar), [Magma Slime](creatures.md#mob-qtcraft-magma_slime), [Little Magma Slime](creatures.md#mob-qtcraft-magma_slime_small), [Wailer](creatures.md#mob-qtcraft-wailer), [Lava Wader](creatures.md#mob-qtcraft-lava_wader), [Ember Wraith](creatures.md#mob-qtcraft-ember_wraith), [Charred Skeleton](creatures.md#mob-qtcraft-charred_skeleton), [Magma Cream](items.md#item-qtcraft-magma_cream), [Wailer Tear](items.md#item-qtcraft-wailer_tear), [Fireball](items.md#item-qtcraft-fireball), [Ember Rod](items.md#item-qtcraft-ember_rod), [Ember Dust](items.md#item-qtcraft-ember_dust), [Charred Skull](blocks.md#block-qtcraft-charred_skull), [Saddle](items.md#item-qtcraft-saddle), [Fungus on a Stick](items.md#item-qtcraft-fungus_on_a_stick), [Goat](creatures.md#mob-qtcraft-goat), [Screaming goat](creatures.md#mob-qtcraft-screaming_goat), [Goat horn](items.md#item-qtcraft-goat_horn)

### <a id="chapter-qtcraft-world"></a>The world

**Day and night**

A full day lasts 600 s. The world is generated from its seed while you explore it; only what you change is saved.

**World options**

When you create a normal world, “Customise …” beside “World options” sets how it is made: the size of the biomes, caves and rivers on or off, how far apart villages lie and how often an area gets one, the chances of dungeons, mine shafts and coastal towers, and the amount of ore. A preset like “More villages”, “Large biomes”, “Rich in ores” or “Wilderness” sets several at once; mods can bring options of their own. The map beside the options shows the world before it exists: its biomes with a legend, mountains in relief, the sea and the rivers, computed from the seed and the options by the very generator the world will use, so it is exactly the world you get. Drag it or use the arrow keys to look around, zoom with the wheel or the buttons; villages and structures appear only when you switch them on. A world keeps its options for good: they cannot be changed later, and the same seed with the same options always makes the same world. A dedicated server takes them from --world-options when it creates its world. When the game has more than one world generator version, “Generator version” under “World generation” chooses which one makes the world: “Current” gives the newest terrain, an older version makes the same worlds as the release that brought it (for a seed from an earlier release, say), and the map shows the world of the chosen version. A world keeps its version for good, so land made after an update fits the land made before; a dedicated server takes it from --generator-version.

**Water and lava**

Water and lava flow from their sources; a bucket takes a source and pours it elsewhere. Where lava meets water it hardens into obsidian or cobblestone. Lava lights its surroundings, burns items and hurts.

**Slippery ground**

Ice, packed ice and blue ice are slippery. On them you speed up slowly and keep sliding when you let go, about two blocks from a walk on ice and a little farther on blue ice; your top speed stays the same. Creatures and dropped items slide too, and creatures walk round ice where the way round is short. A minecart off the rails coasts far on ice, while on other ground it stops after a short slide.

**Mine shafts**

Abandoned mine shafts lie deep underground: long corridors of wooden supports with many branches and crossings, reaching up to some 70 blocks from a central room, on two to four levels joined by staircases. Some corridors carry rails, and now and then a chest minecart with loot stands on them. Where a corridor crosses a cave, it runs on a plank bridge held up by pillars. Cobwebs hang in the corners, thickest around the spawners of cave spiders. Dead ends sometimes lead to a storeroom. Some mine shafts come up to the surface: look for a small wooden headframe with a ladder going down, or a timbered tunnel sloping into a hillside, sometimes with rails, most often in the mountains.

**Strongholds**

Deep underground, far from the place where the world began, lie strongholds: mazes of stone bricks, many of them cracked or overgrown with moss. The first three lie between about 1,300 and 2,800 blocks from the middle of the world, more of them on rings further out, 128 in all. You enter one by digging down to its spiral staircase or by breaking into a corridor from a cave. Corridors, turns and stairs lead to crossings, some with a pillar, a fountain or a store room with a wooden gallery and a chest, to halls with prison cells behind iron bars, and to libraries of one or two storeys, full of bookshelves and cobwebs, with chests of books and paper. Doorways are open or closed by wooden doors, bars or iron doors with buttons beside them. Some bricks in the walls are infested: breaking one lets out a silverfish. Each stronghold has one portal room: steps lead up past a silverfish spawner to a platform over lava, where twelve end portal frames stand round a pool, now and then one of them with an eye in it. The frames cannot be broken in survival. /locate stronghold names the nearest one. Only worlds of generator version 4 and newer have strongholds; an older world gets them through a generator switch.

**Desert temples and sand golems**

Desert temples stand alone in the desert, and some desert villages are built around one. Steps lead up to the entrance between two towers; ladders in the towers climb to the galleries above the colonnades at the sides and on to the roof. The hall under the dome has a pattern of orange and blue terracotta in its floor. Below the pattern lies a hidden chamber: four chests hold gold, emeralds and now and then diamonds, but the pressure plate in the middle of its floor sets off the explosives beneath it, so dig down beside it rather than falling onto it; a monster that appears in the dark chamber can set it off as well. A ladder at the back of the hall leads down into the dark cellar, guarded by a sand golem. It attacks whoever comes within a few blocks of its cellar and returns there. A sand golem that touches a water source block crumbles into four blocks of sand and a carved sandstone head; a block without room drops as an item (with the game rule mobGriefing off the whole build drops as items). Its arms fall as sand and can fill the water they land in. While fewer golems guard the cellar than it holds (one), a new one appears in the cellar after 120 s (in a cellar seen for the first time since the world was loaded, after 60 s), as long as the cellar is dark (block light at most 7), no player is closer than 12 blocks and one is within 48 blocks. A sand farm: dig holes one block deep into the cellar floor, pour water into them, keep the cellar dark and wait a little away from it; a new golem appears on the dry floor beside the water and crumbles at once (a cellar full of water stays empty). Its arms stand beside its middle, left and right of where it looks, and fall to the floor: a hole right beside its feet fills with sand. Place the holes diagonally next to the golem's spot (it touches them, its arms miss them) or keep the falling sand off them with a block. That gives at most 120 blocks of sand and 30 heads per hour and temple. The sand fills the cellar until you dig it out.

**Jungle temples**

Jungle temples stand alone in the jungle, overgrown with moss and vines. Climb down the ladder at the back of the hall: a corridor with a stone pressure plate leads to a room with three levers on its wall. Stepping on the plate makes the dispenser beside it shoot an arrow at you. Two of the levers sit on dispensers that shoot arrows into the room; the left one opens the hidden chamber with two chests next to the room (a signal torch behind the wall holds two sticky pistons out, and the lever puts it out). Dispensers shoot arrows and other ammunition as projectiles you can pick up again.

**Witch huts and witches**

Witch huts stand on stilts in the swamp, often over water, with a cauldron and potted plants inside. In a hut's footprint only witches spawn: where monsters may appear in a column of the footprint, at any height from the bottom of the world to the top, only a witch comes, as often as any monster would and under the same rules: dark enough, 24–128 m from players, within the monster limit, on solid ground with room for her. Floors built into the footprint above or below the hut give more of them; light keeps them away. Elsewhere a witch is a rare monster of the dark like the others. A witch throws splash potions chosen for her target (see the chapter on brewing). A splash reaches everything living around the place it bursts, the weaker the further away. She drinks a potion when she needs one and throws nothing meanwhile; milk takes the poison away again.

**Ruined portals, wells and oases**

Here and there the remains of an old portal stand in the open: a broken frame of obsidian and crying obsidian amid red rubble and magma, with fallen blocks around it and a chest of gold tools, gold armour, flint and obsidian beside it. Small ruins stand in many biomes, sunken ones are half buried in the ground, large ones stand in mountains, forests, taiga and tundra; no two are quite alike. The portal leads nowhere. Crying obsidian glows faintly (light 10) and, like obsidian, needs a diamond pickaxe. In plains and birch forests, and in sandstone in the desert, wells stand alone: a shaft of water sources four blocks deep under a little roof, a source of water far from any lake. Rare oases lie in the desert: a pool with sand at its bottom, grass, sugar cane and two palm-like trees.

**Coastal towers**

Old stone towers stand on the coasts, on low land with the open sea close by. A ladder in one corner leads up through every floor to the top room, where a chest holds gunpowder, explosives, iron, gold, food and now and then an emerald or a diamond. Beware: the stone pressure plate in front of the chest sits on explosives hidden in the floor, and stepping on it sets them off. Open the chest from the side, or break the plate first.

**See also**

[Water](liquids.md#block-qtcraft-water), [Lava](liquids.md#block-qtcraft-lava), [Bucket](items.md#item-qtcraft-bucket), [Obsidian](blocks.md#block-qtcraft-obsidian), [Ice](blocks.md#block-qtcraft-ice), [Blue ice](blocks.md#block-qtcraft-blue_ice), [Monster spawner](blocks.md#block-qtcraft-spawner), [Cobweb](blocks.md#block-qtcraft-cobweb), [Minecart with Chest](items.md#item-qtcraft-chest_minecart), [Rail](blocks.md#block-qtcraft-rail), [Sand](blocks.md#block-qtcraft-sand), [Carved sandstone](blocks.md#block-qtcraft-carved_sandstone), [Vines](blocks.md#block-qtcraft-vines), [Cauldron](blocks.md#block-qtcraft-cauldron), [Flower pot](blocks.md#block-qtcraft-flower_pot), [Signal Dispenser](blocks.md#block-qtcraft-signal_dispenser), [Crying obsidian](blocks.md#block-qtcraft-crying_obsidian), [Explosive](blocks.md#block-qtcraft-explosive), [Stone pressure plate](blocks.md#block-qtcraft-stone_pressure_plate), [Compass](items.md#item-qtcraft-compass), [Clock](items.md#item-qtcraft-clock), [End portal frame](blocks.md#block-qtcraft-end_portal_frame)

### <a id="chapter-qtcraft-maps"></a>Maps

**Making a map**

Lay a **compass** in the middle of the crafting table with eight **paper** around it to get an **empty map**. Using it (**R**) turns it into a map of the land around you. Every map covers a fixed square of the world: at the start 128 × 128 blocks, one block per pixel, lined up on a grid, so two maps made near each other show the same square. Each map has its own number, shown when you point at it in the inventory.

**Exploring**

A map draws only while you hold it: the land up to 128 blocks around you appears within a second, seen from above with the colour of each top block. Slopes facing north are darker and those facing south brighter; deep water is darker than shallow water. What nobody has seen yet stays blank paper. You are the arrow on the map, pointing where you look; other players who carry the same map are arrows too, and a player beyond the edge is a dot at the edge.

**Zooming out**

A filled map in the middle of the crafting table with eight **paper** around it becomes a new, empty map one step larger: twice as many blocks across, up to four steps (2048 × 2048 blocks, sixteen blocks per pixel). The larger map covers the old square and starts blank; explore it again.

**Copies**

A filled map with empty maps in the crafting grid gives one copy per empty map. Copies share the map number and the picture: whatever one holder explores appears on every copy, so a group can share one map.

**Maps on the wall**

Put a filled map into an **item frame** and it covers the whole face of the frame, drawn flat on the wall. Each right click turns it a quarter turn. Maps in frames side by side meet without a gap, so four maps of neighbouring squares make a large wall map. Players near a framed map see it change as others explore, and every map shows the frames it hangs in as green arrows.

### <a id="chapter-qtcraft-generator_switch"></a>Switching a world to a new generator

**The question when a world opens**

A world keeps the generator version it was made with, so land made after an update fits the land made before. When a newer version of QtCraft brings a newer world generator, opening an older world asks what to do. “Keep version” is the default and changes nothing; the world plays as before, and you are asked again the next time you start the game. With “Don't ask again” ticked, the world asks only when an even newer generator comes; “Show world generator questions again” in the advanced settings brings the question back. “Switch” first copies the whole world into the folder backups next to the worlds (named “before-generator” with the new version), then works out which land stays as it is, shows the progress, and opens the world. “Cancel” stops the switch at once and leaves the world exactly as it was. “Switch with transition” does the same and also blends a ring of land around the explored area from the old into the new generator; the slider above sets its width, 6 chunks unless you change it. This takes a moment longer, and “Cancel” still leaves the world as it was.

**What stays as it was**

Every chunk the world has ever generated, stored or shown on a map keeps the old generator, block for block, also when you break and build there later. Structures keep their shape too: a village, mine shaft, dungeon, coastal tower, temple or ruin that reaches out of the explored land keeps its old plan, so the chunks it reaches stay with the old generator as well. Only land never generated before comes from the new generator, and the new generator places no structure that would reach into the old land. Each dimension switches on its own; the question names the ones that are older.

**Hard borders and transitions**

Where old and new land meet, they meet along chunk borders: a hill may end in a cliff, a river may stop at a wall of stone, a beach may turn into forest from one block to the next. These edges are part of a “Switch” and stay. A “Switch with transition” avoids them: outside the explored land, ground and water rise and fall gradually from the old height to the new one, the ground blocks and trees of both generators mix patch by patch, and caves and ores come from the nearer side. Structures in the ring come from the old plan only and keep their ground. The ring is stored in the world like land you have changed, so it stays even when another version of the game comes. Dimensions other than the overworld always get hard borders.

**On a dedicated server**

A dedicated server never switches by itself. Stop it and run `qtcraft-headless --convert-generator <world> --to <version> --mode hard`, or `--mode blend --blend-chunks <width>` for a transition 2 to 16 chunks wide, with `--dimension <name>` for a dimension other than the overworld; the world is a folder in the worlds of the data directory or a path to a world folder. The command makes the same backup, prints its progress and refuses a world that is open.

### <a id="chapter-qtcraft-backpack"></a>Backpack

**Making and placing**

Lay a **chest** in the middle of the crafting table with eight **leather** around it to make a **backpack**. Placed, it is a small container with one row of nine slots: use it like a chest. Broken, it keeps everything inside and drops as one backpack that carries its contents; place it again and they are back in its slots. Pointing at a backpack in the inventory lists what it holds. Backpacks never stack, an empty one neither.

**Opening it from the hand**

Hold a backpack and use it (**R**) while you point at nothing: it opens in your hand. You see its nine slots and your hotbar, but not the rest of your inventory; the backpack's own slot in the hotbar is locked while it is open. Shift-click moves a stack between the backpack and the hotbar.

**What goes in**

Anything but another backpack: no backpack fits into a backpack, neither by hand nor by shift-click. Signal Hoppers fill a placed backpack from above and empty it from below like a chest, but never put a backpack into it. A backpack with something inside is no fuel and no ingredient, and villagers do not take it as payment, so nothing inside is lost by accident.

**See also**

[Backpack](blocks.md#block-qtcraft-backpack), [Leather](items.md#item-qtcraft-leather), [Chest](blocks.md#block-qtcraft-chest)

### <a id="chapter-qtcraft-creative"></a>Creative mode

**Survival and creative**

Every player has a game mode. In **survival** you gather, craft, eat and can die. In **creative** you build freely: every block and item without limit, flying, blocks break at the first strike, nothing hurts you and you never get hungry. A new world asks for the mode of its players in the main menu (**Game mode**); operators change it with `/gamemode creative` or `/gamemode survival` (also for another player: `/gamemode creative Alice`), and `/defaultgamemode` sets the mode of players who join for the first time.

**Flying**

Tap **Space** twice quickly to take off or to stop flying. While flying, **Space** rises, **Shift** sinks and **Ctrl** doubles the speed (10.9 m/s, sprinting 21.6 m/s); the view widens a little. Sinking onto the ground lands you and ends the flight. The showcase world has a platform high above the ground that only flyers reach.

**Creative inventory**

**E** opens the creative inventory: every block and item of the game and of the loaded mods, sorted into tabs (blocks, building parts, tools and armour, food, other items) with a search that finds names in your language, English names and ids like `oak_planks`. A left click takes a full stack, a right click one item, a shift-click puts a full stack straight into the inventory; click a slot to put it there. The bin deletes a stack. **Crafting and armour** leads to the usual inventory with the crafting grid and the armour slots.

**Rules in creative mode**

- Blocks break at once (even bedrock) and drop nothing; chests and furnaces still lose their contents.
- Placing a block keeps your stack, a poured bucket stays full.
- No damage except `/kill`; creatures leave you alone; food stays as it is.
- **Middle mouse** or **B** puts the block you look at into your hand; in survival this selects it when it is in your inventory.

**Changing between the modes**

Survival and creative each have their own inventory and armour. Changing the mode puts the current ones aside and brings back those of the other mode, so creative items never end up in your survival inventory; nothing is lost, and a message in the chat says which inventory you now have. A backpack open in your hand closes. Health and food stay as they were. Chests belong to the world: what you put into a chest in creative mode is there in survival too.

**See also**

[Crafting table](blocks.md#block-qtcraft-crafting_table)

### <a id="chapter-qtcraft-spectator"></a>Spectator mode

**Flying through everything**

In **spectator** mode you look around without taking part: you always fly and pass through blocks, water and lava. **Space** rises, **Shift** sinks and **Ctrl** flies faster, like creative flight (10.9 m/s). The mouse wheel sets the flight speed from a tenth to four times the normal one; the hint at the bottom of the screen shows it. Nothing hurts you, not even the void below the world, and you never get hungry.

**Unseen and untouchable**

Other players do not see you, and creatures neither attack you nor run from you. You cannot break, place or use blocks, attack, trade, open chests or your inventory, and you pick nothing up; pressure plates, projectiles and minecarts pass you by. There is no hotbar, health or food on the screen and no hand in the view, only the crosshair. The player list still names you, greyed at the end of the list. The world loads around you as around any player.

**Changing to and from spectator**

Operators change the mode with `/gamemode spectator` (short `sp`, also for another player: `/gamemode spectator Alice`) and back with `/gamemode survival`, `/gamemode creative` or `/gamemode adventure`; a new world can start in it (**Game mode** in the main menu). Spectator keeps your survival inventory and armour as they are. If you leave spectator mode inside blocks, you come out on top of them, at the nearest free place straight above you.

### <a id="chapter-qtcraft-adventure"></a>Adventure mode

**Playing a prepared world**

**Adventure** is survival for worlds that someone built for you to play: health, hunger, creatures, crafting, eating and fighting work as in survival, and you still open doors, chests, furnaces and crafting tables, switch levers and buttons and trade with villagers. What you cannot do is change the world: blocks do not break when you mine them, and items do nothing to blocks (no placing, tilling, pouring, lighting fire, armour stands or minecarts) unless the world allows it. Armour stands withstand your hits. A short notice says when something is not allowed. Operators switch with `/gamemode adventure` (or `a`), and a new world can start in adventure (**Game mode** in the main menu). Adventure shares its inventory with survival.

**Where breaking and placing are allowed**

The world keeps two allow-lists, which operators change with `/adventure`:
- `/adventure canBreak <item> <block> …`: that item may break those blocks, e.g. `/adventure canBreak iron_pickaxe gold_ore`. Mining then takes as long as in survival and drops what it drops.
- `/adventure canPlaceOn <item> <block> …`: that item may be placed on (or used on) those blocks, e.g. `/adventure canPlaceOn oak_planks stone_bricks`.
- `*` instead of an item stands for every item and the empty hand: `/adventure canBreak * glass`.
- `/adventure` lists the allow-lists, `/adventure remove canBreak <item> [block …]` takes entries away, `/adventure clear` empties both.
The lists belong to the world and apply to every player in adventure mode. Explosions, pistons, liquids, creatures and commands still change blocks as usual; only the players are held back. A glass bottle fills everywhere, since it changes no block.

### <a id="chapter-qtcraft-rules"></a>Game rules

**Game rules**

**keepInventory**: keep the inventory on death (chosen when creating a world). **announceAdvancements**: the other players read in the chat when someone reaches an advancement (on by default). **daylightCycle**: the time of day runs. **mobSpawning**: creatures appear by themselves. **randomTicks**: plants, crops and farmland change by themselves (off in the showcase world). **quasiConnectivity**: pistons also react to power at the block above them, but only after a block update next to them (on by default). **weatherCycle**: the weather changes by itself (off in the showcase world). **mobGriefing**: creatures change blocks (shadewalkers take and place blocks, silverfish hide in stone, farmers harvest, villagers pick up food). Creatures a structure confines (the showcase world's pens and village rows) and creatures without a mind (`/mob … noai`) never do, whatever the rule says. **drowningDamage**: players and creatures that run out of air under water take damage (on by default); off, the air still runs out but nobody drowns. **explosionBlockDamage**: explosions break blocks and light other explosives; off, they still hurt and push but leave every block as it is (see Explosives). **maxEntityCramming** (a number, 24 by default, like the reference): creatures in one block cell beyond this many take damage until no more than that are left, and drop their loot; 0 switches it off. Mob farms use it to kill what drops into a cell of one block. **playerInvulnerabilityTicks** and **mobInvulnerabilityTicks** (numbers, 10 ticks by default, at most 200): how many game ticks a player or a creature cannot be hurt after a hit; a later hit in that time that is stronger than the strongest so far deals only the difference; 0 makes every hit count. Starving is a hit like any other; lava, fire and magma keep their own rhythm whatever the rules, one hit every 0.5 s. Show a rule with `/gamerule <rule>`; operators change it with `/gamerule <rule> true|false`. The chapter Commands lists every command.

### <a id="chapter-qtcraft-commands"></a>Commands

**Using commands**

Open the chat with T (or /) and type a command starting with `/`. `/help` lists the commands you may use by group (general, players, items, creatures, building, world, finding, server, other), `/help <group> [page]` describes the commands of a group page by page, `/help <command>` shows how to use one and, for `/locate` and `/locatebiome`, which structures and biomes this world has. In “Manage server” the Commands page lists every command with its description and a search field; clicking one puts it into the command line. `~` stands for your position in coordinates (`~2` is two blocks further). A server without a window (`qtcraft-headless --console`) reads the same commands from its console, there without the leading `/`; every command is written to the server log with who ran it.

**Operators and confirmations**

Most commands are for **operators**. In single player you are always an operator; on a server, operators make others operators with `/op <player>` and take the rights away with `/deop`. Every player may use `/help`, `/list`, `/locatebiome`, reading a game rule, `/confirm` and `/cancel`. Commands that destroy a lot wait for `/confirm` (within 30 s; `/cancel` drops them): `/regenerate`, `/fill` and `/clear` of more than 4096 blocks, `/remove` of more than 16 entities, of armour stands or in the whole world.

**Players**

- `/list`: who is online
- `/locatebiome <biome>`: where the nearest place of a biome is
- `/locate <structure>`: where the nearest village (`village`), mine shaft (`mineshaft`, with its way in from the surface), dungeon (`dungeon`), coastal tower (`coastal_tower`), stronghold (`stronghold`) or surface structure (`desert_temple`, `witch_hut` …) is (operators; `/help locate` names them all); `/village [<x> <z>]`: its state as JSON, with beds and workstations
- `/kick <player> [reason]`: disconnect a player (he may come back)
- `/ban <player> [reason]`, `/unban <player>`, `/banlist`: keep a name out of this world
- `/whitelist on|off|list|add <player>|remove <player>`: with the whitelist on, only listed players and operators join; a ban holds for operators too
- `/op [player]`, `/deop <player>`: operator rights; `/op` alone lists the operators
- `/tp <x> <y> <z>`, `/tp <player>`, `/tp <player> <x> <y> <z>`, `/tp <player> <target player>`: teleport
- `/say <message>`: a chat line to everyone as the server
Operators, bans and the whitelist are saved with the world. The host of a world cannot be kicked, banned or lose his rights.

**Repairing and cleaning up**

- `/regenerate [<x> <z> [<x2> <z2>]]`: generate the chunk at your feet (or the chunks of an area, at most 64) again as the world type makes it; every change in it is lost, chests and furnaces in it lose their contents
- `/remove <mobs|hostile|animals|ambient|items|stands|all|<creature>|item:<item>> [radius|world]`: remove entities within 32 m (at most 256 m) or in the whole loaded world; `all` means creatures and items
- `/fill <x1> <y1> <z1> <x2> <y2> <z2> <block> [replace <block>]` and `/clear <x1> <y1> <z1> <x2> <y2> <z2> [block]`: fill a box or turn it into air, at most 32768 blocks; `replace` and the block of `/clear` limit the change to one kind of block
- `/setblock <x> <y> <z> <block>`
- `/save`: save now; `/backup [label]`: save and copy the world folder into the folder backups next to the worlds, named with date and time
- `/worldinfo`: loaded chunks, entities, tick times and memory
- `/limits`: the server's limits with their ranges; `/limits set <key> <value>` changes one at once, `/limits reset <key>` sets it back to its default (a dedicated server writes the change into server.json, a single-player world keeps it in world.json with the next save)

**Time and ticks**

- `/time [set day|night|<seconds>]`, `/time add <seconds>`
- `/gamerule <keepInventory|announceAdvancements|daylightCycle|mobSpawning|randomTicks|fireSpread|quasiConnectivity|weatherCycle|mobGriefing|explosionBlockDamage|drowningDamage> [true|false]`; `/gamerule spawnChunkRadius [0-16]`: the chunks around the spawn that stay loaded (0 none, 1 the spawn chunk, 2 the 3 × 3 around it …); `/gamerule maxEntityCramming [0-4096]`: creatures in one block cell beyond which they take damage (0 never); `/gamerule playerInvulnerabilityTicks [0-200]` and `/gamerule mobInvulnerabilityTicks [0-200]`: the game ticks without damage after a hit (0 none)
- `/weather [clear|rain|thunder] [seconds]`: shows the weather; operators set it, for that many seconds or as long as it would last
- `/gamemode [survival|creative|adventure|spectator] [player]`: shows or changes the game mode, `/defaultgamemode [mode]`: the mode of new players
- `/adventure`: shows or changes what players in adventure mode may break and place on (see Adventure mode)
- `/tick freeze` and `/tick unfreeze`: the world stands still (time of day, creatures, liquids, plants, machines, hunger), players keep moving; `/tick step [ticks]` moves a frozen world on
- `/tick rate <1..100>` or `/tick rate reset` (20 per second): how fast the world runs
- `/tick sprint <ticks|seconds s|minutes min|hours h|days d>`: run that much game time as fast as possible (`/tick sprint stop` ends it)
- `/tick query`: rate, measured rate, freezing and the time per tick phase
Rate and freezing are not saved; a world always opens normally.
- `/forceload add <x> <z> [<x2> <z2>]`, `/forceload remove <x> <z> [<x2> <z2>]|all`, `/forceload query [<x> <z>]`: keeps chunks loaded although no player is near them (block coordinates of a chunk or of the corners of an area, at most 256 chunks at once and `forcedChunks` in the world), lets them go or lists them; circuits connected to a forced chunk stay loaded with it
- `/flight start <track> [<seconds>]`, `/flight stop`, `/flight`: flies yourself along a camera flight of the content, or holds you at that many seconds of it; `/flight` lists the tracks. It needs a game mode that flies and the dimension of the track; the time of day and the weather of the track hold during the flight, and the world gets its own back afterwards. Death, another game mode or dimension and leaving end it.

**Items, creatures and armour**

- `/give <item> [count]`, `/spawnitem <item> [count]`
- `/summon <creature> [count] [noai]` (at most 64 awake summoned creatures, server limit `summonLimit`; creatures of the world do not count), `/kill`, `/heal`, `/feed [points]`
- `/mob <nearest|looking|id|creature> noai <on|off>` takes a creature's mind away or gives it back, like `noai` in `/summon`: without a mind it neither walks, swims, attacks nor teleports and changes no block, but it still falls, is pushed and takes damage; it stays with the world. `/mob <nearest|looking|id|creature> kill` kills it without loot. A kind of creature (`shade_dragon`) picks the nearest one of it at any distance.
- `/equip <set|armour|clear>` puts on armour (`/equip iron`)
- `/enchant <enchantment> [level]` enchants the item in your hand (`/enchant sharpness 5`) up to the enchantment's highest level, if it fits the item and is neither on it already nor conflicts with one that is; an enchanted book takes any
- `/summon armor_stand [property=value …]` and `/armorstand <nearest|looking|id> <property> [values]` place and change armour stands. Properties: `pose <head|body|left_arm|right_arm|left_leg|right_leg> <x> <y> <z>` (degrees), `rotation <degrees>`, `arms`, `plate`, `small`, `showname` with `true|false`, `name [text]`, `equip <set|item>`, `enchant <enchantment> <level>` (enchants the held item), `cape <cape|none>`, `clear`, `reset`; `info` lists them. Stand ids are only valid until the world is loaded again; scripts use `nearest` or `looking`. In `/summon` values follow `=` separated by commas: `/summon armor_stand equip=iron pose=right_arm,90,0,0 small`.

**Commands from mods**

Mods add commands as macros (`commands/*.json`): a name and command lines that run one after another with your rights, so a macro never lets you do more than you may do anyway. `/help` lists them with the others.

### <a id="chapter-qtcraft-multiplayer"></a>Multiplayer

**Joining a server**

Choose **Multiplayer** in the main menu, type the server's address and your player name and click **Join**. An address is `host`, `host:port`, `192.168.1.20:25601` or `[IPv6 address]:port`; without a port the game uses 25600. Give the password only if the server has one. While the game connects and logs in you can cancel; if the server refuses you, the screen says why (wrong password, full server, other mods, a name that belongs to someone else, a ban). Servers you joined appear under **Recent servers**: a click puts the address into the field, **Join** joins at once, **×** removes the entry. Passwords are never saved.

**Opening your world to the LAN**

In a single-player world, open the menu (Esc) and choose **Open to LAN**. Pick a port (0 takes any free one), an optional password and how many players may join, then **Open to other players**. The screen shows the port and the addresses of your computer; friends in the same network join with one of them. The world is offered over IPv4 only, which your router keeps inside your network; **Also over IPv6** adds IPv6 addresses, which are often reachable from the internet, so set a password then. You keep playing as before and stay the world's operator; **Stop hosting** or leaving the world closes it again. The firewall may ask once whether QtCraft may accept incoming connections.

**Dedicated server and the internet**

A server without a window runs with `qtcraft-headless --server`; its settings (name, message of the day, port, password, player limit, world, view distance, operators) are in `server.json` in its data folder, written at the first start. Players over the internet need the server's port forwarded in the router to the server computer, or a server with a public address; QtCraft uses no relay servers.

**Other players**

Hold **Tab** to see who is online: the server's name and message of the day, every player with operators marked and your own name highlighted. The chat tells when somebody joins or leaves. If the connection ends, the game says why; **Join again** connects to the same server, **Back to menu** leaves. In the menu (Esc) of a network game, **Disconnect** leaves the server; the server keeps your inventory and position.

**Limits of the security**

There are no accounts: every installation has a random key that proves your name on each server (the first player to use a name on a server keeps it). Every connection is encrypted. Each server has its own certificate, which your game remembers at the first join; if a server later shows another one, the game refuses to connect, because someone may be listening in. Choose **Forget the old certificate** only when the server's owner tells you he made a new one. Open a server to the internet only with a password and to people you know.

### <a id="chapter-qtcraft-texture_packs"></a>Texture packs

**Choosing a look**

**Settings → Texture packs** changes how blocks, items, creatures, your character and the icons look. **QtCraft HD** paints the game's own textures at 32, 64 or 128 pixels with finer detail; **Storybook** is a small pack of drawn images with outlines and warm colours. Changes apply at once, also in a running world, and only on your computer: other players keep their own choice.

**Settings → General → Texture filtering** keeps distant ground seen at a flat angle sharp and free of stripes and rings: *4×* by default, *8×* a little sharper still, *2×* and *Off* cost the graphics card less (*Off* shows rings on far grass).

**Several packs at once**

Switch on up to 16 packs. A pack you switch on goes to the top; the arrows change the order. For every texture the highest pack that has it wins, then the next one, and finally the game's own texture, so a small pack can change just a few blocks.

**Your own packs**

A pack is a folder with a **texturepack.json** and PNG images (or texture descriptions) in **textures/qtcraft/**, one per texture, all of the same size from 16 to 512 pixels. **Open texture pack folder** in the settings shows where they go; **Reload** reads them again after a change. Mods can bring packs of their own.

**When something is wrong**

A damaged image or one of the wrong size is skipped and listed under its pack; that texture then comes from the next pack. Very large packs are shown at a lower resolution when the graphics card or the memory would not take them, and the settings say so.

### <a id="chapter-qtcraft-music"></a>Music

**Tracks or generated music**

Now and then music plays, with a pause of several minutes between two pieces. **Settings → Audio → Music** chooses where it comes from: the **Scott Buckley tracks** (the default) or **generated** pieces the game composes itself.

Videos or streams that contain these tracks may get a YouTube Content ID claim. If you record or stream, switch to generated music.

**Where which music plays**

In the overworld the tracks follow the day, the night and the caves; each biome of the nether has its own, and the menus have theirs. Walking from day into a cave lets a piece play to its end, the next one fits the new place. Going through a portal or back to the menu fades the piece out, and the next one starts soon. Where no track fits, a generated piece plays. Mods can bring tracks of their own.

**Credits**

The tracks are licensed under the Creative Commons Attribution 4.0 International licence (CC BY 4.0): https://creativecommons.org/licenses/by/4.0/ The game ships its text as **CC-BY-4.0.txt** with the other licences. They were converted to Ogg Vorbis; nothing else was changed.

'Borealis' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Cobalt' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Ephemera' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Hymn To The Dawn' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'In Search Of Solitude' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'In This Moment' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Intervention' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Katabasis I (The Weight of Air)' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Machina' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Moonlight' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Shadows and Dust' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'She Moved Mountains' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'The Old Ones' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au

'Unraveling' by Scott Buckley - released under CC-BY 4.0. www.scottbuckley.com.au
