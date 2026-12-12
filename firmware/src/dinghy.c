/* SPDX-License-Identifier: GPL-3.0-only */
/* PALME: an FM-1 firmware on Dinghy. The Ondes Martenot (Maurice Martenot, Paris, 1928): one singing voice, a ring that
 * slides along a wire, a glass key that swells the sound, a drawer of timbres and four loudspeakers, one of them a
 * gong and one a palm of twelve strings. The second of the classic series (after SCANLINE), in its look.
 *
 *   HOME   RUBAN: the wire. MODE (CLAVIER: the keys play notes; RUBAN: the keys send the ring, it slides), GLISS (how
 *          long a slide takes), RING (a knob on the ring itself: a nudge, up to a whole tone; it springs back),
 *          VIBRATO (its depth)
 *   EDIT   LE TIROIR, the drawer, two pages (EDIT again): O, C, G, N, then 8, g, S and TRANSPOS. ALGORITHM turns
 *          through registrations (a few stops drawn together)
 *   ENV    LA TOUCHE: OUVERTURE (how slowly it opens: also the SELECT knob, from any page), PLEIN, ETEINTE, MODE
 *          (AUTO, PERC)
 *   LFO    VIBRATO: DEPTH, RATE, DELAY, GROW. LFO again: on / off
 *   FX     LES DIFFUSEURS, two pages (FX again): PRINCIPAL, RESONANCE, METALLIQUE, PALME; then SPRING, GONG, CORDES,
 *          ACCORD
 *   ARP    PATTERN, RATE, RANGE, GATE. ARP again: on / off
 *   SEQ    32 steps of notes, and MOTION (4 lanes of recorded knob moves). RATE, GATE, LENGTH, MOTION
 *   GLO    KEY, SCALE, SCALE ON / OFF, AIMANT (the magnets under the wire). GLO again: TEMPO, CONCERT, MIDI CH, SYNC
 *   SEL    HOLD: the touche stays down (with the ARP on: the ARP's LATCH)
 *   PLAY   the transport (the SEQ, the ARP on the beat).  REC  record SEQ notes, or knob moves while PLAY runs
 *   SELECT OUVERTURE.  ALGORITHM a registration.  PRESETS the sounds.  SAVE into a USER slot.  OCT- / OCT+ the keys
 *
 * The screen speaks French where the Ondes does (TOUCHE, TIROIR, RUBAN, DIFFUSEURS, ETEINTE, CORDES...), English
 * where it only helps. The files: palme.h (the voice, the touche, the vibrato, the diffuseurs; the audio interrupt),
 * look.h (the classic series' screen), scale.h (the scales), this file (the sounds, the drawing, the keys, the pages).
 * platform.c and the kit_*.h are Dinghy's. */
#include <stdint.h>
#define APP_NAME "PALME"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive: kit_clock.h */
#define LCD_MIRROR 1                            /* FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 150u)
#define BACKUP_TAG0 'P'
#define BACKUP_TAG1 'M'
#define STORE_MAGIC 0x4D4C4150u                 /* "PALM": PALME's own */
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

#include "kit_clock.h"
#include "palme.h"
#include "scale.h"

static void live_note(uint32_t on, uint32_t note, uint32_t vel);
static void live_panic(void);
static void midi_program(uint32_t p);
static void midi_cc(uint32_t n, uint32_t v);
#define MIDI_NOTE(on, note, vel) live_note(on, note, vel)
#define MIDI_PANIC() live_panic()
#define MIDI_PROGRAM(p) midi_program(p)
#define MIDI_CC(n, v) midi_cc(n, v)
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t frames)
{
    clock_audio(frames);
    palme_block(out, frames);
    int32_t vol = midi_vol_q15();
    for (uint32_t i = 0; i < 2u * frames; i++) out[i] = (out[i] * (vol >> 2)) >> 13;
}

#include "kit_mirror.h"
#define BACKUP_STOP() (live_panic(), clock_stop())
#include "kit_backup.h"

/* ---------------------------------------------------------------------------------------------- settings
 * How you play, not the sound: the key, the scale, the tempo... SAVE keeps them with the MIDI settings. */
#define LONG_MS 700u
#define SET_VER 1u
#define SCALE_DEFAULT 1u                        /* MAJOR (and SCALE OFF: the keys as they are) */
static struct {
    uint8_t ver, ch, sync_int, tempo, key, scale, snap, pad0;
    int8_t octave, concert;                     /* OCT- / OCT+ (the keys); CONCERT: the whole instrument, in cents */
    uint8_t pad[2];
} set = {SET_VER, 0, 0, 120, 0, SCALE_DEFAULT, 0, 0, 0, 0, {0, 0}};

static char *put_num(char *p, int32_t v, int sign)
{
    char tmp[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    else if (sign && v > 0) *p++ = '+';
    do { tmp[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}
static char *put_str(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}
static char *put_2(char *p, uint32_t v)         /* "07" */
{
    *p++ = (char)('0' + v / 10u % 10u);
    *p++ = (char)('0' + v % 10u);
    *p = 0;
    return p;
}

static const char *const pc_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static void scale_apply(void)
{
    scale_select(set.scale);
    scale_now.transpose = (int8_t)set.key;
}
/* a played note -> the pitch that sounds: SCALE ON, the nearest note of the scale; SCALE OFF, the key as it is */
static int32_t snap_pitch(int32_t note)
{
    int32_t p = set.snap ? scale_step_pitch(scale_note_step(note)) : note * 256;
    return p + set.concert * 256 / 100;
}
static int8_t xpose;                            /* GLO: the keys moved the key by this (the SEQ and the ARP follow) */
static int32_t seq_pitch_of(uint8_t note) { return snap_pitch(note + xpose); }
static int32_t lowest_note(void) { return 53 + 12 * set.octave; }   /* F3 (the lowest key), by OCT- / OCT+ */

/* ---------------------------------------------------------------------------------------------- the sound
 * Every setting of a sound is one byte in pat.v[]: the pages, SAVE, the motion lanes all work on it by number. */
enum {
    PR_MODE = 0, PR_GLISS, PR_VDEPTH,
    PR_O, PR_C, PR_G, PR_N,
    PR_8, PR_PG, PR_S, PR_TRANS,
    PR_OPEN, PR_FULL, PR_FADE, PR_TMODE,
    PR_VRATE, PR_VDELAY, PR_VGROW, PR_VIB_ON,
    PR_DP, PR_DR, PR_DM, PR_DPA,
    PR_SPRING, PR_GONG, PR_CORDES, PR_ACCORD,
    PR_ARP_PAT, PR_ARP_RATE, PR_ARP_OCT, PR_ARP_GATE, PR_ARP_ON, PR_ARP_LATCH,
    PR_AIMANT,
    NPARAM
};
#define PR_RING 0xFE                            /* (HOME's third knob: not a setting, the ring itself) */
static const char *const trans_names[] = {"OFF", "+1/4 TON", "-1/4 TON", "+QUARTE", "+QUINTE", "+OCTAVE", "-OCTAVE"};
static const int16_t trans_cents[] = {0, 50, -50, 500, 700, 1200, -1200};
#define TRANSES 7u
static const char *const accord_names[] = {"CHROMATIQUE", "GAMME"};   /* the strings: the twelve, or the scale's */
typedef struct { uint8_t lo, hi, step; } pdef_t;
static pdef_t pdef[NPARAM];
static void pdef_set(uint32_t id, uint32_t n, uint8_t lo, uint8_t hi, uint8_t step)
{
    for (uint32_t k = 0; k < n; k++) { pdef[id + k].lo = lo; pdef[id + k].hi = hi; pdef[id + k].step = step; }
}
static void pdef_init(void)
{
    pdef_set(0, NPARAM, 0, 100, 2);             /* (a percentage, unless said otherwise) */
    pdef_set(PR_MODE, 1, 0, RUBAN_MODES - 1, 1);
    pdef_set(PR_O, 7, 0, 100, 5);               /* (the stops: in fives, as a drawer's rider clicks) */
    pdef_set(PR_TRANS, 1, 0, TRANSES - 1, 1);
    pdef_set(PR_TMODE, 1, 0, TOUCHE_MODES - 1, 1);
    pdef_set(PR_VIB_ON, 1, 0, 1, 1);
    pdef_set(PR_DP, 4, 0, 100, 5);
    pdef_set(PR_ACCORD, 1, 0, 1, 1);
    pdef_set(PR_ARP_PAT, 1, 0, ARP_PATTERNS - 1, 1);
    pdef_set(PR_ARP_RATE, 1, 0, ARP_RATES - 1, 1);
    pdef_set(PR_ARP_OCT, 1, 1, 3, 1);
    pdef_set(PR_ARP_GATE, 1, 5, 100, 5);
    pdef_set(PR_ARP_ON, 2, 0, 1, 1);
}
static uint8_t param_discrete(uint8_t id) { return pdef[id].hi - pdef[id].lo < 25u; }

typedef struct { uint8_t v[NPARAM]; uint8_t pad[48 - NPARAM]; } patch_t;
static patch_t pat;

#define FACTORY 8u
#define USERS 8u
static const char *const factory_names[FACTORY] = {
    "ONDE", "MESSIAEN", "CREUX", "GAMBES", "NASILLARD", "SOUFFLE", "M`TALLIQUE", "TURANGALILA"
};
/* a factory sound: the defaults, then these settings changed (number, value; 0xFF ends it) */
static const uint8_t factory_diff[FACTORY][48] = {
    {0xFF},
    {PR_MODE, RM_RUBAN, PR_GLISS, 46, PR_O, 80, PR_8, 40, PR_VDEPTH, 46, PR_VGROW, 50, PR_VDELAY, 20, PR_OPEN, 50,
     PR_FADE, 60, PR_DP, 70, PR_DR, 35, PR_DPA, 75, PR_CORDES, 70, 0xFF},
    {PR_O, 0, PR_C, 100, PR_VDEPTH, 26, PR_OPEN, 22, PR_DP, 100, PR_DR, 30, PR_DPA, 20, 0xFF},
    {PR_O, 0, PR_G, 70, PR_PG, 40, PR_VDEPTH, 40, PR_VRATE, 56, PR_OPEN, 40, PR_FADE, 46, PR_DP, 80, PR_DR, 55,
     PR_SPRING, 60, 0xFF},
    {PR_O, 0, PR_N, 90, PR_VDEPTH, 30, PR_OPEN, 14, PR_DP, 100, PR_DM, 25, PR_DPA, 0, 0xFF},
    {PR_O, 60, PR_S, 45, PR_VDEPTH, 20, PR_OPEN, 64, PR_FADE, 72, PR_DP, 55, PR_DR, 60, PR_SPRING, 80, PR_DPA, 60,
     PR_CORDES, 80, 0xFF},
    {PR_O, 70, PR_C, 30, PR_TMODE, TM_PERC, PR_FADE, 56, PR_VDEPTH, 12, PR_DP, 35, PR_DM, 100, PR_GONG, 40, PR_DPA, 30,
     0xFF},
    {PR_MODE, RM_RUBAN, PR_GLISS, 60, PR_O, 70, PR_8, 50, PR_N, 20, PR_VDEPTH, 50, PR_VGROW, 70, PR_VDELAY, 10,
     PR_OPEN, 44, PR_FADE, 66, PR_DP, 60, PR_DR, 40, PR_DM, 35, PR_DPA, 70, PR_CORDES, 76, PR_SPRING, 70, 0xFF},
};

static struct { uint32_t magic; patch_t user[USERS]; } store;
#define PRESET_MAGIC 0x31454C50u                /* "PLE1" */
#define PRESET_BLOB 0u
static uint8_t preset, last_user = FACTORY;

static void preset_name(uint8_t p, char *b)
{
    if (p < FACTORY) { put_str(b, factory_names[p]); return; }
    put_str(b, "USER ");
    b[5] = (char)('1' + p - FACTORY);
    b[6] = 0;
}

static int patch_ok(const patch_t *s)           /* a sound read from flash, checked value by value */
{
    for (uint32_t i = 0; i < NPARAM; i++) if (s->v[i] < pdef[i].lo || s->v[i] > pdef[i].hi) return 0;
    return 1;
}

static void defaults_into(patch_t *p)
{
    for (uint32_t k = 0; k < sizeof p->pad; k++) p->pad[k] = 0;
    for (uint32_t k = 0; k < NPARAM; k++) p->v[k] = 0;
    p->v[PR_MODE] = RM_CLAVIER; p->v[PR_GLISS] = 30; p->v[PR_VDEPTH] = 32;
    p->v[PR_O] = 100;
    p->v[PR_OPEN] = 26; p->v[PR_FULL] = 80; p->v[PR_FADE] = 44; p->v[PR_TMODE] = TM_AUTO;
    p->v[PR_VRATE] = 50; p->v[PR_VDELAY] = 30; p->v[PR_VGROW] = 30; p->v[PR_VIB_ON] = 1;
    p->v[PR_DP] = 100; p->v[PR_DR] = 20; p->v[PR_DM] = 0; p->v[PR_DPA] = 35;
    p->v[PR_SPRING] = 50; p->v[PR_GONG] = 50; p->v[PR_CORDES] = 60; p->v[PR_ACCORD] = 0;
    p->v[PR_ARP_PAT] = AP_UP; p->v[PR_ARP_RATE] = 4; p->v[PR_ARP_OCT] = 1; p->v[PR_ARP_GATE] = 80;
    p->v[PR_AIMANT] = 0;
}

static void factory_patch(uint8_t i, patch_t *p)
{
    defaults_into(p);
    const uint8_t *d = factory_diff[i % FACTORY];
    for (uint32_t k = 0; k + 1u < sizeof factory_diff[0] && d[k] != 0xFF; k += 2) if (d[k] < NPARAM) p->v[d[k]] = d[k + 1];
}

static void preset_load(uint8_t p)
{
    if (p >= FACTORY + USERS) p = 0;
    preset = p;
    patch_t next;
    if (p < FACTORY) factory_patch(p, &next);
    else { next = store.user[p - FACTORY]; if (!patch_ok(&next)) factory_patch(p % FACTORY, &next); }
    pat = next;
    if (p >= FACTORY) last_user = p;
}

static void presets_init(void)
{
    if (blob_load(PRESET_BLOB, &store, sizeof store) < 0 || store.magic != PRESET_MAGIC) {
        store.magic = PRESET_MAGIC;
        for (uint32_t i = 0; i < USERS; i++) factory_patch((uint8_t)i, &store.user[i]);
    }
    for (uint32_t i = 0; i < USERS; i++) if (!patch_ok(&store.user[i])) factory_patch((uint8_t)i, &store.user[i]);
}

static void midi_program(uint32_t p) { preset_load((uint8_t)(p % (FACTORY + USERS))); }

/* ---- the registrations (ALGORITHM): a few of the drawer's stops pulled together, as the ondistes' scores ask for */
static const struct { const char *name; uint8_t lv[STOPS]; } regs[] = {
    {"O", {100, 0, 0, 0, 0, 0, 0}},
    {"O + 8", {85, 0, 0, 0, 45, 0, 0}},
    {"C", {0, 100, 0, 0, 0, 0, 0}},
    {"C + O", {50, 70, 0, 0, 0, 0, 0}},
    {"G", {0, 0, 80, 0, 0, 30, 0}},
    {"PETITE GAMBE", {0, 0, 0, 0, 0, 100, 0}},
    {"N", {0, 0, 0, 90, 0, 0, 0}},
    {"O + S", {70, 0, 0, 0, 0, 0, 40}},
    {"TUTTI", {50, 30, 30, 25, 30, 20, 0}},
};
#define REGS (sizeof regs / sizeof regs[0])
static uint8_t reg_ix;

static void held_publish(void);
static void glo_key(uint8_t note)               /* a key on the GLO page: the new KEY; the SEQ and the ARP move with it */
{
    int32_t pc = note % 12, d = (pc - (int32_t)set.key + 18) % 12 - 6;
    set.key = (uint8_t)pc;
    xpose = (int8_t)(xpose + d);
    if (xpose > 12) xpose -= 12;
    if (xpose < -12) xpose += 12;
    scale_apply();
    held_publish();
}
static const char *say_glo_key(void)            /* "KEY E  SEQ ARP +4" */
{
    static char m[32];
    char *p = put_str(put_str(m, "KEY "), pc_names[set.key % 12u]);
    if (xpose) put_num(put_str(p, "  SEQ ARP "), xpose, 1);
    return m;
}

/* ------------------------------------------------------------------------------------- the derived settings */
static uint32_t blocks_of(uint32_t ms) { uint32_t b = ms * 2756u / 1000u; return b ? b : 1u; }
static uint32_t bpm_now(void) { uint32_t b = (clock_bpm10() + 5u) / 10u; return b < 30u ? 30u : b > 300u ? 300u : b; }
static const uint8_t seq_div_ix[] = {2, 4, 6};  /* SEQ RATE: 1/8, 1/16, 1/32 (arp_div's) */
static const char *const seq_rate_names[] = {"1/8", "1/16", "1/32"};
enum { MO_OFF, MO_HALF, MO_ONE, MO_DOUBLE, MO_BACK, MOTION_SPEEDS };
static const char *const motion_names[MOTION_SPEEDS] = {"OFF", "HALF", "AS RECORDED", "DOUBLE", "BACKWARDS"};
static struct { uint8_t rate, gate, motion, pad; } seqset = {1, 60, MO_ONE, 0};
static uint32_t gliss_ms(void)                  /* RUBAN slides at least a little; CLAVIER at 0 jumps */
{
    uint32_t v = pat.v[PR_GLISS];
    if (!v && pat.v[PR_MODE] == RM_CLAVIER) return 0;
    return time_ms[12u + v * 70u / 100u];       /* 14 ms .. 4.5 s */
}
static uint32_t open_ms(void) { return time_ms[pat.v[PR_OPEN] * 86u / 100u]; }   /* 5 ms .. 6.3 s */
static uint32_t fade_index(void) { return 20u + pat.v[PR_FADE] * 72u / 100u; }   /* 25 ms .. 10 s */
static uint32_t vib_mhz(void) { return 3000u + pat.v[PR_VRATE] * 50u; }          /* 3 .. 8 Hz */
static uint32_t vib_delay_ms(void) { return pat.v[PR_VDELAY] * 20u; }            /* 0 .. 2 s */
static int32_t vib_cents(void) { return pat.v[PR_VDEPTH] * 50 / 100; }           /* 0 .. 50 cents either way */
static uint32_t gong_note(void) { return 76u - pat.v[PR_GONG] * 36u / 100u; }   /* GONG: small and high .. large */
static uint32_t cordes_index(void) { return 50u + pat.v[PR_CORDES] * 40u / 100u; }   /* 0.3 .. 8.8 s */

/* the gong: six modes over GONG's note, each two-pole (Q29 coefficients) */
static const int16_t gong_ratio_q8[6] = {0, 1856, 3072, 4114, 4974, 5811};   /* 1, 1.52, 2, 2.53, 3.07, 3.71 */
static const uint8_t gong_decay[6] = {82, 78, 74, 70, 66, 62};               /* time_ms: 4.4 s .. 0.85 s */
static uint32_t gong_tuned = ~0u;
static void gong_tune(void)
{
    uint32_t key = gong_note();
    if (key == gong_tuned) return;
    gong_tuned = key;
    for (uint32_t m = 0; m < 6u; m++) {
        uint32_t inc = pitch_inc((int32_t)key * 256 + gong_ratio_q8[m]);
        int64_t r = fall1_q30[gong_decay[m]], c = cosq(inc), s = sinq(inc);
        gong_a2[m] = 0;
        gong_g[m] = 0;
        gong_a1[m] = (int32_t)((r * c) >> 15);
        gong_a2[m] = (int32_t)((r * r) >> 31);
        gong_g[m] = (int32_t)(((((int64_t)1 << 30) - r) * s >> 15) * 22000 >> 15);
    }
}

/* the palme's strings: their notes (CHROMATIQUE: the twelve from the key, around G3; GAMME: the scale's, upward) */
static int32_t str_pitch[NSTR];
static uint32_t str_hash = ~0u;
static uint32_t pow_q30(uint32_t r, uint32_t n)  /* r^n, Q30 */
{
    uint64_t acc = 1u << 30, x = r;
    while (n) { if (n & 1u) acc = (acc * x) >> 30; x = (x * x) >> 30; n >>= 1; }
    return (uint32_t)acc;
}
static void strings_tune(void)
{
    uint32_t h = (uint32_t)pat.v[PR_ACCORD] * 977u ^ cordes_index() * 131u ^ set.key * 7u ^ set.scale * 1031u ^ (uint32_t)set.concert * 3u;
    if (h == str_hash) return;
    str_hash = h;
    int32_t root = 55;                          /* G3 .. F#4: the first string, on the key */
    while ((root - (int32_t)set.key) % 12) root++;
    int32_t s0 = scale_note_step(root);
    for (uint32_t k = 0; k < NSTR; k++) {
        int32_t p = pat.v[PR_ACCORD] ? scale_step_pitch(s0 + (int32_t)k) : (root + (int32_t)k) * 256;
        p += set.concert * 256 / 100;
        str_pitch[k] = p;
        uint32_t f = pitch_hz_q8(p);
        uint32_t len = (44100u * 65536u) / (f ? f : 1u) - 128u;   /* (Q8 samples, half of one taken by the averaging) */
        if (len > (STR_N - 4u) * 256u) len = (STR_N - 4u) * 256u;
        uint32_t loss = pow_q30(fall1_q30[cordes_index()], len >> 8) >> 15;
        if (loss > 32700u) loss = 32700u;
        str_len_q8[k] = len;
        str_loss_q15[k] = (int32_t)loss;
        str_in_q15[k] = (int32_t)((32768u - loss) * 3u / 2u);   /* (in tune: the string answers a little louder) */
    }
}

/* RING: the knob's nudge on the ring, in cents; let go, it springs back to the key */
static int32_t ring_cents;
static uint32_t ring_at, ring_step_at;
static void ring_poll(uint32_t now)
{
    if (!ring_cents || now - ring_at < 200u || now - ring_step_at < 16u) return;
    ring_step_at = now;
    int32_t d = ring_cents / 8;
    if (!d) d = ring_cents > 0 ? 1 : -1;
    ring_cents -= d;
}

static void sound_publish(void)
{
    uint32_t sum = 0, top = 0;
    for (uint32_t i = 0; i < STOPS; i++) {
        uint32_t v = pat.v[PR_O + (i < 4u ? i : i + 0u)];
        stop_q15[i] = (int32_t)v * 327;
        sum += v;
        if (v > top) top = v;
    }
    uint32_t mix = (sum + top) / 2u;            /* (more stops: louder, but not by all of it) */
    stop_norm_q15 = (int32_t)(32767u * 100u / (mix > 100u ? mix : 100u));
    ruban_mode = pat.v[PR_MODE];
    uint32_t gm = gliss_ms();
    gliss_blocks = gm ? blocks_of(gm) : 0u;
    ring_q8 = ring_cents * 256 / 100;
    transpose_q8 = trans_cents[pat.v[PR_TRANS] % TRANSES] * 256 / 100;
    t_open_blocks = blocks_of(open_ms());
    t_full_q15 = 9000 + pat.v[PR_FULL] * 237;
    t_fade = (int32_t)fall_q24[fade_index()];
    t_mode = pat.v[PR_TMODE];
    vib_on = pat.v[PR_VIB_ON];
    vib_depth_q8 = vib_cents() * 256 / 100;
    mod_q8 = (int32_t)(midi_mod * 128u / 127u);  /* (the mod wheel: up to 50 cents more vibrato) */
    vib_inc = vib_mhz() * 1558u;                /* (2^32 / 2756.25 / 1000) */
    vib_delay = (int32_t)blocks_of(vib_delay_ms() + 1u);
    vib_grow_q15 = pat.v[PR_VGROW] * 327;
    aimant_q15 = pat.v[PR_AIMANT] * 327;
    uint32_t m = 0xFFFu;
    if (set.snap) {
        m = 0;
        uint32_t root = scale_root_pc();
        for (uint32_t i = 0; i < 12u; i++) if (scales[scale_now.scale].steps >> i & 1u) m |= 1u << ((root + i) % 12u);
    }
    aimant_mask = m;
    diff_q15[D_PRINCIPAL] = pat.v[PR_DP] * 327;
    diff_q15[D_RESONANCE] = pat.v[PR_DR] * 327;
    diff_q15[D_METAL] = pat.v[PR_DM] * 327;
    diff_q15[D_PALME] = pat.v[PR_DPA] * 327;
    rev_size_q15 = pat.v[PR_SPRING] * 327;
    gong_tune();
    strings_tune();
    level_q15 = 20000;            /* (the master: the factory sounds stay under the limiter) */
    arp_on = pat.v[PR_ARP_ON];
    arp_pattern = pat.v[PR_ARP_PAT];
    arp_rate = pat.v[PR_ARP_RATE];
    arp_octaves = pat.v[PR_ARP_OCT];
    arp_gate_q8 = pat.v[PR_ARP_GATE] * 256u / 100u;
    seq_rate = seq_div_ix[seqset.rate % 3u];
    seq_gate_q8 = seqset.gate * 256u / 100u;
    fx_bpm = bpm_now();
}

/* ---------------------------------------------------------------------------------------------- playing
 * The keys and MIDI go to the voice (ARP off) or into the held list the ARP plays from (ARP on). */
static uint8_t held_note[HELD_MAX], held_n;
static uint8_t rec_on;
static uint8_t tsel, fsel;                      /* the TIROIR's page, the DIFFUSEURS' page */
static const char *message;
static uint32_t message_at;
static void say(const char *text) { message = text; message_at = fm1_ms; }

static void held_publish(void)
{
    held_pub.n = 0;
    for (uint8_t i = 0; i < held_n; i++) { held_pub.note[i] = held_note[i]; held_pub.pitch[i] = (int16_t)snap_pitch(held_note[i] + xpose); }
    held_pub.n = held_n;
    held_seq++;
}
static void held_add(uint8_t note)
{
    for (uint8_t i = 0; i < held_n; i++) if (held_note[i] == note) return;
    if (held_n < HELD_MAX) held_note[held_n++] = note;
    held_publish();
}
static void held_remove(uint8_t note)
{
    for (uint8_t i = 0; i < held_n; i++)
        if (held_note[i] == note) { for (uint8_t j = i; j + 1u < held_n; j++) held_note[j] = held_note[j + 1u]; held_n--; break; }
    held_publish();
}

static uint8_t down_map[128 / 8];
static uint32_t down_count(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < sizeof down_map; i++) for (uint8_t b = down_map[i]; b; b &= (uint8_t)(b - 1u)) n++;
    return n;
}
static void arp_take(uint8_t on, uint8_t note)
{
    uint8_t was_down = (down_map[note / 8u] >> (note % 8u)) & 1u;
    if (on && pat.v[PR_ARP_LATCH] && !down_count()) { held_n = 0; held_publish(); }
    if (on) down_map[note / 8u] |= (uint8_t)(1u << (note % 8u));
    else down_map[note / 8u] &= (uint8_t)~(1u << (note % 8u));
    if (on) held_add(note);
    else if (was_down && !pat.v[PR_ARP_LATCH]) held_remove(note);
}
static void arp_unlatch(void)
{
    uint8_t keep[HELD_MAX], n = 0;
    for (uint8_t i = 0; i < held_n; i++) if ((down_map[held_note[i] / 8u] >> (held_note[i] % 8u)) & 1u) keep[n++] = held_note[i];
    for (uint8_t i = 0; i < n; i++) held_note[i] = keep[i];
    held_n = n;
    held_publish();
}

static void seq_record(uint8_t note);
static void play(uint8_t on, uint8_t note)      /* a key, through the ARP when it is on */
{
    uint32_t ch_out = midi_out_ch();
    if (on) midi_send(0x90u | ch_out, note, 100u);
    else midi_send(0x80u | ch_out, note, 0);
    if (pat.v[PR_ARP_ON]) arp_take(on, note);
    else note_send(on, note, snap_pitch(note + xpose), 0);
    if (on && rec_on) seq_record(note);
}

static void all_off(void)
{
    held_n = 0;
    for (uint32_t i = 0; i < sizeof down_map; i++) down_map[i] = 0;
    held_publish();
    note_send(2, 0, 0, 0);
}

/* SEL: HOLD, the touche held down (with the ARP on: its LATCH) */
static void hold_set(uint8_t on)
{
    if (pat.v[PR_ARP_ON]) {
        pat.v[PR_ARP_LATCH] = on;
        if (!on) arp_unlatch();
        say(on ? "LATCH: LET GO, THE ARP PLAYS ON" : "LATCH OFF");
        return;
    }
    hold_on = on;
    say(on ? "HOLD: LA TOUCHE STAYS DOWN" : "HOLD OFF");
}
static uint8_t holding(void) { return pat.v[PR_ARP_ON] ? pat.v[PR_ARP_LATCH] : (uint8_t)hold_on; }

/* ---------------------------------------------------------------------------------------------------- SEQ */
static uint8_t rec_fresh;
static void seq_record(uint8_t note)
{
    if (clk_run && seq.n && seq_step_pub >= 0) { seq.note[seq_step_pub % seq.n] = note; return; }
    if (rec_fresh) { seq.n = 0; rec_fresh = 0; }
    if (seq.n < SEQ_MAX) { seq.note[seq.n] = note; seq.n++; }
}

/* ---------------------------------------------------------------------------------------------- MOTION
 * Four lanes, each one setting's moves over the loop (the SEQ's length, or two bars with no SEQ): 64 points, played
 * back in straight lines between them (a setting of a few choices: from choice to choice). A knob turned with REC on
 * and PLAY running is written into a lane (its own, or a free one); turned without REC, the lane lets go of it until
 * the loop comes round again. */
#define LANES 4u
#define PTS 64u
static struct { uint8_t id, suspended, pad[2]; uint8_t pt[PTS]; } lane[LANES] = {{0xFF}, {0xFF}, {0xFF}, {0xFF}};
static uint8_t writing = 0xFF;
static uint32_t writing_at, write_last;
static int32_t motion_pos_prev = -1;

static uint32_t motion_loop_ticks(void) { return seq.n ? seq.n * (uint32_t)arp_div[seq_rate % ARP_RATES] : 192u; }
static int32_t motion_pos(void)
{
    if (!clk_run || seqset.motion == MO_OFF) return -1;
    uint32_t L = motion_loop_ticks(), t = clk_tick;
    if (seqset.motion == MO_HALF) L *= 2u;
    if (seqset.motion == MO_DOUBLE) t *= 2u;
    int32_t p = (int32_t)((t % L) * PTS * 256u / L);
    return seqset.motion == MO_BACK ? (int32_t)(PTS * 256u) - 1 - p : p;
}
static uint32_t lanes_used(void) { uint32_t n = 0; for (uint32_t i = 0; i < LANES; i++) n += lane[i].id != 0xFF; return n; }

static void motion_touch(uint8_t id, uint8_t before)
{
    int32_t pos = motion_pos();
    uint32_t i;
    for (i = 0; i < LANES; i++) if (lane[i].id == id) break;
    if (!(rec_on && pos >= 0)) {
        if (i < LANES && pos >= 0) lane[i].suspended = 1;
        return;
    }
    if (i == LANES) {
        for (i = 0; i < LANES; i++) if (lane[i].id == 0xFF) break;
        if (i == LANES) { say("MOTION: 4 LANES FULL (HOLD REC: CLEAR)"); return; }
        lane[i].id = id;
        for (uint32_t k = 0; k < PTS; k++) lane[i].pt[k] = before;
    }
    if (writing != i) write_last = (uint32_t)pos >> 8;
    writing = (uint8_t)i;
    writing_at = fm1_ms;
    lane[i].suspended = 0;
}

static void motion_clear(void)
{
    for (uint32_t i = 0; i < LANES; i++) { lane[i].id = 0xFF; lane[i].suspended = 0; }
    writing = 0xFF;
}

static void motion_poll(uint32_t now)
{
    int32_t pos = motion_pos();
    if (pos < 0) { writing = 0xFF; motion_pos_prev = -1; return; }
    uint8_t wrapped = motion_pos_prev >= 0 && (seqset.motion == MO_BACK ? pos > motion_pos_prev : pos < motion_pos_prev);
    motion_pos_prev = pos;
    if (wrapped) for (uint32_t i = 0; i < LANES; i++) lane[i].suspended = 0;
    if (writing != 0xFF && (!rec_on || now - writing_at > 500u)) writing = 0xFF;
    uint32_t at = (uint32_t)pos >> 8;
    if (writing != 0xFF) {
        uint8_t v = pat.v[lane[writing].id];
        uint32_t k = write_last;
        for (uint32_t n = 0; n < PTS && k != at; n++) { k = seqset.motion == MO_BACK ? (k + PTS - 1u) % PTS : (k + 1u) % PTS; lane[writing].pt[k] = v; }
        lane[writing].pt[at] = v;
        write_last = at;
    }
    for (uint32_t i = 0; i < LANES; i++) {
        if (lane[i].id == 0xFF || lane[i].suspended || i == writing) continue;
        int32_t a = lane[i].pt[at], b = lane[i].pt[(at + 1u) % PTS], f = pos & 255;
        if (seqset.motion == MO_BACK) b = lane[i].pt[(at + PTS - 1u) % PTS], f = 255 - f;
        int32_t v = a + (((b - a) * f + 128) >> 8);
        if (param_discrete(lane[i].id)) v = f < 128 ? a : b;
        uint8_t id = lane[i].id;
        pat.v[id] = (uint8_t)clampi(v, pdef[id].lo, pdef[id].hi);
    }
}

/* ---------------------------------------------------------------------------------------------- MIDI in */
static uint8_t midi_held[128 / 8];
static void live_note(uint32_t on, uint32_t note, uint32_t vel)
{
    note &= 127u;
    if (on) midi_held[note / 8u] |= (uint8_t)(1u << (note % 8u));
    else midi_held[note / 8u] &= (uint8_t)~(1u << (note % 8u));
    if (pat.v[PR_ARP_ON]) arp_take((uint8_t)on, (uint8_t)note);
    else note_send((uint8_t)on, (uint8_t)note, snap_pitch((int32_t)note), (int32_t)vel);
    if (on && rec_on) seq_record((uint8_t)note);
}
static void live_panic(void)
{
    for (uint32_t i = 0; i < sizeof midi_held; i++) midi_held[i] = 0;
    all_off();
}
static void midi_cc(uint32_t n, uint32_t v)
{
    uint8_t pc = (uint8_t)(v * 100u / 127u);
    if (n == 2u || n == 11u) expr_q15 = (int32_t)(v * v * 32767u / (127u * 127u));   /* the pedal (or breath) */
    if (n == 70u) pat.v[PR_GLISS] = pc;
    if (n == 71u) pat.v[PR_VDEPTH] = pc;
    if (n == 72u) pat.v[PR_FADE] = pc;
    if (n == 73u) pat.v[PR_OPEN] = pc;
    if (n == 74u) pat.v[PR_DPA] = (uint8_t)(pc / 5u * 5u);
    if (n == 75u) pat.v[PR_DM] = (uint8_t)(pc / 5u * 5u);
    if (n == 76u) pat.v[PR_AIMANT] = pc;
}

/* -------------------------------------------------------------------------------------------- the screen
 * The classic look (look.h): black, a grid of dots, small capitals, thin lines, one colour: PALME's is amber, the
 * light of the old valves. The pictures: the wire, its ring and the trail it leaves; the drawer, the glass touche and
 * the stops; the swell; the vibrato; the four loudspeakers. */
#define LK_SIGNAL RGB(255, 163, 26)
#include "look.h"
#include "palme_boot_logo.h"
#define BOOT_LOGO_MS 1800u
#define LK_GREY RGB(168, 168, 162)

enum { P_HOME, P_FX, P_EDIT, P_ENV, P_LFO, P_ARP, P_SEQ, P_GLO };
static uint8_t glo_page2;

#if !BOARD_SMK37
static uint8_t read_battery_level(uint32_t now)
{
    static uint32_t last_read;
    static int32_t average;
    static uint8_t level = UINT8_MAX;
    if (now - last_read >= 250u) {
        last_read = now;
        int32_t raw = fm1_adc_read(FM1_ADC_BATT);
        if (raw > 0) {
            average = average ? average + (raw * 16 - average) / 4 : raw * 16;
            level = average >= 591 * 16 ? 3 : average >= 561 * 16 ? 2 : average >= 531 * 16 ? 1 : 0;
        }
    }
    return level;
}
#endif

static void draw_boot_logo(void)
{
    lcd_fill(0, 0, 240, 240, LK_BG);
    uint32_t run = 0, remaining = 0;
    uint16_t color = 0;
    for (uint32_t y = 0; y < BOOT_LOGO_HEIGHT; y += cv_h) {
        cv_begin(BOOT_LOGO_WIDTH, BOOT_LOGO_HEIGHT - y, LK_BG);
        uint16_t *pixel = cv_px;
        uint32_t pixels = cv_w * cv_h;
        while (pixels) {
            if (!remaining) {
                remaining = boot_logo_runs[run++];
                color = swap16(boot_logo_runs[run++]);
            }
            uint32_t count = remaining < pixels ? remaining : pixels;
            remaining -= count;
            pixels -= count;
            while (count--) *pixel++ = color;
        }
        cv_blit(BOOT_LOGO_X, BOOT_LOGO_Y + y);
    }
    lk_footer("V" APP_VER, LK_DIM);
}

static void fmt(char *b, int32_t v, const char *unit) { put_str(put_num(b, v, 0), unit); }
static void fmt_ms(char *b, uint32_t ms)
{
    if (ms < 1000u) { fmt(b, (int32_t)ms, " MS"); return; }
    char *p = put_num(b, (int32_t)(ms / 1000u), 0);
    if (ms < 10000u && ms % 1000u) { *p++ = '.'; *p++ = (char)('0' + ms % 1000u / 100u); }
    put_str(p, " S");
}
static void fmt_mhz(char *b, uint32_t mhz)      /* thousandths of a hertz */
{
    char *p = put_num(b, (int32_t)(mhz / 1000u), 0);
    *p++ = '.'; *p++ = (char)('0' + mhz % 1000u / 100u);
    put_str(p, " HZ");
}
static void fmt_hz_q8(char *b, uint32_t hz_q8)
{
    uint32_t hz = hz_q8 >> 8;
    if (hz < 1000u) { fmt(b, (int32_t)hz, " HZ"); return; }
    char *p = put_num(b, (int32_t)(hz / 1000u), 0);
    if (hz < 10000u) { *p++ = '.'; *p++ = (char)('0' + hz % 1000u / 100u); }
    put_str(p, " KHZ");
}
static void fmt_note(char *b, int32_t p)        /* a pitch: "A4 +12" (cents off the nearest note) */
{
    int32_t n = (p + 128) >> 8, c = (p - n * 256) * 100 / 256;
    char *q = put_num(put_str(b, pc_names[((n % 12) + 12) % 12]), n / 12 - 1, 0);
    if (c) { q = put_str(q, " "); put_num(q, c, 1); }
}

/* --- values as words */
static void fmt_param(char *b, uint8_t id)
{
    uint8_t v = pat.v[id];
    switch (id) {
    case PR_MODE: put_str(b, ruban_names[v % RUBAN_MODES]); return;
    case PR_GLISS: if (!gliss_ms()) put_str(b, "OFF"); else fmt_ms(b, gliss_ms()); return;
    case PR_VDEPTH: if (!v) put_str(b, "OFF"); else fmt(b, vib_cents(), " CENTS"); return;
    case PR_O: case PR_C: case PR_G: case PR_N: case PR_8: case PR_PG: case PR_S:
    case PR_DP: case PR_DR: case PR_DM: case PR_DPA: case PR_AIMANT: case PR_VGROW:
        if (!v) put_str(b, "OFF"); else fmt(b, v, "%");
        return;
    case PR_TRANS: put_str(b, trans_names[v % TRANSES]); return;
    case PR_OPEN: fmt_ms(b, open_ms()); return;
    case PR_FADE: fmt_ms(b, time_ms[fade_index()]); return;
    case PR_TMODE: put_str(b, touche_names[v % TOUCHE_MODES]); return;
    case PR_VRATE: fmt_mhz(b, vib_mhz()); return;
    case PR_VDELAY: if (!v) put_str(b, "AT ONCE"); else fmt_ms(b, vib_delay_ms()); return;
    case PR_SPRING: put_str(b, v < 34u ? "COURT" : v < 67u ? "MOYEN" : "LONG"); return;
    case PR_GONG: fmt_hz_q8(b, pitch_hz_q8((int32_t)gong_note() * 256)); return;
    case PR_CORDES: fmt_ms(b, time_ms[cordes_index()]); return;
    case PR_ACCORD: put_str(b, accord_names[v & 1u]); return;
    case PR_ARP_PAT: put_str(b, arp_pattern_names[v % ARP_PATTERNS]); return;
    case PR_ARP_RATE: put_str(b, arp_rate_names[v % ARP_RATES]); return;
    case PR_ARP_OCT: fmt(b, v, v == 1u ? " OCTAVE" : " OCTAVES"); return;
    default: fmt(b, v, "%"); return;
    }
}
static const char *param_label(uint8_t id)
{
    static const char *const names[NPARAM] = {
        "MODE", "GLISS", "VIBRATO", "O ONDE", "C CREUX", "G GAMBE", "N NASILLARD", "8 OCTAVIANT", "G PETITE",
        "S SOUFFLE", "TRANSPOS.", "OUVERTURE", "PLEIN", "`TEINTE", "MODE", "RATE", "DELAY", "GROW", "VIBRATO",
        "PRINCIPAL", "R`SONANCE", "M`TALLIQUE", "PALME", "SPRING", "GONG", "CORDES", "ACCORD", "PATTERN", "RATE",
        "RANGE", "GATE", "ARP", "LATCH", "AIMANT"
    };
    if (id == PR_VDEPTH) return "VIBRATO";
    return id < NPARAM ? names[id] : "";
}
static uint8_t param_off(uint8_t id)            /* a value that does nothing as it stands (drawn dim) */
{
    uint8_t v = pat.v[id];
    switch (id) {
    case PR_O: case PR_C: case PR_G: case PR_N: case PR_8: case PR_PG: case PR_S: case PR_DP: case PR_DR: case PR_DM:
    case PR_DPA: case PR_AIMANT: case PR_VGROW: case PR_TRANS: case PR_VDEPTH: return !v;
    case PR_GLISS: return !gliss_ms();
    case PR_SPRING: return !pat.v[PR_DR];
    case PR_GONG: return !pat.v[PR_DM];
    case PR_CORDES: case PR_ACCORD: return !pat.v[PR_DPA];
    case PR_OPEN: case PR_FULL: return 0;
    case PR_VRATE: case PR_VDELAY: return !pat.v[PR_VIB_ON] || !pat.v[PR_VDEPTH];
    case PR_ARP_PAT: case PR_ARP_RATE: case PR_ARP_OCT: case PR_ARP_GATE: return !pat.v[PR_ARP_ON];
    default: return 0;
    }
}
static void param_cell(uint32_t k, uint8_t id, uint8_t hot)
{
    char v[24];
    if (id == PR_RING) {
        if (!ring_cents) put_str(v, "ON THE KEY"); else put_str(put_num(v, ring_cents, 1), " CENTS");
        lk_cell(k, "RING", v, (ring_cents + 200) * 256 / 400, ring_cents != 0, !ring_cents);
        return;
    }
    fmt_param(v, id);
    const pdef_t *d = &pdef[id];
    int32_t bar = param_discrete(id) ? -1 : (pat.v[id] - d->lo) * 256 / (d->hi - d->lo);
    lk_cell(k, param_label(id), v, bar, hot, param_off(id));
}

/* ---- small shapes */
static void lk_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        cv_pset(cx + x, cy + y, c); cv_pset(cx - x, cy + y, c); cv_pset(cx + x, cy - y, c); cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c); cv_pset(cx - y, cy + x, c); cv_pset(cx + y, cy - x, c); cv_pset(cx - y, cy - x, c);
        y++;
        if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}
/* the touche: a glass lozenge, its outline; filled from below as far as it is pressed (level Q15) */
static void draw_lozenge(int32_t cx, int32_t cy, int32_t hw, int32_t hh, int32_t level, uint16_t edge)
{
    int32_t fill_from = cy + hh - (int32_t)(((int64_t)level * 2 * hh) >> 15);
    for (int32_t dy = -hh; dy <= hh; dy++) {
        int32_t w = hw - (dy < 0 ? -dy : dy) * hw / hh, y = cy + dy;
        if (y >= fill_from && w > 0) cv_rect(cx - w + 1, y, 2 * w - 1, 1, lk_blend(LK_SIGNAL, LK_BG, 40 + (cy + hh - y) * 60 / (2 * hh)));
        cv_pset(cx - w, y, edge);
        cv_pset(cx + w, y, edge);
    }
}

/* --- HOME: the wire. A thin line across, the keys as ticks under it (the scale's brighter), the ring a circle on it,
 * and under it the ring's trail as it falls away: one row every 40 ms, amber as loud as the touche was */
#define TRAIL 80u
static struct { int16_t x; uint8_t lev; } trail[TRAIL];
static uint32_t trail_w, trail_at;
#define WIRE_Y 30
static int32_t wire_x(int32_t p)                /* a pitch (Q8) -> x on the wire, the 27 keys across */
{
    int32_t lo = lowest_note() * 256 - 128;
    return (p - lo) * (int32_t)LK_W / (27 * 256);
}
static void trail_poll(uint32_t now)
{
    if (now - trail_at < 40u) return;
    trail_at = now;
    int32_t x = wire_x(pitch_pub), t = touche_pub;
    trail[trail_w % TRAIL].x = (int16_t)clampi(x, -1, (int32_t)LK_W);
    trail[trail_w % TRAIL].lev = (uint8_t)(t > 0 ? 1 + (t >> 7) : 0);
    trail_w++;
}
static void draw_home_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W;
    char b[24];
    fmt_note(b, pitch_pub);
    lk_label(0, 0, b, touche_pub > 300 ? LK_INK : LK_DIM);
    draw_lozenge(W - 6, 8, 5, 8, touche_pub, touche_pub > 300 ? LK_INK : LK_DIM);
    /* the keys */
    uint32_t keys = fm1_in.notes;
    for (int32_t k = 0; k < 27; k++) {
        int32_t n = lowest_note() + k, pc = (n + 1200) % 12, x = wire_x(n * 256);
        uint8_t black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10, in = set.snap ? scale_contains((uint8_t)pc) : 1;
        uint16_t c = keys >> k & 1u ? LK_SIGNAL : in ? LK_GREY : LK_FAINT;
        cv_rect(x, WIRE_Y + 4, 1, black ? 4 : 8, c);
        if (pc == 0) { put_num(put_str(b, "C"), n / 12 - 1, 0); lk_label(x - 3, WIRE_Y + 14, b, LK_FAINT); }
    }
    /* the trail, newest at the top */
    int32_t prev_x = -1000, y = WIRE_Y + 28;
    for (uint32_t i = 1; i <= TRAIL - 1u && y < (int32_t)LK_PIC_H; i++, y++) {
        uint32_t j = (trail_w - i) % TRAIL;
        if (trail_w < i) break;
        int32_t x = trail[j].x, lev = trail[j].lev;
        uint16_t c = lev ? lk_blend(lk_blend(LK_BG, LK_SIGNAL, 60), LK_SIGNAL, lev * 2) : LK_FAINT;
        c = lk_blend(c, LK_BG, (int32_t)i * 200 / (int32_t)TRAIL);
        if (prev_x > -1000 && (lev || (trail[(j + 1u) % TRAIL].lev))) cv_line(prev_x, y - 1, x, y, c);
        else cv_pset(x, y, c);
        prev_x = x;
    }
    /* the wire, where the ring goes (a slide), the ring */
    cv_rect(0, WIRE_Y, W, 1, LK_DIM);
    int32_t tx = wire_x(target_pub), rx = wire_x(pitch_pub);
    if (tx - rx > 3 || rx - tx > 3) for (int32_t yy = WIRE_Y - 6; yy <= WIRE_Y + 2; yy += 2) cv_pset(tx, yy, LK_INK);
    uint16_t rc = touche_pub > 300 ? LK_SIGNAL : LK_INK;
    if (rx < 0) { cv_line(0, WIRE_Y, 5, WIRE_Y - 4, rc); cv_line(0, WIRE_Y, 5, WIRE_Y + 4, rc); }
    else if (rx >= W) { cv_line(W - 1, WIRE_Y, W - 6, WIRE_Y - 4, rc); cv_line(W - 1, WIRE_Y, W - 6, WIRE_Y + 4, rc); }
    else { lk_circle(rx, WIRE_Y, 5, rc); lk_circle(rx, WIRE_Y, 4, rc); cv_rect(rx - 3, WIRE_Y, 7, 1, LK_BG); }
    lk_pic_end();
}

/* --- EDIT: LE TIROIR. It slides up as it opens. The glass touche on the left (filled as it is pressed), the seven
 * stops as riders (the ones of this page white), their letters; on top, one cycle of the sound the stops make */
static uint32_t tiroir_at;
#define TIROIR_MS 260u
static int32_t tiroir_offset(uint32_t now)
{
    uint32_t t = now - tiroir_at;
    if (t >= TIROIR_MS) return 0;
    int32_t r = (int32_t)(TIROIR_MS - t);
    return r * r * 90 / (int32_t)(TIROIR_MS * TIROIR_MS);
}
static int32_t stop_wave(uint32_t phase, uint32_t i)   /* one stop's wave at a phase (as palme.h makes it; S: none) */
{
    int32_t sn = sinq(phase);
    switch (i) {
    case S_O: return sn;
    case S_C: { int32_t t = (int32_t)(phase >> 16), tri = t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767;
                int32_t c = clampi(tri + (tri >> 1), -26000, 26000); return c + (c >> 2); }
    case S_G: return softq(sn * 4);
    case S_N: return sinq(phase + (uint32_t)(sn * 26000));
    case S_8: return ((sn < 0 ? -sn : sn) * 2 - 20860 * 2) * 3 / 4;
    case S_PG: return softq(sn + (sn >> 1));
    default: return 0;
    }
}
static void draw_tiroir_pic(void)
{
    lk_pic_begin();
    int32_t oy = tiroir_offset(fm1_ms), W = (int32_t)LK_W;
    /* the drawer's front edge */
    cv_rect(0, 36 + oy, W, 1, LK_FAINT);
    cv_rect(W / 2 - 10, 39 + oy, 20, 1, LK_DIM);    /* (its handle) */
    /* the touche */
    draw_lozenge(20, 84 + oy, 13, 28, touche_pub, LK_INK);
    lk_label(2, 116 + oy, "TOUCHE", LK_DIM);
    /* the stops */
    static const uint8_t order[STOPS] = {S_O, S_C, S_G, S_N, S_8, S_PG, S_S};
    static const uint8_t pid[STOPS] = {PR_O, PR_C, PR_G, PR_N, PR_8, PR_PG, PR_S};
    int32_t x0 = 52, cw = (W - x0) / (int32_t)STOPS, top = 50 + oy, h = 50;
    for (uint32_t k = 0; k < STOPS; k++) {
        uint32_t i = order[k];
        int32_t x = x0 + (int32_t)k * cw + cw / 2 - 5, v = pat.v[pid[i]];
        uint8_t mine = tsel == 0 ? k < 4u : k >= 4u;
        uint16_t c = v ? (mine ? LK_INK : LK_GREY) : LK_FAINT;
        cv_rect(x, top, 1, h, LK_FAINT);
        cv_rect(x + 10, top, 1, h, LK_FAINT);
        cv_rect(x, top + h, 11, 1, LK_FAINT);
        int32_t fh = v * (h - 2) / 100;
        if (fh) cv_rect(x + 2, top + h - 1 - fh, 7, fh, mine ? lk_blend(LK_INK, LK_BG, 60) : LK_FAINT);
        if (v) cv_rect(x + 1, top + h - 1 - fh, 9, 2, v ? (mine ? LK_SIGNAL : LK_GREY) : LK_FAINT);
        cv_text(x + 1, top + h + 3, &LK_BODY, stop_letters[i], v ? (mine ? LK_INK : LK_GREY) : LK_FAINT, LK_BG);
        (void)c;
    }
    /* the sound they make, one cycle */
    int32_t sum = 0, top_ = 0;
    for (uint32_t i = 0; i < STOPS; i++) { int32_t v = pat.v[pid[i]]; sum += v; if (v > top_) top_ = v; }
    int32_t mixv = (sum + top_) / 2, wy = 16 + oy, prev = wy;
    for (int32_t x = 0; x < W; x++) {
        uint32_t ph_ = (uint32_t)x * (0xFFFFFFFFu / (uint32_t)W);
        int32_t s = 0;
        for (uint32_t i = 0; i < STOPS; i++) if (pat.v[pid[i]]) s += stop_wave(ph_, i) * pat.v[pid[i]] / 100;
        if (pat.v[PR_S]) s += (int32_t)(((uint32_t)x * 2654435761u) >> 20) % 9000 * pat.v[PR_S] / 100 - 4500 * pat.v[PR_S] / 100;
        s = mixv > 100 ? s * 100 / mixv : s;
        int32_t y = wy - s * 12 / 32768;
        if (x) cv_line(x - 1, prev, x, y, LK_INK);
        prev = y;
    }
    lk_pic_end();
}

/* --- ENV: LA TOUCHE. The swell of a note held 2.4 s and let go (AUTO blooms and stays, PERC falls away); the glass
 * touche on the right, as it is now */
static void draw_touche_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W - 36, base = 112, H = 92;
    uint32_t total = 5000u, held_until = 3000u;
    cv_rect(0, base, W, 1, LK_FAINT);
    int32_t hx = (int32_t)(held_until * (uint32_t)W / total), prev = base;
    for (int32_t yy = base - H; yy < base; yy += 3) cv_pset(hx, yy, LK_FAINT);
    int32_t a = 0, full = 9000 + pat.v[PR_FULL] * 237;
    uint32_t bl = total * 2756u / 1000u / (uint32_t)W, blk = 0, len = blocks_of(open_ms());
    int32_t fall = (int32_t)(fall_q24[fade_index()] >> 9);
    int32_t ox = -1;
    for (int32_t x = 0; x < W; x++) {
        uint32_t t = (uint32_t)x * total / (uint32_t)W;
        for (uint32_t k = 0; k < bl; k++) {
            if (pat.v[PR_TMODE] == TM_PERC) {
                if (!x && !k) a = full;
                a = (a * fall) >> 15;
                if (t >= held_until) a = (a * fall) >> 15;
            } else if (t < held_until) {        /* (the bloom, as palme.h swells it) */
                int32_t f = ++blk >= len ? 32768 : (int32_t)(blk * 32768u / len);
                int32_t e = (int32_t)((((int64_t)f * f >> 15) * (98304 - 2 * f)) >> 15);
                a = (int32_t)(((int64_t)full * e) >> 15);
            }
            else a = (a * fall) >> 15;
        }
        if (ox < 0 && pat.v[PR_TMODE] != TM_PERC && a >= full * 95 / 100) ox = x;
        int32_t y = base - a * H / 32768;
        if (x) cv_line(x - 1, prev, x, y, LK_INK);
        prev = y;
    }
    if (ox >= 0) { cv_rect(ox, base + 2, 1, 5, LK_SIGNAL); }
    lk_label(0, 0, pat.v[PR_TMODE] == TM_PERC ? "PERC: LE FIL FRAPP`" : "AUTO: IT SWELLS", LK_DIM);
    lk_label(hx + 4, 12, "KEY UP", LK_FAINT);
    lk_label_right(W, base + 4, "5 S", LK_FAINT);
    draw_lozenge((int32_t)LK_W - 16, 64, 12, 40, touche_pub, LK_INK);
    lk_pic_end();
}

/* --- LFO: VIBRATO. A held note's pitch over 5 s: still for DELAY, then the vibrato fading in, growing (GROW), not
 * quite even (as a player's hand); a dot: the vibrato now */
static void draw_vib_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W, mid = 64, prev = mid;
    uint8_t on = pat.v[PR_VIB_ON] && pat.v[PR_VDEPTH];
    lk_hline_dotted(0, W - 1, mid, LK_FAINT);
    uint32_t total = 5000u, rnd = 0x5EED1928u;
    int32_t amp = 6 + pat.v[PR_VDEPTH] * 30 / 100, wob = 0, wob_to = 0;
    uint32_t ph_ = 0;
    int32_t dx = (int32_t)(vib_delay_ms() * (uint32_t)W / total);
    for (int32_t x = 0; x < W; x++) {
        uint32_t t = (uint32_t)x * total / (uint32_t)W;
        if (!(x & 15)) wob_to = (int32_t)(rnd_next(&rnd) & 0x1FFFu) - 4096;
        wob += (wob_to - wob) >> 3;
        ph_ += vib_mhz() * total / (uint32_t)W * 4295u;   /* (a pixel's worth of the cycle) */
        int32_t since = (int32_t)t - (int32_t)vib_delay_ms();
        int32_t fade = since <= 0 ? 0 : since >= 400 ? 256 : since * 256 / 400;
        int32_t grow = since <= 0 ? 0 : since >= 4000 ? 256 : since * 256 / 4000;
        int32_t a = on ? amp * fade / 256 * (256 + pat.v[PR_VGROW] * grow / 100) / 256 : 0;
        a = a * (32768 + wob) / 32768;
        int32_t y = mid - sinq(ph_) * a / 32768;
        if (x) cv_line(x - 1, prev, x, y, on ? LK_INK : LK_DIM);
        prev = y;
    }
    if (dx > 0 && on) { cv_rect(dx, mid + 40, 1, 6, LK_DIM); lk_label(dx + 4, mid + 38, "DELAY", LK_DIM); }
    lk_label(0, 0, on ? "A PLAYER'S HAND" : "VIBRATO OFF", on ? LK_DIM : LK_FAINT);
    int32_t vy = mid - vib_pub * 2;
    if (gate_pub && on) cv_rect(W - 4, clampi(vy, 10, 120) - 2, 5, 5, LK_SIGNAL);
    lk_pic_end();
}

/* --- FX: LES DIFFUSEURS. The four loudspeakers as line drawings, each lit as loud as it is set; the part of it that
 * sounds amber as it sounds: the principal's cone, the resonance's middle spring, the gong, each palme string */
static uint16_t diff_ink(uint8_t v) { return v ? lk_blend(LK_DIM, LK_INK, v * 256 / 100) : LK_FAINT; }
static uint16_t sounding(int32_t e, uint16_t base) { return e > 120 ? lk_blend(base, LK_SIGNAL, clampi(e / 12, 60, 256)) : base; }
static void spring_zig(int32_t x, int32_t y0, int32_t y1, uint16_t c)
{
    int32_t px = x, py = y0;
    for (int32_t y = y0 + 4, k = 0; y <= y1; y += 4, k++) {
        int32_t nx = x + (k & 1 ? 3 : -3);
        if (y == y1 || y + 4 > y1) nx = x;
        cv_line(px, py, nx, y, c);
        px = nx; py = y;
    }
}
static void draw_diff_pic(void)
{
    lk_pic_begin();
    int32_t cw = (int32_t)LK_W / 4, top = 18, bot = 104;
    /* PRINCIPAL */
    int32_t cx = cw / 2;
    uint16_t c = diff_ink(pat.v[PR_DP]);
    cv_rect(cx - 17, top + 10, 1, 66, c); cv_rect(cx + 17, top + 10, 1, 66, c);
    cv_rect(cx - 17, top + 10, 35, 1, c); cv_rect(cx - 17, top + 75, 35, 1, c);
    lk_circle(cx, top + 42, 13, c);
    lk_circle(cx, top + 42, 6, c);
    cv_rect(cx - 1, top + 41, 3, 3, sounding(prin_pub, c));
    /* RESONANCE */
    cx = cw + cw / 2;
    c = diff_ink(pat.v[PR_DR]);
    cv_rect(cx - 17, top + 10, 1, 66, c); cv_rect(cx + 17, top + 10, 1, 66, c);
    cv_rect(cx - 17, top + 10, 35, 1, c); cv_rect(cx - 17, top + 75, 35, 1, c);
    lk_circle(cx, top + 24, 7, c);
    lk_circle(cx, top + 24, 2, c);
    spring_zig(cx - 9, top + 38, top + 70, c);
    spring_zig(cx, top + 38, top + 70, sounding(spring_pub, c));
    spring_zig(cx + 9, top + 38, top + 70, c);
    /* METALLIQUE: the gong on its frame */
    cx = 2 * cw + cw / 2;
    c = diff_ink(pat.v[PR_DM]);
    cv_rect(cx - 22, top + 4, 1, 76, c); cv_rect(cx + 22, top + 4, 1, 76, c); cv_rect(cx - 25, top + 4, 51, 1, c);
    cv_line(cx - 7, top + 4, cx - 5, top + 20, c); cv_line(cx + 7, top + 4, cx + 5, top + 20, c);
    lk_circle(cx, top + 40, 19, c);
    lk_circle(cx, top + 40, 13, c);
    uint16_t g = sounding(gong_pub, c);
    lk_circle(cx, top + 40, 8, g);
    cv_rect(cx - 2, top + 38, 5, 5, g);
    /* PALME: the palm, twelve strings */
    cx = 3 * cw + cw / 2;
    c = diff_ink(pat.v[PR_DPA]);
    int32_t by = top + 80, prevl = 0, prevr = 0, py = 0;
    for (int32_t k = 0; k <= 16; k++) {         /* the outline: a lyre's, wide at the top */
        int32_t y = by - k * 72 / 16, w = 3 + (k * k * 21) / 256 - (k > 13 ? (k - 13) * 3 : 0);
        if (k) { cv_line(cx - prevl, py, cx - w, y, c); cv_line(cx + prevr, py, cx + w, y, c); }
        prevl = prevr = w; py = y;
    }
    cv_line(cx - prevl, py, cx + prevr, py, c);
    for (uint32_t k = 0; k < NSTR; k++) {
        int32_t xt = cx - 18 + (int32_t)k * 36 / 11, xb = cx - 3 + (int32_t)k * 6 / 11;
        cv_line(xb, by - 3, xt, top + 12, sounding(str_pub[k], c == LK_FAINT ? LK_FAINT : LK_DIM));
    }
    /* their levels, hairlines under them */
    static const uint8_t lv[4] = {PR_DP, PR_DR, PR_DM, PR_DPA};
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t x = (int32_t)i * cw + 4, w = cw - 8;
        cv_rect(x, bot + 8, w, 1, LK_FAINT);
        cv_rect(x, bot + 8, w * pat.v[lv[i]] / 100, 1, pat.v[lv[i]] ? LK_INK : LK_FAINT);
    }
    static const char *const ab[4] = {"A", "B", "C", "D"};   /* (the drawer named them so) */
    for (uint32_t i = 0; i < 4u; i++) lk_label((int32_t)i * cw + cw / 2 - 3, bot + 12, ab[i], pat.v[lv[i]] ? LK_DIM : LK_FAINT);
    lk_pic_end();
}

/* --- ARP: the held notes as steps, the one sounding amber */
static void draw_arp_pic(void)
{
    lk_pic_begin();
    uint32_t n = held_n, oct = pat.v[PR_ARP_OCT], len = n * oct;
    if (!pat.v[PR_ARP_ON]) lk_label(0, 56, "ARP AGAIN: START IT, THEN HOLD KEYS", LK_DIM);
    else if (!n) lk_label(0, 56, "HOLD SOME KEYS", LK_DIM);
    else {
        if (len > 24u) len = 24u;
        int32_t cw = (int32_t)LK_W / (int32_t)len;
        if (cw > 24) cw = 24;
        int32_t lo = 999, hi = -999;
        for (uint32_t i = 0; i < n; i++) { if (held_note[i] < lo) lo = held_note[i]; if (held_note[i] > hi) hi = held_note[i]; }
        hi += 12 * ((int32_t)oct - 1);
        uint8_t srt[HELD_MAX];
        for (uint32_t i = 0; i < n; i++) srt[i] = held_note[i];
        if (pat.v[PR_ARP_PAT] != AP_ORDER)
            for (uint32_t i = 1; i < n; i++) { uint8_t t = srt[i]; int32_t j = (int32_t)i - 1; while (j >= 0 && srt[j] > t) { srt[j + 1] = srt[j]; j--; } srt[j + 1] = t; }
        for (uint32_t i = 0; i < len; i++) {
            int32_t note = srt[i % n] + 12 * (int32_t)(i / n);
            int32_t y = (int32_t)LK_PIC_H - 12 - (note - lo) * ((int32_t)LK_PIC_H - 32) / (hi - lo ? hi - lo : 1);
            uint8_t cur = arp_step_pub == (int32_t)i;
            cv_rect((int32_t)i * cw + 2, y, cw - 4, 3, cur ? LK_SIGNAL : LK_INK);
        }
    }
    lk_pic_end();
}

/* --- SEQ: the steps on top, the motion lanes under them */
static void draw_seq_pic(void)
{
    lk_pic_begin();
    int32_t ntop = 4, nh = 52, W = (int32_t)LK_W;
    if (!seq.n) {
        lk_label(0, 4, rec_on ? "PLAY NOTES, ONE BY ONE" : "NOTES: REC, THEN KEYS", rec_on ? LK_SIGNAL : LK_DIM);
        if (!lanes_used()) lk_label(0, 18, "MOTION: PLAY, REC, TURN KNOBS", LK_DIM);
    } else {
        int32_t lo = 127, hi = 0;
        for (uint32_t i = 0; i < seq.n; i++) if (seq.note[i]) { if (seq.note[i] < lo) lo = seq.note[i]; if (seq.note[i] > hi) hi = seq.note[i]; }
        uint32_t shown = (seq.n + 7u) & ~7u;
        int32_t cw = W / (int32_t)shown;
        for (uint32_t i = 0; i < shown; i++) {
            int32_t x = (int32_t)i * cw;
            uint8_t cur = seq_step_pub == (int32_t)i;
            if (i >= seq.n) { cv_rect(x + 1, ntop + nh - 2, cw - 2, 1, LK_FAINT); continue; }
            if (!seq.note[i]) { cv_rect(x + 1, ntop + nh - 2, cw - 2, 1, cur ? LK_SIGNAL : LK_DIM); continue; }
            int32_t y = ntop + nh - 6 - (seq.note[i] - lo) * (nh - 10) / (hi - lo ? hi - lo : 1);
            cv_rect(x + 1, y, cw - 2, 3, cur ? LK_SIGNAL : LK_INK);
        }
    }
    int32_t ly = 70, lh = 54;
    cv_rect(0, ly - 4, W, 1, LK_FAINT);
    for (uint32_t i = 0; i < LANES; i++) {
        if (lane[i].id == 0xFF) continue;
        const pdef_t *d = &pdef[lane[i].id];
        int32_t span = d->hi - d->lo ? d->hi - d->lo : 1, prev = 0;
        uint16_t c = lane[i].suspended ? LK_DIM : i == writing ? LK_SIGNAL : LK_INK;
        for (int32_t x = 0; x < W; x++) {
            uint32_t k = (uint32_t)x * PTS / (uint32_t)W;
            int32_t y = ly + lh - 1 - (lane[i].pt[k] - d->lo) * (lh - 2) / span;
            if (x) cv_line(x - 1, prev, x, y, c);
            prev = y;
        }
        lk_label(0, ly + (int32_t)i * 11, param_label(lane[i].id), LK_DIM);
    }
    int32_t pos = motion_pos();
    if (pos >= 0 && lanes_used()) cv_rect(pos * W / (int32_t)(PTS * 256u), ly, 1, lh, LK_SIGNAL);
    lk_pic_end();
}

static void draw_seq_cells(void)
{
    char v[16];
    lk_cell(0, "RATE", seq_rate_names[seqset.rate % 3u], -1, 0, 0);
    fmt(v, seqset.gate, "%");
    lk_cell(1, "GATE", v, seqset.gate * 256 / 100, 0, 0);
    fmt(v, seq.n, seq.n == 1u ? " STEP" : " STEPS");
    lk_cell(2, "LENGTH", seq.n ? v : "NONE", seq.n ? (int32_t)(seq.n * 256u / SEQ_MAX) : -1, 0, !seq.n);
    lk_cell(3, "MOTION", motion_names[seqset.motion % MOTION_SPEEDS], -1, 0, !lanes_used());
}

/* --- GLO: the twelve notes in a row from the key, the key amber, the scale's notes white; under them the magnets */
static void draw_glo_pic(void)
{
    lk_pic_begin();
    cv_text(0, 6, &LK_BIG, pc_names[set.key % 12u], LK_SIGNAL, LK_BG);
    lk_label(48, 10, set.snap ? scales[scale_now.scale].name : "SCALE OFF", set.snap ? LK_INK : LK_DIM);
    lk_label(48, 22, set.snap ? "THE KEYS SNAP TO IT" : "THE KEYS AS THEY ARE", LK_DIM);
    int32_t cw = (int32_t)LK_W / 12, y = 56, h = 36;
    for (uint32_t i = 0; i < 12u; i++) {
        uint32_t pc = (set.key + i) % 12u;
        int32_t x = (int32_t)i * cw;
        uint8_t in = set.snap && scale_contains((uint8_t)pc), root = i == 0;
        uint16_t c = root ? LK_SIGNAL : in ? LK_INK : LK_FAINT;
        if (in || root) cv_rect(x + 2, y, cw - 4, h, c);
        else { cv_rect(x + 2, y, cw - 4, 1, c); cv_rect(x + 2, y + h - 1, cw - 4, 1, c); cv_rect(x + 2, y, 1, h, c); cv_rect(x + cw - 3, y, 1, h, c); }
        lk_label(x + 2, y + h + 4, pc_names[pc], root ? LK_SIGNAL : in ? LK_INK : LK_DIM);
        if (pat.v[PR_AIMANT] && (in || !set.snap || root)) {   /* the magnets: small bars under the notes they pull to */
            int32_t mh = 1 + pat.v[PR_AIMANT] * 6 / 100;
            cv_rect(x + cw / 2 - 3, y + h + 18, 6, mh, LK_GREY);
        }
    }
    lk_pic_end();
}

static void draw_glo_cells(void)
{
    char v[24];
    if (glo_page2) {
        fmt(v, (int32_t)bpm_now(), clk_ext() ? " MIDI" : " BPM");
        lk_cell(0, "TEMPO", v, (int32_t)(set.tempo - 40u) * 256 / 200, 0, 0);
        put_str(put_num(v, set.concert, 1), " CENTS");
        lk_cell(1, "CONCERT", set.concert ? v : "A = 440", (set.concert + 50) * 256 / 100, set.concert != 0, 0);
        if (set.ch) fmt(v, set.ch, "");
        lk_cell(2, "MIDI CH", set.ch ? v : "OMNI", -1, 0, 0);
        lk_cell(3, "SYNC", set.sync_int ? "INTERNAL" : "AUTO", -1, 0, 0);
        return;
    }
    lk_cell(0, "KEY", pc_names[set.key % 12u], -1, 0, 0);
    lk_cell(1, "SCALE", scales[scale_now.scale].name, -1, 0, !set.snap);
    lk_cell(2, "SCALE", set.snap ? "ON" : "OFF", -1, 0, !set.snap);
    param_cell(3, PR_AIMANT, 0);
}

/* ------------------------------------------------------------------------------------- knobs and keys */
static int32_t step_clamp(int32_t v, int32_t d, int32_t lo, int32_t hi)
{
    v += d;
    return v < lo ? lo : v > hi ? hi : v;
}

static void param_turn(uint8_t id, int32_t d)   /* a knob on a setting of the sound: the motion lanes hear it */
{
    if (!d) return;
    if (id == PR_RING) { ring_cents = step_clamp(ring_cents, d * 5, -200, 200); ring_at = fm1_ms; return; }
    if (id >= NPARAM) return;
    uint8_t before = pat.v[id];
    pat.v[id] = (uint8_t)step_clamp(before, d * pdef[id].step, pdef[id].lo, pdef[id].hi);
    if (id == PR_VDEPTH && d > 0) pat.v[PR_VIB_ON] = 1;
    motion_touch(id, before);
}

static int32_t knob_param(uint8_t page, uint32_t k)   /* the setting a knob turns on a page (-1: not a sound's) */
{
    static const uint8_t home[4] = {PR_MODE, PR_GLISS, PR_RING, PR_VDEPTH};
    static const uint8_t tir[2][4] = {{PR_O, PR_C, PR_G, PR_N}, {PR_8, PR_PG, PR_S, PR_TRANS}};
    static const uint8_t tou[4] = {PR_OPEN, PR_FULL, PR_FADE, PR_TMODE};
    static const uint8_t vib[4] = {PR_VDEPTH, PR_VRATE, PR_VDELAY, PR_VGROW};
    static const uint8_t dif[2][4] = {{PR_DP, PR_DR, PR_DM, PR_DPA}, {PR_SPRING, PR_GONG, PR_CORDES, PR_ACCORD}};
    switch (page) {
    case P_HOME: return home[k & 3u];
    case P_EDIT: return tir[tsel & 1u][k & 3u];
    case P_ENV: return tou[k & 3u];
    case P_LFO: return vib[k & 3u];
    case P_FX: return dif[fsel & 1u][k & 3u];
    case P_ARP: return (int32_t)(PR_ARP_PAT + k);
    case P_GLO: return !glo_page2 && k == 3u ? (int32_t)PR_AIMANT : -1;
    default: return -1;
    }
}

static void edit_page(uint8_t page, const int32_t s[4])
{
    for (uint32_t k = 0; k < 4u; k++) {
        if (!s[k]) continue;
        int32_t id = knob_param(page, k);
        if (id >= 0) { param_turn((uint8_t)id, s[k]); continue; }
        if (page == P_SEQ) {
            if (k == 0) seqset.rate = (uint8_t)step_clamp(seqset.rate, s[k], 0, 2);
            if (k == 1) seqset.gate = (uint8_t)step_clamp(seqset.gate, s[k] * 5, 5, 100);
            if (k == 2 && seq.n) seq.n = (uint8_t)step_clamp(seq.n, s[k], 1, SEQ_MAX);
            if (k == 3) seqset.motion = (uint8_t)step_clamp(seqset.motion, s[k], 0, MOTION_SPEEDS - 1);
        } else if (page == P_GLO && glo_page2) {
            if (k == 0) { set.tempo = (uint8_t)step_clamp(set.tempo, s[k], 40, 240); clk_tempo = set.tempo; }
            if (k == 1) { set.concert = (int8_t)step_clamp(set.concert, s[k], -50, 50); held_publish(); }
            if (k == 2) { set.ch = (uint8_t)step_clamp(set.ch, s[k], 0, 16); midi_ch = set.ch; }
            if (k == 3) { set.sync_int = s[k] > 0; clock_set_sync(set.sync_int); }
        } else if (page == P_GLO) {
            if (k == 0) set.key = (uint8_t)((set.key + 120 + s[k]) % 12);
            if (k == 1) set.scale = (uint8_t)(((int32_t)set.scale + (int32_t)SCALE_COUNT * 4 + s[k]) % (int32_t)SCALE_COUNT);
            if (k == 2) set.snap = s[k] > 0;
            scale_apply();
            held_publish();
        }
    }
}

static uint8_t button_page(uint32_t button)
{
    switch (button) {
    case BTN_HOME: return P_HOME;
    case BTN_FX: return P_FX;
    case BTN_EDIT: return P_EDIT;
    case BTN_ENV: return P_ENV;
    case BTN_LFO: return P_LFO;
    case BTN_ARP: return P_ARP;
    case BTN_SEQ: return P_SEQ;
    case BTN_GLO: return P_GLO;
    default: return 0xFF;
    }
}

/* the header: each page its number, its name (French where the Ondes is); amber while something is being made */
static uint32_t page_number(uint8_t page)
{
    switch (page) {
    case P_HOME: return 1;
    case P_EDIT: return 2u + tsel;
    case P_ENV: return 4;
    case P_LFO: return 5;
    case P_FX: return 6u + fsel;
    case P_ARP: return 8;
    case P_SEQ: return 9;
    default: return glo_page2 ? 11u : 10u;
    }
}
static const char *page_name(uint8_t page)
{
    switch (page) {
    case P_HOME: return pat.v[PR_MODE] == RM_RUBAN ? "LE RUBAN" : "LE CLAVIER";
    case P_EDIT: return tsel ? "LE TIROIR 2" : "LE TIROIR";
    case P_ENV: return "LA TOUCHE";
    case P_FX: return fsel ? "DIFFUSEURS 2" : "LES DIFFUSEURS";
    case P_LFO: return pat.v[PR_VIB_ON] ? "VIBRATO" : "VIBRATO OFF";
    case P_ARP: return !pat.v[PR_ARP_ON] ? "ARP OFF" : pat.v[PR_ARP_LATCH] ? "ARP LATCH" : "ARP ON";
    case P_SEQ: return rec_on ? "SEQ REC" : clk_run ? "SEQ PLAY" : "SEQ";
    default: return glo_page2 ? "GLOBAL 2" : "GLOBAL";
    }
}
static uint8_t page_hot(uint8_t page) { return page == P_SEQ && rec_on; }

static void draw_hint(uint8_t page)
{
    static char b[40];
    switch (page) {
    case P_HOME:
        if (holding()) { lk_footer(pat.v[PR_ARP_ON] ? "LATCH  SEL: LET GO" : "HOLD: LA TOUCHE STAYS DOWN", LK_SIGNAL); return; }
        preset_name(preset, b);
        lk_footer(b, LK_DIM);
        return;
    case P_EDIT: lk_footer(tsel ? "EDIT: O C G N" : "EDIT: 8 G S, TRANSPOS.", LK_DIM); return;
    case P_ENV: lk_footer("SELECT KNOB: OUVERTURE", LK_DIM); return;
    case P_FX:
        if (!pat.v[PR_DP] && !pat.v[PR_DR] && !pat.v[PR_DM] && !pat.v[PR_DPA]) { lk_footer("NO DIFFUSEUR ON: SILENCE", LK_SIGNAL); return; }
        lk_footer(fsel ? "FX: THE LEVELS" : "FX: SPRING, GONG, CORDES", LK_DIM);
        return;
    case P_LFO: lk_footer("LFO AGAIN: ON / OFF", LK_DIM); return;
    case P_ARP: lk_footer(pat.v[PR_ARP_LATCH] ? "SEL: LATCH OFF" : "ARP AGAIN: ON / OFF   SEL: LATCH", LK_DIM); return;
    case P_SEQ:
        lk_footer(rec_on ? (clk_run ? "TURN KNOBS: MOTION" : "REC: DONE   SEL: A REST") :
                  seq.n || lanes_used() ? "PLAY, THEN REC: KNOBS" : "REC: RECORD NOTES", rec_on ? LK_SIGNAL : LK_DIM);
        return;
    default: lk_footer(glo_page2 ? "GLO: KEY AND SCALE" : "KEYS: THE KEY   GLO: PAGE 2", LK_DIM); return;
    }
}

#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
static uint32_t page_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(tsel); MIX(fsel); MIX(set.key); MIX(set.scale); MIX(set.snap); MIX(set.concert); MIX(set.octave);
    for (uint32_t i = 0; i < NPARAM; i++) MIX(pat.v[i]);
    switch (page) {
    case P_HOME:
        MIX(trail_w); MIX(fm1_in.notes); MIX(pitch_pub >> 4); MIX(target_pub >> 4); MIX(touche_pub > 300);
        MIX(touche_pub >> 11);
        break;
    case P_EDIT: MIX(tiroir_offset(fm1_ms)); MIX(touche_pub >> 10); break;
    case P_ENV: MIX(touche_pub >> 10); break;
    case P_LFO: MIX(gate_pub); MIX(vib_pub >> 3); break;
    case P_FX:
        MIX(prin_pub >> 10); MIX(spring_pub >> 10); MIX(gong_pub >> 10);
        for (uint32_t k = 0; k < NSTR; k++) MIX(str_pub[k] >> 10);
        break;
    case P_ARP: MIX(held_seq); MIX(arp_step_pub); break;
    case P_SEQ:
        MIX(seq.n); MIX(seq_step_pub); MIX(rec_on); MIX(writing); for (uint32_t i = 0; i < seq.n; i++) MIX(seq.note[i]);
        MIX(motion_pos() >> 8);
        for (uint32_t i = 0; i < LANES; i++) { MIX(lane[i].id); MIX(lane[i].suspended); if (lane[i].id != 0xFF) for (uint32_t k = 0; k < PTS; k++) MIX(lane[i].pt[k]); }
        break;
    default: break;
    }
    return h;
}

static uint32_t row_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(glo_page2); MIX(tsel); MIX(fsel); MIX(set.key); MIX(set.concert); MIX(set.scale); MIX(set.snap);
    for (uint32_t i = 0; i < NPARAM; i++) MIX(pat.v[i]);
    if (page == P_HOME) MIX(ring_cents);
    if (page == P_SEQ) { MIX(seqset.rate); MIX(seqset.gate); MIX(seq.n); MIX(seqset.motion); MIX(lanes_used()); }
    if (page == P_GLO) { MIX(set.tempo); MIX(set.ch); MIX(set.sync_int); MIX(bpm_now()); MIX(clk_ext()); }
    return h;
}
#undef MIX

static void draw_page(uint8_t page, uint8_t whole)
{
    switch (page) {
    case P_HOME: draw_home_pic(); break;
    case P_FX: draw_diff_pic(); break;
    case P_EDIT: draw_tiroir_pic(); break;
    case P_ENV: draw_touche_pic(); break;
    case P_LFO: draw_vib_pic(); break;
    case P_ARP: draw_arp_pic(); break;
    case P_SEQ: draw_seq_pic(); break;
    default: draw_glo_pic(); break;
    }
    if (!whole) return;
    if (page == P_SEQ) { draw_seq_cells(); return; }
    if (page == P_GLO) { draw_glo_cells(); return; }
    for (uint32_t k = 0; k < 4u; k++) {
        int32_t id = knob_param(page, k);
        if (id >= 0) param_cell(k, (uint8_t)id, 0);
    }
}

static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

/* ----------------------------------------------------------------------------------------------- the loop */
#define NBTN 18u
static void app_main(void)
{
    uint32_t held_since[NBTN] = {0};
    uint32_t long_done = 0, was_on_page = 0;
    uint8_t page = P_HOME, drawn_page = 0xFF;
    uint32_t prev_keys = 0, drawn_state = 0, drawn_rows = 0, drawn_footer = ~0u, title_state = ~0u;
    static char msg[48];
#if !BOARD_SMK37
    uint8_t battery_drawn = UINT8_MAX;
#endif

    pdef_init();
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set.ver = SET_VER; set.ch = 0; set.sync_int = 0; set.tempo = 120; set.key = 0; set.scale = SCALE_DEFAULT;
        set.snap = 0; set.octave = 0; set.concert = 0;
    }
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    if (set.key > 11u) set.key = 0;
    if (set.scale >= SCALE_COUNT) set.scale = SCALE_DEFAULT;
    if (set.octave < -2 || set.octave > 2) set.octave = 0;
    if (set.concert < -50 || set.concert > 50) set.concert = 0;
    set.sync_int &= 1u;
    set.snap &= 1u;
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    scale_apply();
    presets_init();
    preset_load(0);
    sound_publish();

    draw_boot_logo();
    uint32_t boot_started = fm1_ms;
    for (;;) {
        if (mirror_poll()) drawn_page = 0xFF;
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        uint32_t now = fm1_ms, rel;
        uint32_t b = fm1_input_edges(&rel);
        uint32_t held_b = fm1_in.buttons;

        /* ---- buttons: pages on press; holds; taps on release */
        for (uint32_t i = 0; i < NBTN; i++) {
            uint32_t bit = 1u << i;
            if (b & bit) {
                held_since[i] = now;
                long_done &= ~bit;
                uint8_t to = button_page(i);
                if (to != 0xFF) {
                    if (page == to) was_on_page |= bit; else was_on_page &= ~bit;
                    if (to == P_EDIT && page != P_EDIT) tiroir_at = now;   /* (the drawer opens) */
                    page = to;
                }
                if (i == BTN_OCT_DOWN || i == BTN_OCT_UP) {
                    set.octave = (int8_t)step_clamp(set.octave, i == BTN_OCT_UP ? 1 : -1, -2, 2);
                    char *p = put_str(msg, "KEYS: OCTAVE ");
                    if (set.octave) put_num(p, set.octave, 1); else put_str(p, "0");
                    say(msg);
                }
            }
            if ((held_b & bit) && !(long_done & bit) && now - held_since[i] >= LONG_MS && !(b & bit)) {
                if (i == BTN_SEQ && page == P_SEQ) { long_done |= bit; seq.n = 0; say("SEQ NOTES CLEARED"); }
                if (i == BTN_REC) { long_done |= bit; motion_clear(); say("MOTION CLEARED"); }
                if (i == BTN_ARP) {
                    long_done |= bit;
                    if (!pat.v[PR_ARP_ON]) { all_off(); pat.v[PR_ARP_ON] = 1; }
                    hold_set(!pat.v[PR_ARP_LATCH]);
                }
            }
            if ((rel & bit) && !(long_done & bit)) {
                if (i == BTN_EDIT && (was_on_page & bit)) { tsel = (uint8_t)!tsel; tiroir_at = now; }
                if (i == BTN_FX && (was_on_page & bit)) fsel = (uint8_t)!fsel;
                if (i == BTN_GLO && (was_on_page & bit)) glo_page2 = !glo_page2;
                if (i == BTN_LFO && (was_on_page & bit)) { pat.v[PR_VIB_ON] = !pat.v[PR_VIB_ON]; say(pat.v[PR_VIB_ON] ? "VIBRATO ON" : "VIBRATO OFF"); }
                if (i == BTN_ARP && (was_on_page & bit)) {
                    all_off();
                    pat.v[PR_ARP_ON] = !pat.v[PR_ARP_ON];
                    if (!pat.v[PR_ARP_ON]) pat.v[PR_ARP_LATCH] = 0;
                    say(pat.v[PR_ARP_ON] ? "ARP ON" : "ARP OFF");
                }
                if (i == BTN_PLAY) clock_toggle();
                if (i == BTN_REC) {
                    rec_on = !rec_on;
                    rec_fresh = rec_on && !clk_run;
                    if (rec_on) page = P_SEQ;
                    say(rec_on ? (clk_run ? "REC: TURN KNOBS, PLAY KEYS" : "REC: PLAY THE NOTES") : "RECORDED");
                }
                if (i == BTN_SEL) {
                    if (rec_on && !clk_run) { seq_record(0); say("A REST"); }
                    else hold_set(!holding());
                }
            }
        }
        if (b & (1u << BTN_SAVE)) {             /* SAVE: the sound into a USER slot, and the settings */
            uint8_t slot = preset >= FACTORY ? preset : last_user;
            store.user[slot - FACTORY] = pat;
            store.magic = PRESET_MAGIC;
            note_send(2, 0, 0, 0);
            int ok = blob_save(PRESET_BLOB, &store, sizeof store) >= 0;
            settings_save(&set, sizeof set);
            preset = last_user = slot;
            char *p = put_str(msg, ok ? "SAVED TO " : "COULD NOT SAVE ");
            preset_name(slot, p);
            say(msg);
        }

        /* ---- encoders: SELECT the touche's OUVERTURE; ALGORITHM a registration; PRESETS a sound */
        int32_t e = fm1_enc_take(ENC_SELECT);
        if (e) {
            param_turn(PR_OPEN, e);
            char *p = put_str(msg, "OUVERTURE ");
            fmt_ms(p, open_ms());
            say(msg);
        }
        e = fm1_enc_take(ENC_ALGORITHM);
        if (e) {
            reg_ix = (uint8_t)step_clamp(reg_ix, e, 0, (int32_t)REGS - 1);
            static const uint8_t pid[STOPS] = {PR_O, PR_C, PR_G, PR_N, PR_8, PR_PG, PR_S};
            for (uint32_t i = 0; i < STOPS; i++) { uint8_t before = pat.v[pid[i]]; pat.v[pid[i]] = regs[reg_ix].lv[i]; if (before != pat.v[pid[i]]) motion_touch(pid[i], before); }
            put_str(put_str(msg, "TIROIR: "), regs[reg_ix].name);
            say(msg);
        }
        e = fm1_enc_take(ENC_PRESETS);
        if (e) {
            all_off();
            preset_load((uint8_t)step_clamp(preset, e, 0, FACTORY + USERS - 1));
            preset_name(preset, msg);
            say(msg);
        }
        int32_t steps[4];
        for (uint32_t k = 0; k < 4; k++) steps[k] = fm1_enc_take(ENC_KNOB1 + k);
        if (steps[0] || steps[1] || steps[2] || steps[3]) edit_page(page, steps);

        /* ---- the keys (GLO: the key) */
        uint32_t keys = fm1_in.notes, down = keys & ~prev_keys, up = prev_keys & ~keys;
        prev_keys = keys;
        for (uint32_t k = 0; k < 27u; k++) {
            int32_t note = lowest_note() + (int32_t)k;
            if (up >> k & 1u) play(0, (uint8_t)note);
            if (down >> k & 1u) {
                if (page == P_GLO) { glo_key((uint8_t)note); say(say_glo_key()); }
                else play(1, (uint8_t)note);
            }
        }

        midi_poll(0);
        motion_poll(now);
        ring_poll(now);
        trail_poll(now);
        sound_publish();
        if (message && now - message_at > 1500u) message = 0;

        /* ---- LEDs: the keys held lit; with SCALE ON the scale's notes glow. SEL: lit while HOLD is on */
        for (uint32_t k = 0; k < 27u; k++) {
            int32_t n = lowest_note() + (int32_t)k, pc = (n + 1200) % 12;
            fm1_led_key(KEY_LED(k), keys >> k & 1u);
            fm1_led_key_glow(KEY_LED(k), set.snap ? scale_contains((uint8_t)pc) : pc == set.key % 12u);
        }
        static uint32_t beat_seen, beat_t;
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = now; }
        fm1_led_key(BTN_FX, page == P_FX);
        fm1_led_key_glow(BTN_FX, pat.v[PR_DR] || pat.v[PR_DM] || pat.v[PR_DPA]);
        fm1_led_key(BTN_SEL, holding());
        fm1_led_key(BTN_OCT_UP, set.octave > 0);
        fm1_led_key(BTN_OCT_DOWN, set.octave < 0);
        fm1_led_key(BTN_PLAY, clk_run && now - beat_t > 90u);
        fm1_led_key(BTN_REC, rec_on && (now / 300u) % 2u == 0);
        fm1_led_key_glow(BTN_REC, lanes_used() != 0);
        fm1_led_key(BTN_HOME, page == P_HOME || lim_pub < 26000);
        fm1_led_key(BTN_SEQ, page == P_SEQ);
        fm1_led_key_glow(BTN_SEQ, seq.n != 0);
        fm1_led_key(BTN_EDIT, page == P_EDIT);
        fm1_led_key(BTN_ENV, page == P_ENV);
        fm1_led_key_glow(BTN_ENV, touche_pub > 300);
        fm1_led_key(BTN_LFO, page == P_LFO);
        fm1_led_key_glow(BTN_LFO, pat.v[PR_VIB_ON] && pat.v[PR_VDEPTH]);
        fm1_led_key(BTN_ARP, page == P_ARP);
        fm1_led_key_glow(BTN_ARP, pat.v[PR_ARP_ON]);
        fm1_led_key(BTN_GLO, page == P_GLO);
        fm1_led_key(BTN_SAVE, message && message == msg && now - message_at < 1500u && preset >= FACTORY);

        /* ---- the screen */
        if (drawn_page == 0xFF && now - boot_started < BOOT_LOGO_MS && !b && !keys) continue;
        idle_ok = 1;
        uint8_t whole = page != drawn_page;
        if (whole) {
            lk_frame();
            drawn_page = page;
            drawn_footer = title_state = ~0u;
#if !BOARD_SMK37
            battery_drawn = UINT8_MAX - 1u;
#endif
        }
        uint32_t ts = page_number(page) * 2654435761u ^ (uint32_t)page_hot(page) << 30;
        for (const char *c = page_name(page); *c; c++) ts = (ts ^ (uint8_t)*c) * 16777619u;
        if (ts != title_state) {
            lk_header(page_number(page), page_name(page), page_hot(page));
            title_state = ts;
        }
        uint32_t ps = page_state(page), rs = row_state(page);
        if (whole || ps != drawn_state || rs != drawn_rows) {
            draw_page(page, whole || rs != drawn_rows);
            drawn_state = ps;
            drawn_rows = rs;
        }
        uint32_t fs = (uint32_t)(uintptr_t)message ^ message_at * 31u ^ (uint32_t)page << 3 ^ (uint32_t)pat.v[PR_ARP_ON] << 9 ^
                      (uint32_t)rec_on << 10 ^ (uint32_t)tsel << 11 ^ (uint32_t)fsel << 12 ^ (uint32_t)glo_page2 << 14 ^
                      (uint32_t)holding() << 15 ^ (uint32_t)clk_run << 16 ^ (uint32_t)(seq.n != 0) << 17 ^ lanes_used() << 18 ^
                      (uint32_t)pat.v[PR_ARP_LATCH] << 21 ^ (uint32_t)preset << 22 ^
                      (uint32_t)(!pat.v[PR_DP] && !pat.v[PR_DR] && !pat.v[PR_DM] && !pat.v[PR_DPA]) << 27;
        if (fs != drawn_footer) {
            if (message) lk_footer(message, LK_INK); else draw_hint(page);
            drawn_footer = fs;
        }
#if !BOARD_SMK37
        uint8_t battery_level = read_battery_level(now);
        if (battery_drawn != battery_level) { lk_battery(battery_level); battery_drawn = battery_level; }
#endif
        idle_ok = 0;
    }
}
