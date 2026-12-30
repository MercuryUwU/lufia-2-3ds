// Lufia II's information panel for the bottom screen: a live map of the town, dungeon or world with the
// player on it and the way to the next scene of the story (guide.h), the party with faces, HP, MP and IP,
// the enemies' HP during a battle, and the item bag. The look is runtime/rpg.h, shared with the other
// role-playing games. Everything is read from the running game's memory and ROM; nothing is written to it.
//
// Where the game keeps things (work RAM offsets; 1xxxx is bank 7F):
//   05AC map number (0, 1 = world)      06BA/06E2 player's cell      11E8/11EA player on the world, pixels
//   0A7B four party slots, a character number or FF     0A8A gold, 24 bits     0B4C-0B50 play time
//   0A8D 96 bag slots: item number (9 bits) and how many (7 bits)
//   0BAD characters, BE bytes each: name, +0E level, +11 HP, +13 MP, +25 max HP, +27 max MP, +BC IP (0-255)
//   1345 six enemy numbers or FF        161B enemies, laid out like the characters   0068 see in_battle
//   4000 walls, a byte for every cell (see wall[])
//   1D008/1D00A the two layers, 1D010 width, 1D018 height, 1D03C the 2x2 tile blocks (offsets in 7F)
//   14040 world map, 128 x 128 blocks of 2 x 2 cells; the pointers at 00DF-00EB lead to its tiles
#include <stdio.h>
#include "snes.h"
#include "panel.h"
#include "rpg.h"

#define R8(a)  S.ram[(a) & 0x1FFFF]
#define R16(a) ((u32)(R8(a) | R8((a) + 1) << 8))
// panel_draw runs on another core, on a copy of the RAM
#define M8(a)  pram[(a) & 0x1FFFF]
#define M16(a) ((u32)(M8(a) | M8((a) + 1) << 8))
#define RGB(r, g, b) ((u16)((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3))
#define MAXCELL 16384
#define NBLOCK 1024

enum { NONE, FIELD, WORLD };
static int kind, map_id = -1, mw, mh, nblock, next_block, passes;
static u16 cells[2][MAXCELL];                       // the map as it was when it was last on screen: the block numbers
static u8 wall[MAXCELL];                            // and what stops a walker in every cell: 10 wall on the upper edge, 20 on the left one,
                                                    // 80 water, 2 shut bridge, 8 thing in the way (1 somebody, 4 and 40 nothing)
// each block drawn at 16x16, 8x8, 4x4, 2x2 and 1x1 pixels; 0 = see-through
static u16 mip[NBLOCK][256 + 64 + 16 + 4 + 1];
static const u16 mip_at[17] = { [1] = 340, [2] = 336, [4] = 320, [8] = 256, [16] = 0 };
static u8 lit[NBLOCK];                              // there is something to see on this block
static int zoom;                                    // taps on the map: 0 = the best size, then smaller ones
static volatile int old_map;                        // the next map is still being loaded: what is here belongs to the last one
static int bag_page;
static volatile int at_x, at_y;                     // the player's cell when the map was last on screen
static volatile int battle;                         // set by panel_tick: a battle is on screen

static inline u32 rom_off(u32 a) { return ((a >> 16 & 0x7F) << 15 | (a & 0x7FFF)) % (g_rom_size - 1); }
static inline u32 rom16(u32 a) { u32 o = rom_off(a); return g_rom[o] | (u32)g_rom[o + 1] << 8; }
static inline u16 col565(u32 c) { u32 g = c >> 5 & 31; return (u16)((c & 31) << 11 | g << 6 | (g >> 4) << 5 | (c >> 10 & 31)); }

// average of up to four RGB565 pixels, leaving out the see-through ones
static u16 mean4(u16 a, u16 b, u16 c, u16 d) {
    u16 v[4] = { a, b, c, d }; u32 r = 0, g = 0, bl = 0, n = 0;
    for (int i = 0; i < 4; i++) if (v[i]) { r += v[i] >> 11; g += v[i] >> 5 & 63; bl += v[i] & 31; n++; }
    if (n < 2) return 0;
    u16 o = n == 4 ? (u16)((r >> 2) << 11 | (g >> 2) << 5 | bl >> 2) : n == 2 ? (u16)((r >> 1) << 11 | (g >> 1) << 5 | bl >> 1) : (u16)((r / 3) << 11 | (g / 3) << 5 | bl / 3);
    return o ? o : 0x0020;                          // black, but not see-through
}
static void make_mips(int n, const u16 *px) {       // px = 16x16
    u16 *m = mip[n]; int seen = 0;
    for (int i = 0; i < 256; i++) { u16 c = px[i]; m[i] = c; seen += (c >> 11) + (c >> 6 & 31) + (c & 31) > 9; }
    lit[n] = seen > 6; m += 256;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { const u16 *p = px + y * 32 + x * 2; m[y * 8 + x] = mean4(p[0], p[1], p[16], p[17]); }
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { const u16 *p = m + y * 16 + x * 2; m[64 + y * 4 + x] = mean4(p[0], p[1], p[8], p[9]); }
    for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) { const u16 *p = m + 64 + y * 8 + x * 2; m[80 + y * 2 + x] = mean4(p[0], p[1], p[4], p[5]); }
    m[84] = mean4(m[80], m[81], m[82], m[83]);
}
static inline u16 pal(u32 i) { u16 c = col565(P.cgram[i & 255]); return c ? c : 0x0020; }
static void field_block(int n) {
    u16 px[256]; u32 def = 0x10000 + R16(0x1D03C) + (u32)n * 8;
    for (int q = 0; q < 4; q++) {
        u32 t = R16(def + (u32)q * 2), base = P.bgLayer[1].tileAdr + (t & 0x3FF) * 16, pl = (t >> 10 & 7) << 4;
        u16 *o = px + (q >> 1) * 8 + (q & 1) * 128;
        for (int y = 0; y < 8; y++, o += 16) {
            u32 yy = t & 0x8000 ? 7 - y : y, a = P.vram[(base + yy) & 0x7FFF], b = P.vram[(base + 8 + yy) & 0x7FFF];
            for (int x = 0; x < 8; x++) {
                int s = t & 0x4000 ? x : 7 - x;
                u32 c = (a >> s & 1) | (a >> (8 + s) & 1) << 1 | (b >> s & 1) << 2 | (b >> (8 + s) & 1) << 3;
                o[x] = c ? pal(pl + c) : 0;
            }
        }
    }
    make_mips(n, px);
}
static u32 long_ptr(u32 a) { return R16(a) | (u32)R8(a + 2) << 16; }
static void world_block(int n) {
    u16 px[256]; u32 d = long_ptr(0xE7) + (u32)n * 5; const u8 *v = (const u8 *)P.vram;
    for (int q = 0; q < 4; q++) {
        u32 t = g_rom[rom_off(d + (u32)q)];
        u16 *o = px + (q & 1) * 8 + (q >> 1) * 128;
        for (int y = 0; y < 8; y++, o += 16) for (int x = 0; x < 8; x++) o[x] = pal(v[t << 7 | (u32)y << 4 | (u32)x << 1 | 1]);
    }
    make_mips(n, px);
}
// The menus and battles put other pictures into video memory. The map can be read only while the
// tiles round the player are the ones the map says.
static int field_loaded(void) {
    if (P.mode != 1 || P.bgLayer[1].tilemapAdr != 0x400 || P.bgLayer[1].tileAdr != 0x4000) return 0;
    int w = (int)R16(0x1D010), h = (int)R16(0x1D018), px = R8(0x6BA), py = R8(0x6E2), ok = 0, n = 0;
    u32 def = 0x10000 + R16(0x1D03C);
    if (w < 1 || h < 1 || w > 255 || h > 255 || w * h > MAXCELL) return 0;
    for (int y = py - 2; y <= py + 2; y += 2) for (int x = px - 2; x <= px + 2; x += 2) {
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        int same = 0;                               // on either layer; some places have a moving background instead of the lower one
        for (u32 l = 0; l < 2; l++) {
            u32 d = def + (R16(0x10000 + R16(0x1D008 + l * 2) + (u32)(y * w + x) * 2) & 0x3FF) * 8;
            same |= (R16(d) & 0xDFFF) && !((P.vram[(l ? 0 : 0x400) + (y * 2 & 31) * 32 + (x * 2 & 31)] ^ R16(d)) & 0xDFFF);     // the game changes the priority bit of some
        }
        n++; ok += same;
    }
    return n && ok * 2 >= n;
}
// The game jumps through 0068 at every picture: 839FA9 on foot, 86CEF6 on the world, 82939C in a menu, 858DC5 in a battle.
static int in_battle(void) {
    if (R16(0x68) != 0x8DC5 || R8(0x6A) != 0x85 || R8(0x15FE) > 6) return 0;
    for (u32 i = 0; i < 6; i++) if (R8(0x161B + i * 0xBE) >= 0x20) return 1;     // the first ones may be beaten already
    return 0;
}

void panel_tick(void) {
    int id = R8(0x5AC), k = NONE, w = 0, h = 0;
    battle = in_battle();
    // The game changes the map number while the old place is still on the screen, and fades out: only what comes after the dark is new.
    static int new_id = -1, wait;
    if (id != new_id) new_id = id, wait = map_id < 0 ? 0 : 90;
    int dark = P.forcedBlank || !P.brightness;
    if (dark) wait = 0;
    if (wait) wait--;
    if (wait && id != map_id) k = NONE;
    else if (id < 2) { if (P.mode == 7 && !dark && (R8(0xE1) & 0x80) && (R8(0xE9) & 0x80)) k = WORLD, w = h = 256; }
    else if (!battle && !dark && field_loaded()) k = FIELD, w = (int)R16(0x1D010), h = (int)R16(0x1D018);
    old_map = id != map_id;
    if (k == NONE) return;                          // a menu or a fade: keep the map that was there
    if (k == WORLD) { at_x = (int)(R16(0x11E8) >> 4 & 255); at_y = (int)(R16(0x11EA) >> 4 & 255); }   // menus use these for something else
    else { at_x = R8(0x6BA); at_y = R8(0x6E2); }
    if (id != map_id || k != kind || w != mw || h != mh) {
        if (k == WORLD) nblock = NBLOCK;
        next_block = passes = 0; map_id = id; old_map = 0; kind = k; mw = w; mh = h;
        memset(mip, 0, sizeof mip);
    }
    if (k == FIELD && !next_block) {                // start of a round: doors, chests and blocks may have changed
        nblock = 0;
        for (int l = 0; l < 2; l++) {
            u32 lay = 0x10000 + R16(0x1D008 + (u32)l * 2);
            for (int i = 0; i < w * h; i++) { int c = (int)R16(lay + (u32)i * 2) & 0x3FF; cells[l][i] = (u16)c; if (c >= nblock) nblock = c + 1; }
        }
        memcpy(wall, &S.ram[0x4000], (size_t)(w * h));
    }
    for (int i = passes ? 12 : 96; i > 0 && next_block < nblock; i--, next_block++) if (k == FIELD) field_block(next_block); else world_block(next_block);
    if (next_block >= nblock) { next_block = 0; if (!passes) panel_again = 1; if (passes < 1000) passes++; }
}

// START skips dialogue (the base calls this before every emulated frame).
// 099B: bit 7 = an event runs, bit 0 = it writes text, bits 1 and 3 = a full or the last text box waits for the
// button; 099C: bit 2 = a choice is being written, bit 1 = it is open.
// 0 = no dialogue, 1 = text being written or a scene going on, 2 = waiting for A, -1 = never skip here
int game_talk(void) {
    int ev = R8(0x99B);
    if (!(ev & 0x80)) return 0;
    if (battle || R8(0x99C) & 6) return -1;
    if (ev & 0x0A) return 2;
    if (ev & 1) return 1;
    // events also open shops, the save screen and name entry: no map there, and START is theirs
    return P.mode == 7 || field_loaded();
}

void game_where(char *out, int size) { if (battle) snprintf(out, (size_t)size, "battle"); else snprintf(out, (size_t)size, "map %d", R8(0x5AC)); }

// ------------------------------------------------------------------ drawing
static u32 m_long(u32 a) { return M16(a) | (u32)M8(a + 2) << 16; }
static int world_cell(u32 x, u32 y) {               // 256 x 256 cells, wraps round
    x &= 255; y &= 255;
    u32 i = (M16(0x14040 + (y >> 1) * 256 + (x >> 1) * 2) * 8 + (x & 1) * 2 + (y & 1) * 4) & 0xFFFF;
    return (int)rom16((i & 0x8000 ? m_long(0xE3) : m_long(0xDF)) + i) & (NBLOCK - 1);
}
static void ram_name(char *o, u32 a, int n) {
    int i = 0;
    for (; i < n; i++) { u8 c = M8(a + (u32)i); if (c < 32 || c > 126) break; o[i] = (char)c; }
    while (i && o[i - 1] == ' ') i--;
    o[i] = 0;
}
// Area names: one after another in the ROM. 0A = repeat an earlier piece (4 bits length - 2, 12 bits place).
static u32 area_piece(u32 p, char *o, int *n, int max, int depth) {
    while (*n < max && g_rom[p]) {
        if (g_rom[p] == 10) {
            u32 v = g_rom[p + 1] | (u32)g_rom[p + 2] << 8, q = (p & ~0xFFFu) | (v & 0xFFF);
            if (q >= p) q -= 0x1000;
            int lim = *n + (int)(v >> 12) + 2;
            if (depth < 12) area_piece(q, o, n, lim < max ? lim : max, depth + 1);
            p += 3;
        } else { char c = (char)g_rom[p++]; o[(*n)++] = c == '`' ? '\'' : c; }
    }
    return p + 1;
}
#define AREA_NAMES 0x38810
static void area_name(int id, char *o) {
    u32 p = AREA_NAMES; int n = 0;
    if (id == 1) { strcpy(o, "Under the sea"); return; }
    if (id >= 97 && id <= 103) id = 96;             // stored cut short
    if (id == 207 || id == 236) id--;               // no name; the floor before belongs to them
    for (int i = 0; i < 242; i++) {
        n = 0; p = area_piece(p, o, &n, 38, 0); o[n] = 0;
        if (i >= id && n) {                         // outside walls have no name: take the next one, without its floor
            if (i > id && n > 3 && o[n - 1] == 'F') { while (n && o[n - 1] != ' ') n--; if (n) o[n - 1] = 0; }
            if (n > 4 && !strcmp(o + n - 4, "Towe")) strcpy(o + n, "r");     // two of the towers
            return;
        }
    }
    o[0] = 0;
}

#include "guide.h"

// ---- the player's part of the world: which land it is, by the terrain of the cells round the player
static u8 land[8192];                               // one bit for every cell that can be walked to
static int land_part = -1;
#define LAND(x, y) (land[((y) & 255) << 5 | ((x) & 255) >> 3] >> ((x) & 7) & 1)
static int terrain(int x, int y) { return g_rom[rom_off(m_long(0xE7) + (u32)world_cell((u32)x, (u32)y) * 5 + 4)]; }  // 0 plain, 16 desert, 32 wood, 48 water, 64 mountains
static int world_part(int px, int py) {
    static u16 q[65536]; int a = 0, b = 0, shore = 0;
    // in the mouth of a cave or on the gate of a town: that can have land on two sides
    int here = -1; other_part = -1;
    for (int i = 0; i < ALLDOOR; i++) if (door[i].map == 0 && door[i].x != 0xFF && px >= door[i].x && px < door[i].x2 && py >= door[i].y && py < door[i].y2) { if (here < 0) here = door[i].part; else if (door[i].part != here) other_part = door[i].part; }
    if (here >= 0) return here;
    if (terrain(px, py) >= 48) return 192 | 63;     // on the ship, or in the air
    if (land_part >= 0 && LAND(px, py)) return land_part;
    memset(land, 0, sizeof land);
    for (int i = first_door[0]; i < first_door[1]; i++)     // places are entered, not walked through
        for (int y = door[i].y; y < door[i].y2; y++) for (int x = door[i].x; x < door[i].x2; x++) land[y << 5 | x >> 3] |= (u8)(1 << (x & 7));
    land[py << 5 | px >> 3] |= (u8)(1 << (px & 7)); q[b++] = (u16)(py << 8 | px);
    while (a < b) {
        static const signed char d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int x = q[a] & 255, y = q[a++] >> 8;
        for (int k = 0; k < 4; k++) {
            int u = (x + d[k][0]) & 255, v = (y + d[k][1]) & 255;
            if (LAND(u, v)) continue;
            int t = terrain(u, v);
            if (t == 48) shore = 192;
            if (t < 48) { land[v << 5 | u >> 3] |= (u8)(1 << (u & 7)); q[b++] = (u16)(v << 8 | u); }
        }
    }
    land_part = shore | 63;                         // a land without any place on it
    for (int i = first_door[0]; i < first_door[1]; i++) for (int y = door[i].y; y < door[i].y2; y++) for (int x = door[i].x; x < door[i].x2; x++) land[y << 5 | x >> 3] &= (u8)~(1 << (x & 7));
    land[py << 5 | px >> 3] |= (u8)(1 << (px & 7));
    for (u32 i = 0; i < sizeof land_cell / sizeof land_cell[0]; i++) if (LAND(land_cell[i][0], land_cell[i][1])) land_part = land_cell[i][2];
    return land_part;
}

static int edge(int p, int g, int size, int from, int to) {     // left edge of the view: the player and the goal both in it if they fit, no empty border if the place is big enough
    int most = size / 2 - 14, c = (p + g) / 2; c = c > p + most ? p + most : c < p - most ? p - most : c;
    int o = c - size / 2;
    if (to - from <= size) return (from + to - size) / 2;
    return o < from ? from : o > to - size ? to - size : o;
}
static int draw_map(int guided, char *where, int size) {    // returns 1 if there is a map
    // panel_tick may change these meanwhile on the other core, so take them once
    int K = kind, W0 = mw, H0 = mh, vw = RPG_MW, vh = guided ? RPG_MH : RPG_MH_FULL, m = map_id, px = at_x, py = at_y, mark = guided && !old_map, s, ox, oy;
    rpg_area(vh); way.door = -1; way.here = 0; way.sure = 0;
    if (K == NONE || !passes || (K == FIELD && W0 * H0 > MAXCELL)) return 0;
    int gx = px, gy = py;
    int cw = 1, ch = 1;
    if (K == FIELD) { flood(wall, W0, H0, px, py); find_room(m, W0, H0, px, py); cw = box.x1 - box.x0 + 1; ch = box.y1 - box.y0 + 1; }
    if (mark) { find_way(m, px, py, K == FIELD ? W0 : 0, K == FIELD ? H0 : 0, K == FIELD ? -1 : m ? 0 : world_part(px, py)); if (way.sure) gx = way.x, gy = way.y; if (way.sure && K == FIELD) goal_room(W0, H0, gx, gy); }
    if (K == WORLD) {
        s = 4 >> (zoom + 1) % 3;
        int dx = (gx - px) & 255, dy = (gy - py) & 255; if (dx > 128) dx -= 256; if (dy > 128) dy -= 256;      // the world goes round: the nearer way
        gx = px + dx; gy = py + dy;
        ox = edge(px * s + s / 2, gx * s + s / 2, vw, -9999, 9999); oy = edge(py * s + s / 2, gy * s + s / 2, vh, -9999, 9999);
    } else {
        int big = cw * 16 <= vw && ch * 16 <= vh ? 0 : cw * 8 <= vw + 40 && ch * 8 <= vh + 40 ? 1 : 2;
        int z = big + zoom; if (z > 3) z = z - 3; s = 16 >> z;      // after the smallest comes 8 x 8, the nearest one for big places
        ox = edge(px * s + s / 2, gx * s + s / 2, vw, box.x0 * s, (box.x1 + 1) * s); oy = edge(py * s + s / 2, gy * s + s / 2, vh, box.y0 * s, (box.y1 + 1) * s);
    }
    const int sh = s == 16 ? 4 : s == 8 ? 3 : s == 4 ? 2 : s == 2 ? 1 : 0, at = mip_at[s];
    for (int y = 0; y < vh; ) {
        int my = oy + y, cy = my >> sh, fy = my & (s - 1), nh = s - fy; if (nh > vh - y) nh = vh - y;
        for (int x = 0; x < vw; ) {
            int mx = ox + x, cx = mx >> sh, fx = mx & (s - 1), nw = s - fx; if (nw > vw - x) nw = vw - x;
            const u16 *a = 0, *b = 0;
            if (K == WORLD) a = mip[world_cell((u32)cx, (u32)cy)] + at;
            else if (cx >= 0 && cy >= 0 && cx < W0 && cy < H0 && room[cy * W0 + cx]) { int i = cy * W0 + cx; a = mip[cells[0][i] & 0x3FF] + at; b = mip[cells[1][i] & 0x3FF] + at; }
            if (a || b) for (int j = 0; j < nh; j++) for (int i = 0; i < nw; i++) {
                int k = (fy + j) * s + fx + i; u16 c = b && b[k] ? b[k] : a ? a[k] : 0;
                if (c) bpix(x + i, RPG_MY + y + j, c);
            }
            x += nw;
        }
        y += nh;
    }
#define VX(cx) ((cx) * s + s / 2 - ox)
#define VY(cy) (RPG_MY + (cy) * s + s / 2 - oy)
    rpg_you(VX(px), VY(py));
    if (way.sure) {                                 // the one red dot
        if (K == WORLD) {
            char to[48]; int d = way.door;
            if (way.here) strcpy(to, "Doom Island"); else if (door[d].map != m) strcpy(to, m ? "Come up" : "Dive"); else area_name(door[d].to, to);
            const char *dir = rpg_compass(gx - px, gy - py);
            snprintf(where, (size_t)size, "%s%s%s", to, dir[0] ? ", " : "", dir);
            if (text_w(&font_11, where) > 174) snprintf(where, (size_t)size, "%s of you", dir);
        }
        rpg_goal(VX(gx), VY(gy), 0);
    }
    return 1;
}
static void draw_enemies(void) {
    static char name[6][16]; RpgEnemy e[6]; int n = 0;
    for (int i = 0; i < 6; i++) {
        u32 a = 0x161B + (u32)i * 0xBE;
        if (M8(0x1345 + (u32)i) == 0xFF || !M16(a + 0x25)) continue;
        ram_name(name[n], a, 13);
        e[n] = (RpgEnemy){ name[n], (int)M16(a + 0x11), (int)M16(a + 0x25) }; n++;
    }
    rpg_enemies(e, n);
}
// The faces: the head of the character's picture in battle, seen from the front, twice as big. The picture is
// 4 x 4 tiles, the second of the character's row of pictures; the colours are the two sprite palettes of the battles.
static const u16 *face(int id) {
    static u16 px[7][36 * 36]; static u8 made[7];
    static const struct { u32 at; u8 pal, x, y; } f[7] = {
        { 0xEE000, 0, 9, 0 }, { 0xCDE6C, 0, 10, 1 }, { 0xF9500, 1, 8, 2 }, { 0xF0000, 0, 10, 1 }, { 0xF1800, 0, 9, 1 }, { 0xE3400, 0, 9, 0 }, { 0xE4E00, 0, 8, 1 } };
    static const u8 row[4] = { 0, 2, 1, 3 };
    if (made[id]) return px[id];
    for (int y = 0; y < 18; y++) for (int x = 0; x < 18; x++) {
        int u = f[id].x + x, v = f[id].y + y, b = 7 - (u & 7);
        const u8 *t = g_rom + f[id].at + 512 + (row[v >> 3] * 4 + (u >> 3)) * 32 + (v & 7) * 2, *p = g_rom + 0xBCCF8 + f[id].pal * 32;
        int c = (t[0] >> b & 1) | (t[1] >> b & 1) << 1 | (t[16] >> b & 1) << 2 | (t[17] >> b & 1) << 3;
        u16 o = c ? col565(p[c * 2] | (u32)p[c * 2 + 1] << 8) : RGB(52 - y, 76 - y * 2, 128 - y * 3);
        px[id][y * 72 + x * 2] = px[id][y * 72 + x * 2 + 1] = px[id][y * 72 + x * 2 + 36] = px[id][y * 72 + x * 2 + 37] = o;
    }
    made[id] = 1;
    return px[id];
}
static void draw_party(void) {
    static char name[4][8]; RpgMember m[4]; int n = 0, ip[4];
    for (int i = 0; i < 4; i++) {
        int id = M8(0xA7B + (u32)i); u32 c = 0xBAD + (u32)id * 0xBE;
        if (id > 6) continue;
        ram_name(name[n], c, 5);
        ip[n] = M8(c + 0xBC);
        m[n] = (RpgMember){ .name = name[n], .lv = M8(c + 14), .hp = (int)M16(c + 0x11), .hpmax = (int)M16(c + 0x25), .mp = (int)M16(c + 0x13), .mpmax = (int)M16(c + 0x27), .face = face(id), .fw = 36, .fh = 36 };
        n++;
    }
    rpg_party(m, n);
    for (int i = 0; i < n; i++) if (ip[i]) fill(204, RPG_MY + i * 47 + 45, ip[i] * 115 / 255, 1, RGB(255, 180, 50));    // IP: a thin line along the lower edge
}
static void draw_bag(void) {
    enum { NLIST = 96 + 64 };
    static char name[NLIST][13]; const char *list[NLIST]; int count[NLIST], n = 0;
    for (int i = 0; i < 96; i++) {
        u32 v = M16(0xA8D + (u32)i * 2), id = v & 0x1FF, c = v >> 9; int m = 0;
        if (!id || !c) continue;
        for (const u8 *q = g_rom + 0xF47E8 + id * 12; m < 12 && q[m] >= 32 && q[m] < 127; m++) name[n][m] = (char)q[m];
        name[n][m] = 0; list[n] = name[n]; count[n++] = (int)c;
    }
    for (int i = 0; i < 64 && key_item(i) != 0xFFFF; i++) {          // things that belong to the story
        int m = 0;
        if (!(M8(0x91E + i / 8) >> (i & 7) & 1)) continue;
        for (const u8 *q = g_rom + 0xF47E8 + key_item(i) * 12; m < 12 && q[m] >= 32 && q[m] < 127; m++) name[n][m] = (char)q[m];
        name[n][m] = 0; list[n] = name[n]; count[n++] = 1;
    }
    bag_page %= rpg_list(list, 0, count, n, bag_page, "Nothing in the bag");
}

const u8 panel_colors[9] = { 16, 58, 40,  120, 200, 150,  45, 155, 98 };      // ground, edges and buttons: shades of one colour
const char *const panel_tabs[] = { "Map", "Items", NULL };

void panel_draw(int tab) {
    char place[48], money[24], where[80]; int n = M8(0xA7A);
    if (n < 1 || n > 4 || M8(0xBAD) < 32) {         // title screen: no game is running yet
        text_c(&font_14, PANEL_W / 2, PANEL_H / 2, "Start or load a game", RGB(200, 206, 230));
        return;
    }
    int bat = battle, here = map_id >= 0 && kind != NONE ? map_id : M8(0x5AC);
    area_name(here, place);
    snprintf(money, sizeof money, "%lu G", (unsigned long)(M16(0xA8A) | (u32)M8(0xA8C) << 16));
    if (tab == 1) { rpg_title("Items", money); draw_bag(); return; }
    rpg_title(bat ? "Battle" : place, money);
    if (bat) draw_enemies();
    else {
        int guided = guide_step(); where[0] = 0;
        if (guided) area_name(step[way.step].map, where);
        draw_map(guided, where, sizeof where);
        for (char *sp; text_w(&font_11, where) > 176 && (sp = strchr(where, ' ')); ) memmove(where, sp + 1, strlen(sp));      // too long: without its first word
        if (guided) rpg_next(step[way.step].what, where);
    }
    draw_party();
}
int panel_tap(int tab, int x, int y) {
    (void)y;
    if (tab == 1) bag_page++;
    else if (!battle && x < RPG_MW) zoom = (zoom + 1) % 3;
    else return 0;
    return 1;
}
