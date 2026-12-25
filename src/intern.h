
/*
 * REminiscence - Flashback interpreter
 * Copyright (C) 2005-2019 Gregory Montoir (cyx@users.sourceforge.net)
 * Atari ST port changes Copyright (C) 2026 Neil Rackett
 */

#ifndef INTERN_H__
#define INTERN_H__

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <stdint.h>

#undef ARRAYSIZE
#define ARRAYSIZE(a) (int)(sizeof(a)/sizeof(a[0]))

// Two Atari builds share ATARIST: STDL, RS.CFG, the title's menus, the
// sound, record and replay. The ST build (FLASHBAK.TOS) draws its
// picture in planar layers of its own (video_st.cpp) and quantises it
// to 16 colours; the 030 build (ATARIST_030, FBACK030.TOS, for a TT or
// a Falcon) keeps upstream's chunky layers and shows them in 256
// colours. Everything that is the planar picture is ST_PLANAR, the ST
// build's alone.
#if defined(ATARIST) && !defined(ATARIST_030)
#define ST_PLANAR
#endif
// The ST's 16 colours made from the engine's 256 (st_palette.cpp): the
// ST build's, and the experimental build's (ATARIST_030_ST), which on
// an ST hands them to STDL's SDL2 add-on so both show the same colours.
#if defined(ST_PLANAR) || defined(ATARIST_030_ST)
#define ST_COLOURS
#endif

// gcc 4.6 will not inline into a function it considers large, and
// the engine's per-frame workers are exactly that: the profile found
// 45840 calls a run into an out-of-line copy of READ_BE_UINT16, 90
// times a frame at ~90 cycles each for a two-byte read.
#ifdef __GNUC__
#define INLINE_ALWAYS inline __attribute__((always_inline))
#else
#define INLINE_ALWAYS inline
#endif

INLINE_ALWAYS uint16_t READ_BE_UINT16(const void *ptr) {
	const uint8_t *b = (const uint8_t *)ptr;
	return (b[0] << 8) | b[1];
}

INLINE_ALWAYS uint32_t READ_BE_UINT32(const void *ptr) {
	const uint8_t *b = (const uint8_t *)ptr;
	return (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
}

INLINE_ALWAYS uint16_t READ_LE_UINT16(const void *ptr) {
	const uint8_t *b = (const uint8_t *)ptr;
	return (b[1] << 8) | b[0];
}

INLINE_ALWAYS uint32_t READ_LE_UINT32(const void *ptr) {
	const uint8_t *b = (const uint8_t *)ptr;
	return (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
}

inline int16_t ADDC_S16(int a, int b) {
	a += b;
	if (a <= -32768) {
		return -32768;
	} else if (a >= 32767) {
		return 32767;
	}
	return a;
}

inline int16_t S8_to_S16(int8_t a) {
	return ((uint8_t)a) * 0x101;
}

template<typename T>
inline void SWAP(T &a, T &b) {
	T tmp = a;
	a = b;
	b = tmp;
}

template<typename T>
inline T CLIP(const T& val, const T& a, const T& b) {
	if (val <= a) {
		return a;
	} else if (val >= b) {
		return b;
	}
	return val;
}

#undef MIN
template<typename T>
inline T MIN(T v1, T v2) {
	return (v1 < v2) ? v1 : v2;
}

#undef MAX
template<typename T>
inline T MAX(T v1, T v2) {
	return (v1 > v2) ? v1 : v2;
}

#undef ABS
template<typename T>
inline T ABS(T t) {
	return (t < 0) ? -t : t;
}

enum Language {
	LANG_FR,
	LANG_EN,
	LANG_DE,
	LANG_SP,
	LANG_IT,
	LANG_JP,
};

enum ResourceType {
	kResourceTypeAmiga,
	kResourceTypeDOS,
	kResourceTypeMac,
	kResourceTypePC98,
	kResourceTypeSega,
};

enum Skill {
	kSkillEasy = 0,
	kSkillNormal,
	kSkillExpert,
};

enum WidescreenMode {
	kWidescreenNone,
	kWidescreenAdjacentRooms,
	kWidescreenMirrorRoom,
	kWidescreenBlur,
	kWidescreenCDi,
};

enum {
	kWidescreenBorderCDiW = 52,
	kWidescreenBorderCDiH = 224
};

struct Options {
	bool bypass_protection;
	bool enable_password_menu;
	bool enable_language_selection;
	bool fade_out_palette;
	bool use_tile_data;
	bool use_text_cutscenes;
	bool use_seq_cutscenes;
	bool use_words_protection;
	bool use_white_tshirt;
	bool use_prf_music;
	bool play_asc_cutscene;
	bool play_caillou_cutscene;
	bool play_metro_cutscene;
	bool play_serrure_cutscene;
	bool play_carte_cutscene;
	bool play_gamesaved_sound;
	bool restore_memo_cutscene;
	bool order_inventory_original;
	bool fix_fmopl_e0_reg;
	bool skip_intro;
	// ST port: how 224 lines meet a 200-line screen. The three
	// booleans below it are the old spellings, read as aliases.
	int screen;
	bool crop_screen;
	bool overscan;
	bool music;
	int music_volume;     // ST port: YM music level, percent of full
	int cheats;           // ST port: the engine's cheat bits, see RS.CFG
	bool log_fps;
	bool bench;
	bool logging;
	bool frame_skip;
	bool blitter;
	bool overscan_bottom;
	bool megaste_speedup;  // ST port: 16MHz and cache on a Mega STE
	bool double_buffer;    // ST port: draw on a hidden page, VBL-synced flip
	bool palette_custom;   // ST port: PALETTE\ room palettes and Ctrl+P
	bool palette_hue;      // ST port: match custom palettes by hue
	bool ste_sound;        // ST port: open the STE sample device at all
	int refresh_rate;      // ST port: 50 or 60Hz; the machine's own if neither
	bool music_mod;        // ST port: with music on, the .mod tracks where the STE can play them
	int sound_quality;     // ST port: the STE voice device's rate, a SoundQuality
	bool experimental;     // ST port, hidden: show work in progress
	int record;            // ST port, hidden: RECnn.DEM to write, -1 none
	int replay;            // ST port, hidden: RECnn.DEM to play back, -1 none
	bool replay_hash;      // ST port, hidden: hash every replayed frame
	int ab;                // ST port, hidden: kAb* bits, each turning one optimisation off
	int replay_dump;       // ST port, hidden: replayed frame to write out as DMP.BIN, 0 none
	int cutscene;          // ST port, hidden: play this one cutscene (cutscene=0x34) and quit, -1 none
	int screen_pages;      // ST port, hidden: the 030 build's display pages, 2 or 3 (0: 3)
#ifdef ATARIST_030_ST
	bool checkerboard;     // experimental build on an ST: colours between two of the 16 as both
#endif
};

// ST port: ab= in RS.CFG, for measuring an optimisation against what it
// replaced inside one binary - the only fair comparison on a Mega STE,
// whose cache moves frame times with the code layout
enum {
	kAbNoMonsterKeep = 1 << 0,     // monster sprites share one buffer again
	kAbSmallBankArena = 1 << 1,    // the 28K bank arena on any machine
	kAbRemapBumpAlways = 1 << 2,   // every palette patch renews the remap
	kAbNoBakes = 1 << 3,           // every sprite decoded and drawn from chunky: the reference
	kAbNoDisplayList = 1 << 4,     // restore and redraw every sprite every frame
	kAbChunkyBake = 1 << 5,        // bake through a chunky decode, not from the Amiga planes
	kAbNoRoomCache = 1 << 6,       // decode every room afresh, revisits too
	kAbNoPreshift = 1 << 7,        // no copies shifted to a sprite's phase: the shift chain every time
	// cutscenes: the first three switch an optimisation off, the rest
	// switch a stage off altogether, to measure what it costs (taking
	// the drawing out empties the change boxes, so the copies shrink
	// with it: read those from the per-frame stats, not the total)
	kAbCutNoSegCache = 1 << 8,     // every polygon walked afresh (no shape sprites either)
	kAbCutNoShapeSprites = 1 << 9, // foreground shapes drawn as polygons
	kAbCutNoIdleBake = 1 << 10,    // shapes baked only when drawn, never in a frame's wait
	kAbCutNoDraw = 1 << 11,        // shapes parsed, not drawn
	kAbCutNoPush = 1 << 12,        // frames never copied to the screen
	kAbCutNoRestore = 1 << 13,     // the back page not restored from the background
	kAbCutNoPalette = 1 << 14,     // palette changes ignored
	kAbCutNoText = 1 << 15,        // captions and text not drawn
	// cutscenes, the 8MHz round: each puts one change back as it was
	kAbCutPollAlways = 1 << 16,    // input polled after every opcode, not once a frame
	kAbCutOldPalette = 1 << 17,    // every palette change converts and writes all 32 entries
	kAbCutHideAlways = 1 << 18,    // copyScreen scene-wide, and late frames there hidden three in four
	kAbRingFirst = 1 << 19,        // the sprite ring sized first, leaving the room cache what is over
	kAbCutSkipBursts = 1 << 20,    // late cutscene frames skipped up to three in a row, not spread out
	kAbCutSmallArenas = 1 << 21,   // a 4MB machine's cutscene caches at the 2.5MB sizes
	kAbCutNoBand = 1 << 22,        // cutscene pages untracked: every copy, clear and push the whole page
	// the 030 build's
	kAb030NoKeptFrames = 1 << 23,  // every character's frame and object piece decoded at every draw
	kAb030NoCompare = 1 << 24,     // STDL converts every group pushed, changed or not
	kAbNoDeep = 1 << 25            // the ST build in 16 colours on a TT or a Falcon too
};

// ST port: the four screen modes, in the order the menu cycles them
// - the default first. Fit crops two lines off each end and drops
// every eleventh between, Fill crops 12 off each end, Top opens the
// top border, Full opens both.
enum ScreenMode {
	kScreenFit = 0,
	kScreenFill = 1,
	kScreenTop = 2,
	kScreenFull = 3,
	kScreenModes = 4
};

// ST port: the rate the STE's voice device mixes the modules and the
// sampled effects at. Twice the rate is twice the treble and twice the
// mixing time: with the modules playing, the intro's longest scene
// took 43% longer to draw on an 8MHz STE, and a Mega STE at 16MHz
// showed 267 of its 370 frames instead of 326 (Hatari, cycle-exact).
enum SoundQuality {
	kSoundNormal = 0,     // 6258Hz
	kSoundHigh = 1        // 12517Hz
};

// ST port: fixed-row text is placed on a row it survives Fit on
// (see ST_textRow); elsewhere the row is used as written.
#ifdef ST_PLANAR
int ST_textRow(int y);
#define TEXT_ROW(y) ST_textRow(y)
#else
#define TEXT_ROW(y) (y)
#endif

struct Features {
	bool has_extended_intro;
	bool has_bigendian_data;
	int resolution_scale;
	bool has_copy_protection;
};

struct Color {
	uint8_t r;
	uint8_t g;
	uint8_t b;
};

struct Point {
	int16_t x;
	int16_t y;
};

struct Demo {
	const char *name;
	uint8_t level;
	uint8_t room;
	uint8_t x, y;
};

struct DemoMac {
	uint8_t level;
	uint8_t room;
	uint8_t x, y;
	uint8_t rnd;
};

struct Level {
	const char *name;
	const char *name2;
	const char *nameAmiga;
	uint8_t cutscene_id;
	uint8_t sound;
	uint8_t track;
};

enum ObjectType {
	kObjectTypeConrad       = 1,  // player character
	kObjectTypeCollectible  = 3,  // inventory / pickup item
	kObjectTypeMonster      = 10, // enemy
	kObjectTypeRenderAbove  = 11, // rendered with priority (above others)
	kObjectTypeDestructible = 12, // can be hit by gun (like a breakable object)
};

struct InitPGE {
	uint16_t type;
	int16_t pos_x;
	int16_t pos_y;
	uint16_t obj_node_number;
	uint16_t life;
	int16_t data[4];
	uint8_t object_type;
	uint8_t init_room;
	uint8_t room_location;
	uint8_t init_flags;
	uint8_t colliding_icon_num;
	uint8_t icon_num;
	uint8_t object_id;
	uint8_t skill;
	uint8_t mirror_x;
	uint8_t flags; // 1:xflip 4:active
	uint8_t collision_data_len;
	uint16_t text_num;
};

struct LivePGE {
	uint16_t obj_type;
	int16_t pos_x;
	int16_t pos_y;
	uint8_t anim_seq;
	uint8_t room_location;
	int16_t life;
	int16_t counter_value;
	uint8_t collision_slot;
	uint8_t next_inventory_PGE;
	uint8_t current_inventory_PGE;
	uint8_t ref_inventory_PGE;
	uint16_t anim_number;
	uint8_t flags;
	uint8_t index;
	uint16_t first_obj_number;
	LivePGE *next_PGE_in_room;
	const InitPGE *init_PGE;
};

struct MessagePGE {
	MessagePGE *next_entry;
	uint16_t src_pge;
	uint16_t msg_num;
};

struct Object {
	uint16_t type;
	int8_t dx;
	int8_t dy;
	uint16_t init_obj_type;
	uint8_t opcode2;
	uint8_t opcode1;
	uint8_t flags;
	uint8_t opcode3;
	uint16_t init_obj_number;
	int16_t opcode_arg1;
	int16_t opcode_arg2;
	int16_t opcode_arg3;
};

struct ObjectNode {
	uint16_t num_objects;
	Object *objects;
};

struct ObjectOpcodeArgs {
	LivePGE *pge; // arg0
	int16_t a; // arg2
	int16_t b; // arg4
};

struct AnimBufferState {
	int16_t x, y;
	uint8_t w, h;
	const uint8_t *dataPtr;
	LivePGE *pge;
};

struct AnimBuffers {
	AnimBufferState *_states[4];
	uint8_t _curPos[4];

	void addState(uint8_t stateNum, int16_t x, int16_t y, const uint8_t *dataPtr, LivePGE *pge, uint8_t w = 0, uint8_t h = 0);
};

struct CollisionSlot {
	int16_t ct_pos;
	CollisionSlot *prev_slot;
	LivePGE *live_pge;
	uint16_t index;
};

struct BankSlot {
	uint16_t entryNum;
	uint8_t *ptr;
};

struct CollisionSlot2 {
	CollisionSlot2 *next_slot;
	int8_t *collision_grid_ptr;
	uint8_t data_size;
	uint8_t data_buf[0x10]; // <= InitPGE.collision_data_len
};

struct InventoryItem {
	uint8_t icon_num;
	const InitPGE *init_pge;
	LivePGE *live_pge;
};

struct SoundFx {
	uint32_t offset;
	uint16_t len;
	uint16_t freq;
	uint8_t *data;
	int8_t peak;
};

struct ResourceArchive {
	virtual ~ResourceArchive() {};
	virtual bool hasEntry(const char *name) const = 0;
	virtual uint8_t *loadEntry(const char *name, uint32_t *size = 0) = 0;
};

extern const Features *g_features;
extern Options g_options;
extern const char *g_caption;

#endif // INTERN_H__
