// Where to go next. The game keeps an event flag for every scene of the story (one bit each from 077E on);
// guide_data.h lists the scenes in order and where each one happens. From there it is a search through the
// doors: the game's own table of them (in the player's ROM) says where every door leads, guide_data.h which
// doors of a floor can be reached from each other. On the floor the player is on, the walls in memory decide.
#include "guide_data.h"

#define FLAG(f)  (M8(0x77E + ((f) >> 3)) >> ((f) & 7) & 1)
#define NRIDE    ((int)(sizeof ride / sizeof ride[0]))
#define NSTEP    ((int)(sizeof step / sizeof step[0]))
#define ALLDOOR  (NDOOR + NRIDE)
#define NOWAY    400                                // for a way that is still shut: a switch, a bridge, a locked door
#define NOLAND   12000                              // other land, no way over the sea yet
#define SURE     7000                               // more than this: there is no way on foot, so no mark
#define FAR_OFF  30000

static struct { u8 map, x, y, x2, y2, to, tx, ty, part, tpart; } door[ALLDOOR];
static u16 first_door[243], door_cost[ALLDOOR];
static short door_next[ALLDOOR];                    // the door to take after this one, -1 = then the goal is there
static int goal_step = -1, goal_rides;              // what door_cost was made for
static int doors_read;

static void read_doors(void) {
    int n = 0;
    for (int m = 0; m < 242; m++) {
        u32 t = rom_off(0xCFFCBC) + (u32)m * 3, p = rom_off(g_rom[t] | (u32)g_rom[t + 1] << 8 | (u32)g_rom[t + 2] << 16);
        u32 q = p + (g_rom[p + 6] | (u32)g_rom[p + 7] << 8);
        first_door[m] = (u16)n;
        for (int k = 0; k < 200 && n < NDOOR && g_rom[q] != 0xFF; k++, q += 9, n++) {
            door[n].map = (u8)m; door[n].x = g_rom[q + 1]; door[n].y = g_rom[q + 2]; door[n].x2 = g_rom[q + 3]; door[n].y2 = g_rom[q + 4];
            door[n].to = g_rom[q + 8] == 0xFF ? (u8)m : g_rom[q + 8]; door[n].tx = g_rom[q + 6]; door[n].ty = g_rom[q + 7];
            if (m == 11 && door[n].y == 11) door[n].x = door[n].x ? 8 : 4, door[n].x2 = (u8)(door[n].x + 1), door[n].y = 12, door[n].y2 = 13;    // two shut doors, kept beside their place until they open
            door[n].part = door_part[n]; door[n].tpart = door_to[n];
            if (m == 0 && door[n].to == 56) door[n].tx = 38, door[n].ty = 4, door[n].tpart = 5;      // who comes from the west gets in at the back; the other side is a ride
        }
    }
    first_door[242] = (u16)n;
    for (int i = 0; i < NRIDE; i++) {
        const u8 *r = ride[i]; int k = NDOOR + i;
        door[k].map = r[0]; door[k].x = r[1]; door[k].y = r[2]; door[k].x2 = (u8)(r[1] + 1); door[k].y2 = (u8)(r[2] + 1); door[k].to = r[3]; door[k].tx = r[4]; door[k].ty = r[5];
        door[k].part = r[7]; door[k].tpart = r[8];
    }
    doors_read = 1;
}
// Things that belong to the story are not in the bag: each has a bit from 091E on, in the order of a list in the ROM.
static int key_item(int i) { const u8 *q = g_rom + 0xBFDA0 + i * 2; return q[0] | q[1] << 8; }
static int bag_has(int item) {
    for (int i = 0; i < 64 && key_item(i) != 0xFFFF; i++) if (key_item(i) == item) return M8(0x91E + i / 8) >> (i & 7) & 1;
    for (int i = 0; i < 96; i++) if (M16(0xA8D + i * 2) && (int)(M16(0xA8D + i * 2) & 511) == item) return 1; return 0; }
static int step_done(int i) { int f = step[i].flag; return f >= 4096 ? bag_has(f - 4096) : FLAG(f); }
static int now_step(void) {                         // the first scene after the last one that was seen
    int i = NSTEP;
    while (i > 0 && !(step[i - 1].solid && step_done(i - 1))) i--;
    while (i < NSTEP && step_done(i)) i++;
    return i;
}
static int away(int m, int x, int y, int u, int v) {
    int dx = x > u ? x - u : u - x, dy = y > v ? y - v : v - y;
    if (m < 2) { if (dx > 128) dx = 256 - dx; if (dy > 128) dy = 256 - dy; }
    return dx + dy;
}
// From one point of a map to another, by their parts. On the world a part has bit 80 if it has a shore on the sea,
// 40 if on a lake (the ship can dive into those later).
static int shut(int m) {                            // between the ledges on the outside of the towers there is no way at all
    return m == 55 || m == 75 || m == 108 || m == 147 || m == 183 ? FAR_OFF / 4 : NOWAY;
}
static int walk(int mode, int m, int x, int y, int p, int u, int v, int q) {
    int d = away(m, x, y, u, v);
    if (p == q || m == 1) return d;
    if (m == 0 && (mode == AIR || (mode == SHIP && p & q & 128) || (mode == SUB && p & 192 && q & 192))) return d + 20;
    return d + (m == 0 ? NOLAND : shut(m));
}
static int cost_mode;                                // how the player travels in the scene the costs are for
static int door_open(int i) {
    if (cost_mode < SUB && (door[i].map == 1 || door[i].to == 1)) return 0;          // the ship cannot dive yet
    if (i >= NDOOR && ride[i - NDOOR][6] == 0x99 && FLAG(0x43)) return 0;    // the boat is gone once the own ship is ordered: only the Warp spell helps
    return i < NDOOR ? (door[i].x != 0xFF && door[i].part != 254) || door[i].map < 2 : !ride[i - NDOOR][6] || FLAG(ride[i - NDOOR][6]);
}
static int link_cost(int mode, int m, int x, int y, int p, int j) {     // from a point to the door j
    if (door[j].map == m) return walk(mode, m, x, y, p, door[j].x, door[j].y, door[j].part);
    if (mode >= SUB && (m ^ door[j].map) == 1 && m < 2) return away(0, x, y, door[j].x, door[j].y) + ((m ? door[j].part : p) & 192 ? 30 : NOLAND);    // diving, coming up
    return FAR_OFF;
}
static int goal_cost(int s, int m, int x, int y, int p) {
    return step[s].map == m ? walk(step[s].mode, m, x, y, p, step[s].x, step[s].y, step[s].part) : FAR_OFF;
}
static void find_costs(int s) {                     // how far it is to the goal behind every door
    static u8 fixed[ALLDOOR];
    static short edge_list[ALLDOOR], by_map[256], next_to[ALLDOOR]; int n = 0;       // the doors to look at next; the doors that lead to a map
    int mode = cost_mode = step[s].mode;
    memset(door_next, 0xFF, sizeof door_next); memset(by_map, 0xFF, sizeof by_map);
    for (int i = 0; i < ALLDOOR; i++) {
        fixed[i] = !door_open(i); door_cost[i] = fixed[i] ? FAR_OFF : (u16)goal_cost(s, door[i].to, door[i].tx, door[i].ty, door[i].tpart);
        next_to[i] = by_map[door[i].to]; by_map[door[i].to] = (short)i;
        if (door_cost[i] < FAR_OFF) edge_list[n++] = (short)i;
    }
    while (n) {
        int k = 0; for (int i = 1; i < n; i++) if (door_cost[edge_list[i]] < door_cost[edge_list[k]]) k = i;
        int b = edge_list[k]; edge_list[k] = edge_list[--n]; fixed[b] = 1;
        for (int two = 0; two < (door[b].map < 2 ? 2 : 1); two++) for (int i = by_map[door[b].map ^ two]; i >= 0; i = next_to[i]) if (!fixed[i]) {
            int c = link_cost(mode, door[i].to, door[i].tx, door[i].ty, door[i].tpart, b) + 3 + door_cost[b];
            if (c < door_cost[i]) { if (door_cost[i] >= FAR_OFF) edge_list[n++] = (short)i; door_cost[i] = (u16)c; door_next[i] = (short)b; }
        }
    }
}

// ---- the floor the player is on: steps to every cell, round the walls
static u16 steps[MAXCELL];
#define SOLID 0x8A
static void flood(const u8 *c0, int w, int h, int px, int py) {
    static u16 q[MAXCELL]; int a = 0, b = 0;
    memset(steps, 0xFF, sizeof steps);
    if (px < 0 || py < 0 || px >= w || py >= h) return;
    steps[py * w + px] = 0; q[b++] = (u16)(py * w + px);
    while (a < b) {
        int i = q[a++], x = i % w, y = i / w; u16 n = (u16)(steps[i] + 1);
#define STEP(j, e, bit) if (!((e) & (bit)) && !(c0[j] & SOLID) && steps[j] == 0xFFFF) { steps[j] = n; q[b++] = (u16)(j); }
        if (y > 0) STEP(i - w, c0[i], 0x10)
        if (x > 0) STEP(i - 1, c0[i], 0x20)
        if (y + 1 < h) STEP(i + w, c0[i + w], 0x10)
        if (x + 1 < w) STEP(i + 1, c0[i + 1], 0x20)
    }
}
// ---- the room the player is in: every cell with something on it that hangs together with the player's cell. Most maps hold many
// rooms side by side in the dark; the others would only be in the way.
static u8 room[MAXCELL];
static struct { int x0, y0, x1, y1; } box;
static u16 room_q[MAXCELL];
// Everything there is to see that hangs together with the cells already in the queue.
static void spread(int w, int h, int b) {
    for (int a = 0; a < b; ) {
        int i = room_q[a++], x = i % w, y = i / w;
        for (int v = y - 1; v <= y + 1; v++) for (int u = x - 1; u <= x + 1; u++) {
            int j = v * w + u;
            if (u < 0 || v < 0 || u >= w || v >= h || room[j] || !(lit[cells[0][j]] | lit[cells[1][j]])) continue;
            room[j] = 1; room_q[b++] = (u16)j;
        }
    }
}
static void room_box(int w, int h, int px, int py) {
    box.x0 = box.x1 = px; box.y0 = box.y1 = py;
    for (int y = 0, i = 0; y < h; y++) for (int x = 0; x < w; x++, i++) if (room[i]) {
        if (x < box.x0) box.x0 = x;
        if (x > box.x1) box.x1 = x;
        if (y < box.y0) box.y0 = y;
        if (y > box.y1) box.y1 = y;
    }
}
static void find_room(int m, int w, int h, int px, int py) {
    u16 *q = room_q; int b = 0, n = w * h;
    memset(room, 0, sizeof room);
    for (int i = 0; i < n; i++) if (steps[i] < 12) room[i] = 1, q[b++] = (u16)i;      // the floor round the player, also where it is dark
    if (!b && px < w && py < h) q[b++] = (u16)(py * w + px), room[py * w + px] = 1;
    spread(w, h, b);
    // Spare pieces (an open door, a pressed switch) lie beside the rooms: drop what is small, hardly touches the rest and has no door.
    b = 0;
    for (int i = 0; i < n; i++) if (room[i] && steps[i] != 0xFFFF) room[i] = 2, q[b++] = (u16)i;
    for (int a = 0, end = b, d = 0; d < 4; d++, end = b) for (; a < end; a++) {
        int x = q[a] % w, y = q[a] / w;
        for (int v = y - 1; v <= y + 1; v++) for (int u = x - 1; u <= x + 1; u++) if (u >= 0 && v >= 0 && u < w && v < h && room[v * w + u] == 1) room[v * w + u] = 2, q[b++] = (u16)(v * w + u);
    }
    for (int i = 0; i < ALLDOOR; i++) {              // where a door leads to or from is a room
        if (door[i].map == m && door[i].x < w && door[i].y < h && room[door[i].y * w + door[i].x] == 1) room[door[i].y * w + door[i].x] = 3;
        if (door[i].to == m && door[i].tx < w && door[i].ty < h && room[door[i].ty * w + door[i].tx] == 1) room[door[i].ty * w + door[i].tx] = 3;
    }
    for (int i = 0; i < n; i++) if (room[i] & 1) {
        int a = 0, real = room[i] == 3, touch = 0; b = 0; room[i] = 4; q[b++] = (u16)i;
        while (a < b) {
            int x = q[a] % w, y = q[a] / w; a++;
            int near = 0;
            for (int v = y - 1; v <= y + 1; v++) for (int u = x - 1; u <= x + 1; u++) if (u >= 0 && v >= 0 && u < w && v < h) {
                u8 *r = &room[v * w + u];
                if (*r == 2) near = 1; else if (*r & 1) real |= *r == 3, *r = 4, q[b++] = (u16)(v * w + u);
            }
            touch += near;
        }
        if (!real && touch < 6 && b < 130) for (a = 0; a < b; a++) room[q[a]] = 0;
    }
    room_box(w, h, px, py);
}
// The goal is in another room of this floor, behind a shut door: show that room too.
static void goal_room(int w, int h, int x, int y) {
    int b = 0;
    for (int v = y - 1; v <= y + 1; v++) for (int u = x - 1; u <= x + 1; u++) {
        int j = v * w + u;
        if (u < 0 || v < 0 || u >= w || v >= h) continue;
        if (room[j]) return;
        if (lit[cells[0][j]] | lit[cells[1][j]]) room_q[b++] = (u16)j;
    }
    for (int i = 0; i < b; i++) room[room_q[i]] = 1;
    spread(w, h, b); room_box(w, h, x, y);
}
static int near_steps(int w, int h, int x, int y) { // a shut door or a person's cell cannot be entered: look round it
    static const signed char d[9][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, -1 }, { 1, 0 }, { -1, 0 }, { 0, -2 }, { 2, 0 }, { -2, 0 } };
    for (int k = 0; k < 9; k++) { int u = x + d[k][0], v = y + d[k][1]; if (u >= 0 && v >= 0 && u < w && v < h && steps[v * w + u] != 0xFFFF) return steps[v * w + u] + k; }
    return -1;
}

static int door_steps(int w, int h, int i, int *u, int *v) {   // to the nearest cell of a wide way out
    int b = -1;
    for (int y = door[i].y; y == door[i].y || y < door[i].y2; y++) for (int x = door[i].x; x == door[i].x || x < door[i].x2; x++) {
        int n = near_steps(w, h, x, y);
        if (n >= 0 && (b < 0 || n < b)) b = n, *u = x, *v = y;
    }
    return b;
}

// Does the way behind door i come back to this part of this floor? Then it is no way at all.
static int comes_back(int s, int i, int m, int part) {
    for (int n = 0; n < 60 && i >= 0; n++) {
        int k = door_next[i];
        if (k < 0) return step[s].map == m && step[s].part == part;
        if (door[k].map == m && door[k].part == part) return 1;
        i = k;
    }
    return 0;
}
static int other_part = -1;                         // the player stands between two lands of the world: the other one
static struct { int step, here, door, x, y, sure; } way;  // here: the goal is on this map; else the door to take, -1 = none known
// part < 0: use the walls (steps[] is filled); else the number of the player's part
static void find_way(int m, int x, int y, int w, int h, int part) {
    int s = way.step, best = FAR_OFF;
    way.here = 0; way.door = -1; way.sure = 0;
    if (s >= NSTEP) return;
    int mode = step[s].mode, mine = -1, near = 0;
    // The part the player is in, by the nearest door that can be reached. What is shut off now but belongs to the same
    // part is only behind a trick of this room, so don't send the player back out for it.
    if (part < 0) for (int i = 0; i < ALLDOOR; i++) {
        int n = -1, p = 0;
        if (door[i].map == m && door_open(i)) { n = near_steps(w, h, door[i].x, door[i].y); p = door[i].part; if (n >= 0 && (mine < 0 || n < near)) mine = p, near = n; }
        if (door[i].to == m && door[i].tx < w && door[i].ty < h && door[i].tpart < 254) { n = near_steps(w, h, door[i].tx, door[i].ty); p = door[i].tpart; if (n >= 0 && (mine < 0 || n < near)) mine = p, near = n; }
    }
    // Shut in: the nearest way out that belongs to the same room by its looks is behind that shut door.
    if (part < 0 && mine < 0 && m > 1) for (int i = 0; i < ALLDOOR; i++) if (door[i].map == m && door[i].x < w && door[i].y < h && door_open(i)) {
        int j = door[i].y * w + door[i].x, n = away(m, x, y, door[i].x, door[i].y);
        if ((room[j] || (j >= w && room[j - w])) && (mine < 0 || n < near)) mine = door[i].part, near = n;
    }
#define SHUT(p) ((p) == mine ? 60 : shut(m))
    if (step[s].map == m) {
        int n = part < 0 ? near_steps(w, h, step[s].x, step[s].y) : -1;
        best = part >= 0 ? goal_cost(s, m, x, y, part) : n >= 0 ? n : SHUT(step[s].part) + away(m, x, y, step[s].x, step[s].y);
        way.here = 1; way.x = step[s].x; way.y = step[s].y;
    }
    for (int i = 0; i < ALLDOOR; i++) if ((door[i].map == m || (m < 2 && door[i].map < 2)) && door_open(i) && door_cost[i] < FAR_OFF) {
        int c, n, u = door[i].x, v = door[i].y;
        if (part < 0 && mine >= 0 && door[i].part == mine && comes_back(s, i, m, mine)) continue;
        if (part >= 0 || m < 2) { c = link_cost(mode, m, x, y, part, i); if (m == 0 && other_part >= 0 && (n = link_cost(mode, m, x, y, other_part, i)) < c) c = n; }
        else { n = door_steps(w, h, i, &u, &v); c = n >= 0 ? n : SHUT(door[i].part) + away(m, x, y, u, v); }
        c += door_cost[i] + 3;
        if (c < best) { best = c; way.here = 0; way.door = i; way.x = u; way.y = v; }
    }
    way.sure = best < SURE;
}
static int guide_step(void) {                       // which scene is next; the costs are made again when that changes
    if (!doors_read) read_doors();
    int s = FLAG(0xC4) ? NSTEP : now_step(), r = 0;  // C4: the game that is only the Ancient Cave
    for (int i = 0; i < NRIDE; i++) if (ride[i][6]) r = r * 2 + FLAG(ride[i][6]);
    if (s != goal_step || r != goal_rides) { goal_step = s; goal_rides = r; if (s < NSTEP) find_costs(s); }
    way.step = s;
    return s < NSTEP;
}
