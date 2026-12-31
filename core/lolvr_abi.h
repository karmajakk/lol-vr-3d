// lol-vr-3d — the data the engine (ScummVM, Kyra) shares with the VR app: ONE definition, used by both.
// (1.5.5) Before, each side had its own copy, kept in step by hand; a field added, removed or moved
// on one side only shifted every field after it, without a word. This file is the only copy:
// scripts/build.sh and scripts/dev/common.sh copy it into the ScummVM tree
// (engines/kyra/engine/lolvr_abi.h) at each build; the app includes it from here.
// Add a field at the end of a structure only; the engine's retro_lolvr_struct_size still lets the
// app check that both were built from the same version of this file.
#ifndef LOLVR_ABI_H
#define LOLVR_ABI_H

#include <stdint.h>

// lol-vr: game state shared with the VR frontend. The frontend reads it through
// retro_lolvr_state(), exported by the libretro core.
struct LolvrGameState {
	int32_t version;
	int32_t level;        // current level number (0 before a game is started)
	char tileset[16];   // level graphics set, e.g. "FOREST1"
	uint32_t sfxSerial;   // incremented each time a sound effect is played
	int32_t sfxTrack;
	int32_t sfxVolume;    // 0..255
	uint32_t hurtSerial;  // incremented each time a party member takes damage
	int32_t hurtDamage;
	uint32_t hitSerial;   // incremented each time the party damages a monster
	int32_t hitDamage;
	char sfxName[16];   // sound file of the last effect, e.g. "DOORMTOP" (empty if none)
	int32_t reserved[4];  // [0] dungeon loop ticks, [1] control mode, [2] bit 0: automap open, bit 1: game menu open
};

// lol-vr-3d: a monster or an item near the party, drawn by the engine at full size (as if right in
// front of the party) into a private 176 x 120 picture.
struct LolvrSprite {
	int16_t x, y;        // position in the level: block x * 256 + fine x (same for y)
	uint8_t kind;        // 0 monster, 1 item
	uint8_t ceiling;     // hangs from the ceiling
	int16_t x0, y0, x1, y1; // drawn part of the picture (x1, y1 excluded)
	uint32_t version;    // changes when the picture changes
	uint16_t id;         // object number (monster | 0x8000, or item)
	uint8_t flying;      // an item in flight: its height (the game's flyingHeight), else 0
	uint8_t flightDir;   // its direction of flight, 0 north .. 3 west
};

// lol-vr-3d: an object in flight (thrown item, projectile), updated at each step of its flight.
struct LolvrFlight {
	uint16_t item;       // 0 = none
	uint16_t x, y;       // position in the level, as LolvrSprite
	uint8_t height;      // the game's flyingHeight
	uint8_t dir;         // 0 north .. 3 west
};

// lol-vr-3d (1.35): stairs, where they lead, and the walls of the level there (as the party left it, or as
// the game's files give it), so that the 3D dungeon can show what is at their foot.
struct LolvrStairs {
	int16_t block;       // the block of the stairs, in this level
	int16_t below;       // which of the levels below (index in lower[])
	int16_t toBlock;     // where the party arrives, and which way it faces
	int16_t toDir;
	int16_t up;          // (1.36) 1: stairs that go up
	int16_t pad;
};
struct LolvrLowerLevel {
	int32_t level;
	int32_t sameSet;     // the same set of wall drawings as this level
	uint8_t walls[1024 * 4];
	uint8_t vmpMap[256];    // as wllVmpMap, wllWallFlags
	uint8_t wallFlags[256];
	uint8_t same[256];      // this wall type is drawn as in the current level
};

// lol-vr-3d: the current level, for the 3D dungeon. The frontend reads it through
// retro_lolvr_level(). The pointers stay valid until gfxSerial changes.
struct LolvrLevelData {
	int32_t version;          // 1
	uint32_t gfxSerial;       // incremented each time level graphics are (re)loaded
	uint32_t wallsSerial;     // incremented each time the walls array below changes
	int32_t level;            // 0 = no level loaded
	int32_t block;            // party position: block index (y * 32 + x)
	int32_t direction;        // 0 north, 1 east, 2 south, 3 west
	int32_t inDungeon;        // 1 while the dungeon loop runs
	uint8_t walls[1024 * 4];  // wall type of each side (N, E, S, W) of each block
	const uint8_t *wllVmpMap; // 256: wall type -> VMP page (0 = nothing drawn)
	const uint8_t *wllWallFlags; // 256
	const int8_t *wllShapeMap;   // 256: wall type -> decoration
	const uint16_t *vmp;      // VMP table
	int32_t vmpLen;
	const uint8_t *vcnBlocks; // 8x8 blocks, 4 bits per pixel (32 bytes each)
	const uint8_t *vcnShift;  // per block palette shift
	int32_t vcnCount;
	const uint8_t *vcnColTable; // 128
	uint8_t palette[384];     // 128 colours, 6-bit VGA
	// Each wall type drawn by the engine itself, seen face on one step away (128 x 96 pixels),
	// with its decorations and doors: palette indices, and 0/255 coverage.
	uint32_t wallCaptureSerial;  // incremented each time the captures below are redone
	int16_t wallSlot[256];       // wall type -> capture slot (-1 = none)
	int32_t wallSlots;
	const uint8_t *wallPixels;   // wallSlots * 128 * 96
	const uint8_t *wallAlpha;    // wallSlots * 128 * 96
	uint8_t screenPalette[768];  // 256 colours, 6-bit VGA, at capture time
	// Bit k set: monsters or items in the block k steps ahead of the party (0 = its own block).
	int32_t nearObjects;
	// The door of each wall type alone (doors stand in the middle of their block, not on its face).
	const uint8_t *doorPixels;   // wallSlots * 128 * 96
	const uint8_t *doorAlpha;
	// Monsters and items near the party (up to 32), redrawn as the game goes.
	uint32_t spriteSerial;
	int32_t spriteCount;
	LolvrSprite sprites[32];
	const uint8_t *spritePixels; // 32 * 176 * 120 palette indices
	const uint8_t *spriteAlpha;
	// 1 while the scene window shows something else than the dungeon (shop, dialogue, special scene)
	int32_t sceneBusy;
	// Brightness of the palette on screen compared to the level palette (256 = full light): dark
	// places, the lamp, fades.
	int32_t light;
	// Spell being cast: what changed in the scene window (176 x 120, palette indices; alpha 0/255)
	// since the spell began, i.e. its effects drawn over the dungeon. spellSerial changes each update.
	int32_t spellBusy;
	uint32_t spellSerial;
	const uint8_t *spellPixels;
	const uint8_t *spellAlpha;
	// 1 while the text field is expanded (83,122 - 318,179): conversations and shops, often with
	// the speaker's portrait in it.
	int32_t textBox;
	// The item held by the pointer (0 = none) and the game's mouse cursor (its picture: palette
	// indices, cursorKey = transparent; the palette on screen when it was set, 6-bit VGA).
	int32_t itemInHand;
	uint32_t cursorSerial;
	int32_t cursorW, cursorH, cursorHotX, cursorHotY, cursorKey;
	uint8_t cursorPixels[64 * 64];
	uint8_t cursorPalette[768];
	// A door between closed and open, per wall type: how many rows of the capture it is raised
	// (0 = closed, or not a door). Its capture (doorPixels) shows it closed.
	uint8_t doorRaise[256];
	// Objects in flight: they move every tick (a throw lasts a fraction of a second), faster than
	// the sprite capture; flightSerial changes at each step.
	uint32_t flightSerial;
	LolvrFlight flights[8];
	// The spell levels menu of a character (after its magic button): the character (-1 = closed)
	// and how many levels it can cast now (they are listed from level 1).
	int32_t magicMenu;
	int32_t magicLevels;
	// The pictures of places (a hut, a keep, a marina) the game shows in the scene window when the
	// party walks into their picture on a wall: placeCount images of 176 x 120 RGB (8 bits), one
	// per wall type placeType[i]. placeSerial changes when one is added.
	uint32_t placeSerial;
	int32_t placeCount;
	int32_t placeType[16];
	const uint8_t *placeRgb;
	// A scene shows its own picture or animation in the scene window (a shop, a person, a
	// cutscene). 0 when the window still shows the dungeon (a remark, a monster that talks).
	int32_t scenePicture;
	// Where the scene shows on the game screen: x | y << 9 | w << 16 | h << 25 (0: the view,
	// 112, 0, 176 x 120). Some cutscenes use the whole width.
	uint32_t sceneRect;
	int32_t spellCount; // the spells on the scroll (a new one: the headset opens the spellbook window)
	// The atlas as the party explores it, for the headset's live map window: the flags of each
	// block (bits 0-2 set: explored, as in the game's map), the map class of each wall type
	// (_wllAutomapData: 0xC0 solid, low 5 bits a symbol, 0x1F none), whether the party has the
	// map, the level's map title and its legend (a place's name shows once its block is
	// explored; a mark on the map when markBlock is not 0xFFFF). Texts are in the game's code
	// page. mapSerial changes with any of them.
	uint32_t mapSerial;
	int32_t mapAvailable;
	uint8_t mapFlags[1024];
	const uint8_t *mapClass;
	char mapTitle[40];
	int32_t mapLegendCount;
	uint16_t mapLegend[32][3]; // trigger block, mark block (0xFFFF: none), symbol
	char mapLegendText[32][40];
	// The atlas page itself, as the game draws it (320 x 200, RGB), at each change (mapSerial).
	const uint8_t *mapRgb;
	// The 48 inventory slots, as the game draws them (8 per row, 6 rows, cells of 22 x 22 pixels:
	// 176 x 132, RGB), for the headset's inventory window; invSerial changes with them.
	uint32_t invSerial;
	const uint8_t *invRgb;
	// An animation of a script is playing (a wall crumbling under a hammer...), even outside a
	// conversation: the headset shows the game's view while it runs.
	uint32_t animBusy;
	// The lantern, in a dark place (caves...): 0 full of oil .. 7 nearly empty, 8 out ; -1 where
	// the lantern does not matter (outdoors, lit places).
	int32_t lamp;
	// The game menu open (the floppy): its box, x | y << 9 | w << 16 | (h / 2) << 25 (0: none).
	uint32_t menuRect;
	// A spell changing the colours of the whole view (Freeze: blue, with the palette): 1 while it does,
	// and the colour change as a matrix (new rgb = M * rgb at the spell's start), 256 = 1, by rows.
	uint32_t spellTint;
	int16_t spellMatrix[9];
	// lol-vr-3d (0.88): what the game's view (the scene window) shows, as the engine draws it — the
	// headset reads it instead of guessing from the picture. viewSerial changes with each new content.
	// viewKind: 0 the dungeon (the maze, drawn by drawScene), 1 a picture of the scene's own (a place,
	// a person, an animation), 2 cleared to black. viewPlace: the wall type of the place whose picture
	// the view shows (-1: none, or another picture).
	uint32_t viewSerial;
	int32_t viewKind;
	int32_t viewPlace;
	uint32_t viewHash;    // the view's pixels (a hash): the same picture again has the same hash
	// lol-vr-3d (1.1): what a click on each wall type does (_specialWallTypes, 256: 0 nothing, a lever,
	// a niche, a button...): the headset turns to a side wall only for one that answers a click.
	const uint8_t *specialWallTypes;
	// lol-vr-3d (1.9): the party's state, for the headset's tips: each character's life and magic (0 when
	// the place is empty), whether the item held can be used on a character (a potion...: a right click on
	// a portrait), and which of the 48 inventory slots hold something.
	int16_t charHp[4], charHpMax[4], charMp[4], charMpMax[4];
	int32_t handUsable;
	uint8_t invUsed[48];
	int32_t partyHas; // (1.9.2) bit 0 the compass, bit 1 the magic atlas, bit 2 the lantern, bit 3 (1.10.2) the scroll of spells
	// (gestures) bits 0-3: the character is ready (alive, not recovering); bit 4: a hostile monster on the block ahead;
	// bits 5-8: the character holds a weapon that shoots; bit 9: a hostile monster farther ahead (2 or 3 blocks), in sight
	int32_t charReady;
	int8_t charLevels[4]; // how many levels of the chosen spell each one can cast now
	// (1.22) the party's last step leads to another level right away: the headset goes dark on such a step, and on no other
	int32_t stepLeaves;
	// (1.22) the spell scroll or the compass being given to the party: the place of its animation on the game's screen,
	// packed as sceneRect (0: none)
	uint32_t giftRect;
	// (1.25.3) the compass as the game last drew it (32 x 28, RGB, the top of the right column), whatever the screen shows
	// now; compassSerial changes with each drawing (0: none yet)
	uint32_t compassSerial;
	const uint8_t *compassRgb;
	int32_t lineWall; // the last message printed is "you can't go that way"
	// (1.28) the button that opens the door right ahead: where a click on it counts, on the game's screen, packed as
	// sceneRect (0: no such button)
	uint32_t doorButton;
	// (1.28.1) the answers offered at the bottom of the text box (HELP, KILL, LEAVE): the line of the screen just under
	// them (0: none now); and the turns of the game's main loop: it stands still while a scene plays or somebody speaks
	int32_t answersBottom;
	uint32_t mainTurns;
	// (1.33) the character sheet open over the 3D dungeon, drawn aside while the game goes on: whose (-1: none), and its
	// picture (208 x 120, RGB); sheetSerial changes with each drawing
	int32_t sheetChar = -1;
	uint32_t sheetSerial = 0;
	const uint8_t *sheetRgb = nullptr;
	int32_t newGame = 0; // (1.34.1) this game was started anew, not loaded: its opening scene is coming
	int32_t textOn = 1; // (1.33) the game writes what the voices say (its menu: Voice & Text)
	// (1.35) the stairs of this level that go down, and the levels they lead to; stairsSerial changes with them
	uint32_t stairsSerial = 0;
	int32_t stairsCount = 0;
	LolvrStairs stairs[8];
	int32_t lowerCount = 0;
	LolvrLowerLevel lower[4];
};

#endif // LOLVR_ABI_H
