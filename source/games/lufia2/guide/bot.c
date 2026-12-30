// Plays Lufia II by its own guide: goes where the guide points, talks and fights with A. The party has much HP and
// the enemies little. The puzzles are not solved: walls on the way are opened, and every place where that was needed is printed.
// Proves that the steps are in the right order and that reaching the pin makes the story go on.
//   compile this in the place of panel.c, then: <pc build> lufia2.sfc FRAMES -load STATE -bot
#include <stdlib.h>
#include "../panel.c"
static void w16(int a, int v) { S.ram[a] = (u8)v; S.ram[a + 1] = (u8)(v >> 8); }
static void keep(const char *n) { size_t m = snes_state_size(); u8 *b = malloc(m); snes_state_save(b); FILE *o = fopen(n, "wb"); if (o) { fwrite(b, 1, m, o); fclose(o); } free(b); }
static int actor(int x, int y, int w) { for (int i = w; i < 40; i++) if (S.ram[0x6BA + i] == x && S.ram[0x6E2 + i] == y) return i; return 0; }
static int is_door(int m, int x, int y) { for (int i = first_door[m]; i < first_door[m + 1]; i++) if (door[i].x != 255 && y >= door[i].y && (y == door[i].y || y < door[i].y2) && x >= door[i].x && (x == door[i].x || x < door[i].x2)) return 1; return 0; }
static u32 rnd = 1; static int dbgw = -1; static int rn(int n) { rnd = rnd * 1103515245u + 12345; return (int)(rnd >> 16 & 32767) % n; }
static u8 opened[MAXCELL]; static int wall_open; static u16 bad[MAXCELL];       // cells that a step did not lead to
#define WALLC 60
// the first move of the cheapest way; opens the wall in front if there is no other way. adj: stop beside the goal
static int go(int m, int w, int h, int px, int py, int gx, int gy, int adj, int avoid, int *left) {
    static int c[MAXCELL + 65536]; static u8 from[MAXCELL + 65536], done[MAXCELL + 65536]; static int q[600000]; int world = m < 2, n = w * h;
    static const int dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
#define CW(i) (R8(0x4000 + (i)))              // the walls the game goes by; it keeps them in the map's cells too
    for (int i = 0; i < n; i++) c[i] = 1 << 28, done[i] = 0;
    // a simple bucket queue would be faster; a circular list with small costs is enough
    static int head[256], nxt[600000]; int nq = 0; for (int i = 0; i < 256; i++) head[i] = -1;
    int s = py * w + px, g = -1; c[s] = 0; q[nq] = s; nxt[nq] = -1; head[0] = nq++;
    for (int d = 0, empty = 0; empty < 256 && g < 0; d++) {
        int e = head[d & 255]; if (e < 0) { empty++; continue; } empty = 0;
        while ((e = head[d & 255]) >= 0) {
            head[d & 255] = nxt[e]; int i = q[e]; if (done[i] || c[i] != d) continue; done[i] = 1;
            int x = i % w, y = i / w;
            if (adj ? abs(x - gx) + abs(y - gy) == 1 : x == gx && y == gy) { g = i; break; }
            for (int k = 0; k < 4; k++) {
                int u = x + dx[k], v = y + dy[k]; if (world) u &= 255, v &= 255; else if (u < 0 || v < 0 || u >= w || v >= h) continue;
                int j = v * w + u, t = 1; if (done[j]) continue;
                int at_goal = u == gx && v == gy;
                if (world) { if (terrain(u, v) >= 48 && !at_goal) continue; }
                else if (k == 0 ? CW(i) & 16 : k == 1 ? CW(j) & 32 : k == 2 ? CW(j) & 16 : CW(i) & 32) t += adj && at_goal ? 1 : WALLC;
                if (!world && CW(j) & 0x8A && !(adj && at_goal)) t += WALLC;       // a raised bridge, a block, a vase
                if (!at_goal && is_door(m, u, v) && !(way.door >= 0 && !way.here && door[way.door].map == m && u >= door[way.door].x && u < door[way.door].x2 && v >= door[way.door].y && v < door[way.door].y2)) continue;
                if (avoid && !at_goal && (world ? actor(u, v, 1) : CW(j) & 1)) t += 150;
                if (!world && !(R16(0x10000 + R16(0x1D00A) + j * 2) & 0x3FF) && R16(0x10000 + R16(0x1D00A) + j * 2) & 0x3000) t += 40;       // nothing there: outside the rooms
                if (!world) t += bad[j];
                if (m == 163 && abs(u - 50) + abs(v - 28) < 2) t += 500;      // touching Milka there starts a fight and stops her scene
                if (c[i] + t < c[j]) { c[j] = c[i] + t; from[j] = (u8)k; if (nq < 600000) { q[nq] = j; nxt[nq] = head[c[j] & 255]; head[c[j] & 255] = nq++; } }
            }
        }
    }
    if (g < 0) return -2;
    *left = c[g]; if (g == s) return -1;
    int k = 0; while (g != s) { k = from[g]; g = (g % w - dx[k] + (world ? w : 0)) % w + ((g / w - dy[k] + (world ? h : 0)) % h) * w; }
    if (!world) {                                   // open the wall
        int j = s + dx[k] + dy[k] * w, a = k == 0 ? s : k == 1 ? j : k == 2 ? j : s, bit = k & 1 ? 32 : 16;
        int o = s + dx[k] + dy[k] * w;
        if (CW(a) & bit || CW(o) & 0x8A) { wall_open = 1; S.ram[0x4000 + o] &= 0x75; static int lm = -1, lc; if (lm != m || way.step != lc) printf("    opens a wall at map %d %d,%d dir %d\n", m, px, py, k); lm = m; lc = way.step; opened[a] = 1; S.ram[0x4000 + a] &= (u8)~bit; }
    }
    return k;
}
// Diving is not played: the way in of a place at the bottom of the sea is put on the nearest entrance on land for one
// visit, and a way out to the sea bed leads to the world above it.
static u8 *rec(int i) {
    for (int m = 0, n = 0; m < 242; m++) {
        u32 t = rom_off(0xCFFCBC) + (u32)m * 3, p = rom_off(g_rom[t] | (u32)g_rom[t + 1] << 8 | (u32)g_rom[t + 2] << 16), q = p + (g_rom[p + 6] | (u32)g_rom[p + 7] << 8);
        for (int k = 0; k < 200 && n < NDOOR && g_rom[q] != 0xFF; k++, q += 9, n++) if (n == i) return (u8 *)g_rom + q;
    }
    return 0;
}
static u8 *lent, lent_was[9];
u16 panel_bot(void) {
    static int newmap, f, lk = -1, lm = -1, since, still, lx, ly, fight, chose, asked, hops, stray, sd, seen_ev; static const u16 D[4] = { PAD_UP, PAD_RIGHT, PAD_DOWN, PAD_LEFT };
    if (!f) { read_doors(); for (int i = 0; i < NDOOR; i++) if (door[i].map > 1 && door[i].to == 1) { u8 *e = rec(i); e[6] = 59; e[7] = 187; e[8] = 0; } }
    panel_tick(); if (old_map) kind = NONE; f++; since++;
    if (!S.ram[0xA7A] || S.ram[0xA7A] > 4) return 0;
    for (int i = 0; i < 7; i++) { int a = 0xBAD + i * 0xBE; if (S.ram[a] >= 32) w16(a + 0x11, 999), w16(a + 0x13, 999); }
    if (in_battle()) {
        static int over; if (++fight > 30000) { printf("  STUCK in a battle, map %d\n", R8(0x5AC)); fflush(stdout); keep("./stuck.st"); C.stopped = 1; } (void)over;
        if (fight > 300) for (int i = 0; i < 6; i++) { int a = 0x161B + i * 0xBE; if (S.ram[0x1345 + i] != 0xFF && R16(a + 0x11) > 1) w16(a + 0x11, 1); }
        return fight % 2000 > 1900 ? (f % 12 < 5 ? PAD_B : 0) : f % 12 < 5 ? PAD_A : 0;
    }
    fight = 0;
    memcpy(pram, S.ram, 0x20000);
    int on = guide_step(), m = R8(0x5AC), k = way.step;
    if (k != lk) { printf("frame %d: %d %s\n", f, k, k < NSTEP ? step[k].what : "the end"); lk = k; since = 0; asked = 0; hops = 0; char n[40]; snprintf(n, sizeof n, "./step%03d.st", k); keep(n); }
    static int pm = -1, pc; int cell = R8(0x6BA) << 8 | R8(0x6E2);
    if (m != pm && pm > 1 && !(R8(0x99B) & 0x80)) { int u = pc >> 8, v = pc & 255, ok = 0; for (int i = first_door[pm]; i < first_door[pm + 1]; i++) if (door[i].to == m) for (int a = -1; a < 2; a++) for (int b = -1; b < 2; b++) ok |= u + a >= door[i].x && u + a <= door[i].x2 && v + b >= door[i].y && v + b <= door[i].y2; if (!ok) printf("    a way from %d at %d,%d to %d that is not in the table\n", pm, u, v, m); }
    if (m > 1 && kind != NONE) pc = cell;
    pm = m;
    if (m != lm) { newmap = f; char s[48]; area_name(m, s); printf("  frame %d: %d %s (%d,%d)\n", f, m, m ? s : "World", at_x, at_y); memset(opened, 0, sizeof opened); memset(bad, 0, sizeof bad); lm = m; if (++hops > 80 && since < 14000) { printf("  GOES ROUND AND ROUND\n"); hops = 0; keep("./stuck.st"); C.stopped = 1; } since = since > 6000 ? 6000 : 0; }
    fflush(stdout);
    if (since == 15000 || !on) { printf("  %s at map %d (%d,%d) way: here %d door %d %d,%d ev %02X\n", on ? "STUCK" : "END", m, at_x, at_y, way.here, way.door, way.x, way.y, R8(0x99B)); fflush(stdout); keep("./stuck.st"); C.stopped = 1; return 0; }
    if (getenv("KIND") && f >= atoi(getenv("KIND"))) printf("  f%d id %d map %d kind %d blank %d br %d mode %d at %d,%d w %d wall %02x%02x%02x\n", f, m, map_id, kind, P.forcedBlank, P.brightness, P.mode, R8(0x6BA), R8(0x6E2), mw, R8(0x4000), R8(0x4001), R8(0x4055));
    int ev = R8(0x99B);
    if (getenv("CELL")) { static int o; int c = m << 16 | R8(0x6BA) << 8 | R8(0x6E2); if (c != o) printf(" [%d %d,%d]", m, R8(0x6BA), R8(0x6E2)); o = c; }
    if (ev & 0x80) {
        seen_ev = 30;
        if (R8(0x99C) & 2) { if (!chose) chose = 1 + (asked++ > 1 ? rn(3) : 0); int t = f % 30; if (t < 5 && chose > 1) return PAD_DOWN; if (t == 15) { chose = chose > 1 ? chose - 1 : 1; } return t > 15 && t < 20 && chose == 1 ? PAD_A : 0; }
        chose = 0;
        if (ev & 0x0A || ev & 1) return f % 10 < 4 ? PAD_A : 0;
        if (!field_loaded() && P.mode != 7) return f % 40 < 5 ? (f / 40 % 3 ? PAD_B : PAD_A) : 0;
        return f % 20 < 5 ? PAD_A : 0;
    }
    if (P.forcedBlank || P.brightness < 8) return 0;
    static int dark; if (kind == NONE) dark++; else dark = 0;
    if ((kind == NONE && (dark < 200 || m < 2)) || (seen_ev && seen_ev--)) return 0;
    if (kind == NONE) { if (dark == 200) printf("    dark at map %d %d,%d\n", m, R8(0x6BA), R8(0x6E2)); kind = FIELD; mw = (int)R16(0x1D010); mh = (int)R16(0x1D018); for (int i = 0; i < mw * mh && i < MAXCELL; i++) wall[i] = R8(0x4000 + i); }
    if (kind == FIELD) { at_x = R8(0x6BA); at_y = R8(0x6E2); }
    int x = at_x, y = at_y, w = m < 2 ? 256 : mw, h = m < 2 ? 256 : mh;
    if (x == lx && y == ly) still++; else still = 0, lx = x, ly = y;
    if (kind == FIELD) { flood(wall, w, h, x, y); find_room(m, w, h, x, y); find_way(m, x, y, w, h, -1); } else find_way(m, x, y, 0, 0, m ? 0 : world_part(x, y));
    if (dbgw < 0) dbgw = getenv("DBG") ? 1 : 0; if (dbgw && m < 2 && f % 100 == 0) { int p = world_part(x, y); printf("      world %d,%d part %d terrain %d:", x, y, p, terrain(x, y)); for (int i = first_door[0]; i < first_door[1]; i++) { int c = link_cost(step[k].mode, m, x, y, p, i) + door_cost[i]; if (c < 500) printf(" %d->%d(%d)", i, door[i].to, c); } printf(" way %d\n", way.door); }
    if (dbgw && m > 1 && (f % 100 == 0 || f == 151)) for (int i = 0; i < ALLDOOR; i++) if (door[i].map == m) { int u, v; printf("      door %d -> %d part %d steps %d cost %d next %d back %d way %d\n", i, door[i].to, door[i].part, door_steps(w, h, i, &u, &v), door_cost[i], door_next[i], comes_back(k, i, m, door[i].part), way.door); }
    // once a wall is open the floor is not the real one any more: keep to the way that was shown before
    static int held, hm, hk, hd, hh, hx, hy; static int qx, qy; if (hm != m || hk != k || held > 2500 || abs(qx - x) + abs(qy - y) > 3) held = 0, hm = m, hk = k; qx = x; qy = y;
    if (held && m > 1) way.door = hd, way.here = hh, way.x = hx, way.y = hy, held++;
    if (lent && m > 1 && f - newmap > 200) memcpy(lent, lent_was, 9), lent = 0;
    if (!way.here && way.door >= 0 && m == 0 && door[way.door].map == 1) {
        static int sub = -1; static int subk;
        if (!lent) { sub = first_door[0] + 1; u8 *a = rec(sub), *z = rec(way.door); subk = way.door; memcpy(lent_was, a, 9); lent = a; a[6] = z[6]; a[7] = z[7]; a[8] = z[8]; printf("    dives to the entrance %d\n", subk); }
        way.door = sub; way.x = door[sub].x; way.y = door[sub].y;
    }
    if (!way.here && way.door < 0) return f % 60 < 5 ? PAD_A : 0;
    static int uns = -1; if (!way.sure && uns != k * 256 + m) { uns = k * 256 + m; printf("    no mark shown at map %d %d,%d\n", m, x, y); }
    int gx = way.x, gy = way.y, adj = 0, chest = 0;
    if (!way.here && m > 1 && way.door >= NDOOR && ride[way.door - NDOOR][6] == 0x99) adj = 1;      // a ship: talk to the sailor
    if (way.here && kind == FIELD) {                // a person: talk to whoever stands nearest to the pin
        int b = 0, bd = 9; for (int i = 8; i < 40; i++) { int ax = R8(0x6BA + i), ay = R8(0x6E2 + i), d = abs(ax - gx) + abs(ay - gy); if (ax < w && ay < h && d < bd) bd = d, b = i; }
        static const u8 *people; (void)people;
        if (b && m != 163 && step[k].flag != 0 && since % 2700 < 1200) { gx = R8(0x6BA + b); gy = R8(0x6E2 + b); adj = 1; }
        else if (since % 2700 > 1700 || R8(0x4000 + gy * w + gx) & 8) gy++, chest = 1;      // open a chest from below
    }
    if (stray) { if (--stray % 16 == 0) sd = rn(4); if (!stray) still = 0; return D[sd]; }
    static int dbg = -1; if (dbg < 0) dbg = getenv("DBG") ? 1 : 0;
    int left = 0; wall_open = 0; int d = go(m, w, h, x, y, gx, gy, adj, 1, &left);
    if (wall_open && !held) held = 1, hd = way.door, hh = way.here, hx = way.x, hy = way.y;
    if (dbg && f % 100 == 0) printf("      f%d at %d,%d to %d,%d adj %d: dir %d cost %d still %d kind %d\n", f, x, y, gx, gy, adj, d, left, still, kind);
    if (d == -2) {                                  // other land: a jump over the sea, next to the entrance
        if (f - newmap < 150) return 0;
        if (m < 2) for (int r = 1; r < 4; r++) for (int v = -r; v <= r; v++) for (int u = -r; u <= r; u++) if (terrain(gx + u, gy + v) < 48 && !is_door(m, (gx + u) & 255, (gy + v) & 255)) {
            printf("    jumps over the world to %d,%d\n", gx + u, gy + v); w16(0x11E8, ((gx + u) & 255) * 16 + 8); w16(0x11EA, ((gy + v) & 255) * 16 + 8); return 0; }
        return f % 60 < 5 ? PAD_A : 0;
    }
    if (d == -1) {
        if (chest) return since % 40 < 6 ? PAD_UP : since % 40 > 20 && since % 40 < 26 ? PAD_A : 0;
        if (!adj && shut(m) > NOWAY && still < 60) { S.ram[0x4000 + y * w + x] |= 0x10; return still % 30 > 8 && still % 30 < 20 ? PAD_UP : 0; }   // a door in an outside wall
        if (!adj) { if (still > 30) stray = 32; return still % 16 < 5 ? PAD_A : 0; }
        d = gy < y ? 0 : gx > x ? 1 : gy > y ? 2 : 3;
        if (still > 300) stray = 48;
        return still % 30 < 8 ? D[d] : still % 30 > 15 && still % 30 < 20 ? PAD_A : 0;
    }
    static int ox, oy, om; if (since % 500 == 499) { if (m == om && abs(x - ox) + abs(y - oy) < 3) stray = 80, sd = rn(4); om = m; ox = x; oy = y; }   // walks to and fro
    if (still > 150) { stray = 32 + rn(48); sd = rn(4); }
    if (still > 40 && still % 40 < 5) return PAD_A;
    static int fx = -1, fy, ux, uy; if (m > 1) {
        if (fx >= 0 && (x != ux || y != uy) && (x != fx || y != fy) && abs(fx - ux) + abs(fy - uy) == 1 && bad[fy * w + fx] < 900) bad[fy * w + fx] += 60;
        if (still == 100 && fx >= 0 && bad[fy * w + fx] < 900) bad[fy * w + fx] += 60;
        ux = x; uy = y; fx = x + (d == 1) - (d == 3); fy = y + (d == 2) - (d == 0);
    }
    return D[d];
}
