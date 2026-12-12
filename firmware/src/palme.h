/* SPDX-License-Identifier: GPL-3.0-only */
/* PALME's sound: the Ondes Martenot, after Maurice Martenot's instrument of 1928. Everything here runs in the audio
 * interrupt (or is set up for it by the main loop).
 *
 *   ONE VOICE     the Ondes sings one note at a time. Its pitch is a ring on a wire: it slides to where you send it.
 *                 CLAVIER: the keys play notes, as the Ondes' keyboard does (GLISS: a portamento, 0 = none); RUBAN:
 *                 the keys only say where the ring goes, and it always slides there (from wherever it stood), legato.
 *                 Hold several keys and let go of one: the ring slides back to the one held before.
 *   THE TIROIR    the drawer's timbres, added together like organ stops, each with its level:
 *                 O onde (a sine), C creux (a triangle with its peaks cut: hollow, a clarinet up high), G gambe (a
 *                 rounded square: the strings), N nasillard (a sine bent by itself: nasal), 8 octaviant (the octave
 *                 reinforced: a full-wave rectified sine), g petite gambe (a softer gambe), S souffle (pink noise:
 *                 breath). TRANSPOS.: the drawer's transposition buttons, one held for good (a quarter tone, a fifth..)
 *   THE TOUCHE    the touche d'intensite, the glass key that makes the sound: here AUTO, an automatic swell a note:
 *                 it opens in OUVERTURE (the SELECT knob turns it from any page) to PLEIN, and fades in ETEINTE when the
 *                 keys are let go. PERC: the wire struck: the sound falls away even while the key is held. A MIDI
 *                 expression pedal (CC 11, or a breath controller, CC 2) rides it too, as a foot on the touche would.
 *   THE VIBRATO   a player's: it waits (DELAY) after a note starts, then fades in, never quite even in speed or depth;
 *                 GROW deepens it the longer a note is held; it eases off while the ring slides.
 *   THE AIMANT    magnets under the wire (GLO): the ring leans toward the notes of the scale (or of the twelve).
 *   THE DIFFUSEURS the Ondes' four loudspeakers, played together, each with its level:
 *                 PRINCIPAL the plain one; RESONANCE springs in a cabinet (a spring reverb: a chain of allpasses that
 *                 smears the high notes as a spring does, then a small reverb, SPRING its size); METALLIQUE a gong for
 *                 a cone (six of its modes, tuned by GONG, ring with what is played: a metallic halo); PALME twelve
 *                 strings tuned to the twelve notes of an octave, CORDES how long they ring, ACCORD tuned chromatic or
 *                 to the scale: they sing back what you play when it is in tune with them.
 *   THE LIMITER   last: a DC blocker, a peak limiter, a soft ceiling.
 *
 * Every number is an integer (no FPU): pitches in 1/256 semitone (Q8), levels Q15 (32768 = 1.0). The control rate is
 * a block of 16 frames; the voice and the diffuseurs run at the full 44.1 kHz. */
#include "palme_tables.h"

static int32_t bend_q12(void);                  /* (MIDI pitch bend: kit_midi.h) */
#define SUB 16u
#define Q15 32767
#define QUARTER_TURN 0x40000000u
#define BLOCKS_A_S 2756u                        /* (44100 / 16) */

#ifdef DINGHY_HOST
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif

static inline int32_t sinq(uint32_t ph)         /* 2^32 a cycle -> -32767..32767 */
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = sine1k[i], b = sine1k[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 16);
}
static inline int32_t cosq(uint32_t ph) { return sinq(ph + QUARTER_TURN); }
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
static inline int32_t softq(int32_t v)          /* tanh-like, Q15 in (+-4.0 = +-131072) -> Q15 out (+-32767) */
{
    v = clampi(v, -131072, 131071) + 131072;
    uint32_t i = (uint32_t)v >> 8, f = (uint32_t)v & 255u;
    int32_t a = soft_tab[i], b = soft_tab[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 8);
}
static uint32_t rnd_next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 16; }   /* 0..65535 */

static uint32_t pitch_inc(int32_t p)            /* a pitch (Q8 semitones) -> the phase step a 44.1 kHz frame */
{
    p = clampi(p, 0, 135 * 256);
    uint32_t oct = (uint32_t)p / 3072u, r = (uint32_t)p - oct * 3072u, i = r >> 2, f = r & 3u;
    uint32_t a = exp2_q30[i], ratio = a + (((exp2_q30[i + 1u] - a) * f) >> 2);
    return (uint32_t)(((uint64_t)INC_NOTE0 * ratio) >> 30) << oct;
}
static uint32_t pitch_hz_q8(int32_t p)          /* a pitch -> Hz (Q8) */
{
    p = clampi(p, 0, 127 * 256 + 255);
    uint32_t n = (uint32_t)p >> 8, f = (uint32_t)p & 255u;
    return (uint32_t)(((uint64_t)hz_q8[n] * exp2_q30[f >> 2]) >> 30);
}

/* ============================================================================ the main loop's settings (published) */
enum { RM_CLAVIER, RM_RUBAN, RUBAN_MODES };
static const char *const ruban_names[RUBAN_MODES] = {"CLAVIER", "RUBAN"};
enum { TM_AUTO, TM_PERC, TOUCHE_MODES };
static const char *const touche_names[TOUCHE_MODES] = {"AUTO", "PERC"};
enum { S_O, S_C, S_G, S_N, S_8, S_PG, S_S, STOPS };
static const char *const stop_letters[STOPS] = {"O", "C", "G", "N", "8", "g", "S"};
static const char *const stop_names[STOPS] = {"ONDE", "CREUX", "GAMBE", "NASILLARD", "OCTAVIANT", "PETITE GAMBE",
                                              "SOUFFLE"};
enum { D_PRINCIPAL, D_RESONANCE, D_METAL, D_PALME, DIFFS };
#define NSTR 12u                                /* the palme's strings */

static volatile int32_t stop_q15[STOPS];
static volatile int32_t stop_norm_q15 = Q15;   /* (more stops: each a little less, as the drawer's mixer) */
static volatile uint32_t ruban_mode;
static volatile uint32_t gliss_blocks;          /* GLISS: how long the ring takes to get where it goes (blocks; 0: at once) */
static volatile int32_t ring_q8;                /* RING: the knob's nudge (Q8 semitones; it springs back: dinghy.c) */
static volatile int32_t transpose_q8;           /* TRANSPOS. */
static volatile uint32_t t_open_blocks = 300;   /* OUVERTURE: how long the touche takes to open (blocks) */
static volatile int32_t t_full_q15 = 26000;     /* PLEIN */
static volatile int32_t t_fade = 16000000;      /* ETEINTE: the fall a block (Q24) */
static volatile uint32_t t_mode;
static volatile uint32_t hold_on;               /* SEL: the touche stays down */
static volatile uint32_t vib_on = 1;
static volatile int32_t vib_depth_q8 = 40;      /* DEPTH: Q8 semitones either way */
static volatile uint32_t vib_inc;               /* RATE: the phase a block */
static volatile int32_t vib_delay = 600;        /* DELAY: blocks */
static volatile int32_t vib_grow_q15;           /* GROW: how much deeper, at most, a long note gets */
static volatile int32_t aimant_q15;             /* GLO: the magnets */
static volatile uint32_t aimant_mask = 0xFFFu;  /* the pitch classes they pull to (bit 0 = C) */
static volatile int32_t expr_q15 = Q15;         /* CC 11 / CC 2: the pedal on the touche */
static volatile int32_t mod_q8;                 /* CC 1: more vibrato */
static volatile int32_t diff_q15[DIFFS] = {Q15, 0, 0, 0};
static volatile int32_t rev_size_q15 = 16000;   /* SPRING */
static volatile int32_t gong_a1[6], gong_a2[6], gong_g[6];   /* the gong's six modes (Q29): dinghy.c, gong_tune() */
static volatile uint32_t str_len_q8[NSTR];      /* the strings' lengths (Q8 samples, the averaging's half sample off) */
static volatile int32_t str_loss_q15[NSTR], str_in_q15[NSTR];
static volatile int32_t level_q15 = 26000;
static volatile uint32_t fx_bpm = 120;

/* for the screen */
static volatile int32_t pitch_pub = 60 * 256;   /* where the ring is (with its vibrato), Q8 */
static volatile int32_t target_pub = 60 * 256;
static volatile int32_t touche_pub;             /* the touche's level now (Q15) */
static volatile uint32_t gate_pub, art_pub;     /* a key down (or HOLD); the articulations, counted */
static volatile int32_t vib_pub;                /* the vibrato now (Q8) */
static volatile int32_t str_pub[NSTR];          /* each string's ringing */
static volatile int32_t gong_pub, spring_pub, prin_pub;
static volatile int32_t out_lev_pub, lim_pub = Q15;

/* ======================================================================================= the notes (queue) */
enum { EV_OFF, EV_ON, EV_ALL_OFF };
typedef struct { uint8_t type, note, vel, pad; int16_t pitch; } nev_t;   /* pitch Q8 (the scale already in it) */
#define NQ 64u
static nev_t nq[NQ];
static volatile uint32_t nq_w, nq_r;
static void ev_send(uint8_t type, uint8_t note, int32_t pitch, uint8_t vel)   /* (the main loop) */
{
    if (nq_w - nq_r >= NQ) return;
    nev_t e = {type, note, vel, 0, (int16_t)pitch};
    nq[nq_w % NQ] = e;
    nq_w++;
}
static void note_send(uint8_t on, uint8_t note, int32_t pitch, int32_t vel)   /* (on 2 = all off) */
{
    ev_send(on == 2u ? EV_ALL_OFF : on ? EV_ON : EV_OFF, note, pitch, (uint8_t)clampi(vel, 0, 127));
}

/* ============================================================================================== the voice */
#define STACK_MAX 16u
static struct { uint8_t note[STACK_MAX]; int16_t pitch[STACK_MAX]; uint8_t n; } stk;   /* the keys down, last on top */
static int32_t cur_q16 = 60 << 16;              /* the ring (Q16 semitones: a slow slide still moves) */
static int32_t tgt_q8 = 60 * 256;
static int32_t glide_from = 60 << 16, glide_to = 60 * 256;   /* the slide under way: from (Q16), to (Q8) */
static uint32_t glide_t, glide_len;
static int32_t tch;                             /* the touche (Q15) */
static int32_t bloom_from;                      /* the swell under way: from where, how far along */
static uint32_t bloom_t, bloom_len;
static int32_t tch_target = 26000;
static uint8_t gate, hold_kept;                 /* hold_kept: let go while HOLD was on */
static int32_t vel_q15 = Q15;
static uint32_t since_art;                      /* blocks since the last articulation */
static uint8_t art_now;                         /* 1: a new note from silence, 2: a new key while one is down */

static void stk_remove(uint8_t note)
{
    for (uint8_t i = 0; i < stk.n; i++)
        if (stk.note[i] == note) { for (uint8_t j = i; j + 1u < stk.n; j++) { stk.note[j] = stk.note[j + 1u]; stk.pitch[j] = stk.pitch[j + 1u]; } stk.n--; return; }
}
static void voice_on(uint8_t note, int32_t pitch, int32_t vel)
{
    stk_remove(note);
    if (stk.n == STACK_MAX) stk_remove(stk.note[0]);
    stk.note[stk.n] = note;
    stk.pitch[stk.n] = (int16_t)clampi(pitch, 12 * 256, 120 * 256);
    stk.n++;
    tgt_q8 = stk.pitch[stk.n - 1u];
    /* CLAVIER: a note from silence starts where it is (a portamento only if GLISS is set). RUBAN: the ring never jumps */
    if (!gate && ruban_mode == RM_CLAVIER && !gliss_blocks) cur_q16 = tgt_q8 << 8;
    art_now = (uint8_t)(gate && !hold_kept ? 2u : 1u);
    if (ruban_mode == RM_RUBAN && gate && t_mode == TM_AUTO) art_now = 0;   /* (legato: the touche stays as it is) */
    gate = 1;
    hold_kept = 0;
    vel_q15 = vel ? 14000 + vel * 147 : Q15;    /* (a key with no velocity: full; MIDI: 0.43 .. 1.0) */
}
static void voice_off(uint8_t note, uint32_t keep)
{
    uint8_t top = stk.n && stk.note[stk.n - 1u] == note;
    stk_remove(note);
    if (stk.n) { if (top) tgt_q8 = stk.pitch[stk.n - 1u]; return; }   /* back to the key held before */
    if (keep) hold_kept = 1; else gate = 0;
}
static void voices_all_off(void) { stk.n = 0; gate = 0; hold_kept = 0; }

/* ---- the ARP (in the ISR: on the clock's ticks while it runs, else on its own grid at the tempo) */
enum { AP_UP, AP_DOWN, AP_UPDOWN, AP_RANDOM, AP_ORDER, ARP_PATTERNS };
static const char *const arp_pattern_names[ARP_PATTERNS] = {"UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED"};
static const uint8_t arp_div[] = {24, 16, 12, 8, 6, 4, 3};      /* ticks of 24 a quarter */
static const char *const arp_rate_names[] = {"1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"};
#define ARP_RATES (sizeof arp_div)
#define HELD_MAX 16u
static struct { uint8_t note[HELD_MAX]; int16_t pitch[HELD_MAX]; uint8_t n; } held_pub;   /* as played (main loop) */
static volatile uint32_t held_seq;
static volatile uint32_t arp_on, arp_pattern, arp_rate = 4, arp_octaves = 1, arp_gate_q8 = 128;
static uint32_t arp_pos, arp_rnd = 0x2545F491u, arp_grid, arp_last_clk = ~0u, arp_gate_left;
static uint8_t arp_note_on, arp_sounding;
static volatile int32_t arp_step_pub = -1;

static void arp_fire(void)
{
    uint8_t n = held_pub.n;
    if (arp_note_on) { voice_off(arp_sounding, 0); arp_note_on = 0; }
    if (!n) return;
    uint8_t idx[HELD_MAX];                      /* the held notes, low to high (or as played) */
    for (uint8_t i = 0; i < n; i++) idx[i] = i;
    if (arp_pattern != AP_ORDER)
        for (uint8_t i = 1; i < n; i++) { uint8_t t = idx[i]; int8_t j = (int8_t)i - 1;
            while (j >= 0 && held_pub.pitch[idx[j]] > held_pub.pitch[t]) { idx[j + 1] = idx[j]; j--; } idx[j + 1] = t; }
    uint32_t oct = arp_octaves ? arp_octaves : 1u, len = n * oct, i;
    switch (arp_pattern) {
    case AP_DOWN: i = len - 1u - arp_pos % len; break;
    case AP_UPDOWN: { uint32_t per = len > 1u ? 2u * len - 2u : 1u, p = arp_pos % per; i = p < len ? p : per - p; break; }
    case AP_RANDOM: i = rnd_next(&arp_rnd) % len; break;
    default: i = arp_pos % len; break;
    }
    arp_pos++;
    uint8_t k = idx[i % n];
    int32_t pitch = held_pub.pitch[k] + (int32_t)(i / n) * 3072;
    arp_sounding = (uint8_t)clampi(held_pub.note[k] + (int32_t)(i / n) * 12, 0, 127);
    voice_on(arp_sounding, pitch, 0);
    arp_note_on = 1;
    arp_step_pub = (int32_t)i;
}

/* ---- the SEQ: 32 steps, a note each (0 = a rest), played while the transport runs */
#define SEQ_MAX 32u
static struct { uint8_t note[SEQ_MAX]; uint8_t n; } seq;   /* (the main loop writes; the ISR reads) */
static volatile uint32_t seq_rate = 4, seq_gate_q8 = 160;
static volatile int32_t seq_step_pub = -1;
static uint8_t seq_note_on, seq_sounding;
static uint32_t seq_gate_left, seq_last_step = ~0u;
static int32_t seq_pitch_of(uint8_t note);      /* (the scale: dinghy.c) */

static void seq_arp_block(uint32_t n)
{
    uint32_t bpm = fx_bpm ? fx_bpm : 120u;
    uint32_t step_frames = 110250u * arp_div[arp_rate % ARP_RATES] / bpm;   /* 44100 x 60 / 24 / bpm x ticks */
    uint8_t tick = 0;
    if (clk_run) {
        uint32_t t = clk_tick / arp_div[arp_rate % ARP_RATES];
        if (t != arp_last_clk) { arp_last_clk = t; tick = 1; arp_grid = 0; } else arp_grid += n;
    } else {
        arp_last_clk = ~0u;
        arp_grid += n;
        if (arp_grid >= step_frames) { arp_grid -= step_frames; if (arp_grid >= step_frames) arp_grid = 0; tick = 1; }
    }
    static uint8_t had_notes;
    uint8_t notes = held_pub.n != 0 && arp_on;
    if (notes && !had_notes) { arp_pos = 0; arp_fire(); arp_gate_left = step_frames * arp_gate_q8 >> 8; tick = 0; }
    if (!notes && had_notes && arp_note_on) { voice_off(arp_sounding, 0); arp_note_on = 0; arp_step_pub = -1; }
    had_notes = notes;
    if (notes && tick) { arp_fire(); arp_gate_left = step_frames * arp_gate_q8 >> 8; }
    if (arp_note_on) { if (arp_gate_left > n) arp_gate_left -= n; else { voice_off(arp_sounding, 0); arp_note_on = 0; } }

    /* the SEQ */
    if (clk_run && seq.n) {
        uint32_t per = arp_div[seq_rate % ARP_RATES], abs = clk_tick / per, s = abs % seq.n;
        if (abs != seq_last_step) {
            seq_last_step = abs;
            if (seq_note_on) { voice_off(seq_sounding, 0); seq_note_on = 0; }
            seq_step_pub = (int32_t)s;
            if (seq.note[s]) {
                seq_sounding = seq.note[s];
                voice_on(seq_sounding, seq_pitch_of(seq_sounding), 0);
                seq_note_on = 1;
                seq_gate_left = 110250u * per / bpm * seq_gate_q8 >> 8;
            }
        }
        if (seq_note_on) { if (seq_gate_left > n) seq_gate_left -= n; else { voice_off(seq_sounding, 0); seq_note_on = 0; } }
    } else {
        if (seq_note_on) { voice_off(seq_sounding, 0); seq_note_on = 0; }
        seq_step_pub = -1;
        seq_last_step = ~0u;
    }
}

/* ======================================================================================= the player's vibrato */
static uint32_t vib_ph, vib_rnd = 0x5EED1928u;
static int32_t vib_drift, vib_drift_to, vib_wob, vib_wob_to;   /* the speed's and the depth's wandering (Q15) */
static uint32_t vib_next;

/* the magnets: the nearest pitch of the mask (Q8; a pitch class not in it is passed by) */
static int32_t aimant_nearest(int32_t p)
{
    uint32_t m = aimant_mask & 0xFFFu;
    if (!m) return p;
    int32_t base = (p + 128) >> 8, best = base * 256, bd = 1 << 30;
    for (int32_t d = -6; d <= 6; d++) {
        int32_t s = base + d, pc = ((s % 12) + 12) % 12;
        if (!((m >> pc) & 1u)) continue;
        int32_t dist = s * 256 - p;
        if (dist < 0) dist = -dist;
        if (dist < bd) { bd = dist; best = s * 256; }
    }
    return best;
}

/* ============================================================================================== the diffuseurs */
/* RESONANCE: springs. Three allpasses smear the high notes as a spring does (the "drip"), then the room */
#define RV_C 4u
#define RV_A 4u
static const uint16_t rv_comb_len[RV_C] = {2203, 2477, 1957, 2713};
static const uint16_t rv_ap_len[RV_A] = {556, 441, 579, 337};
static const uint16_t sp_len[3] = {113, 179, 241};
static int32_t rv_comb[RV_C][4096] POOL;      /* (32-bit: the springs' room never clips inside) */
static int32_t rv_ap[RV_A][1024] POOL;
static int32_t sp_ap[3][256] POOL;
static uint32_t rv_w;
static int32_t rv_lp[RV_C];

static inline int32_t allpass(uint32_t i, int32_t x)
{
    uint32_t L = rv_ap_len[i];
    int32_t d = rv_ap[i][(rv_w - L) & 1023u];
    int32_t v = x + (d >> 1);
    rv_ap[i][rv_w & 1023u] = clampi(v, -(1 << 24), 1 << 24);
    return d - (v >> 1);
}
static inline int32_t spring_ap(uint32_t i, int32_t x)   /* (a steeper allpass: 0.6) */
{
    int32_t d = sp_ap[i][(rv_w - sp_len[i]) & 255u];
    int32_t v = x + mul15(d, 19661);
    sp_ap[i][rv_w & 255u] = clampi(v, -(1 << 24), 1 << 24);
    return d - mul15(v, 19661);
}

/* METALLIQUE: a gong's six modes, each a two-pole resonator */
#define GONG_SH 10                              /* the gong's state carries 10 bits more than the sound: it rings down */
static int32_t gong_y1[6], gong_y2[6];         /* to silence instead of sticking at a small level (fixed point's trap) */
static uint32_t gong_quiet, str_quiet, rv_quiet;   /* blocks each has been near silent with nothing coming in */

/* PALME: twelve strings, each a delay as long as its note with a gentle loss (two samples averaged) */
#define STR_N 512u
#define STR_SH 8                                /* the strings carry 8 bits more than the sound, for the same reason */
static int32_t str_buf[NSTR][STR_N] POOL;
static int32_t str_prev[NSTR];
static uint32_t str_w;
static int32_t str_env[NSTR];

/* ================================================================================================ the block */
static uint32_t ph, noise_s = 0x13579BDu, gong_rnd = 0x600D5EEDu;
#ifndef GONG_KNOCK
#define GONG_KNOCK 128
#endif
#ifndef GONG_RATTLE
#define GONG_RATTLE 48
#endif
static int32_t gong_strike;                     /* the cone knocking the gong at each new note: a short rush */
static int32_t noise_lp, amp_prev;
static int32_t out_dc[2], lim_env, lim_gain = Q15, lim_at;
#define LIM_TH 24000                            /* the limiter's threshold, -2.7 dBFS */
#define KNEE 26000                              /* the soft knee above it: never past 32000 */
#define R_GAIN 36000                            /* each loudspeaker's own make-up, so that each alone at 100 */
#define M_GAIN 36000                            /* sounds about as loud as the PRINCIPAL alone */
#define A_GAIN 36000
static int32_t lv_now[DIFFS];                   /* the loudspeakers' levels, eased (no zipper) */
static inline int32_t mul15r(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b + 16384) >> 15); }

static void palme_block(int32_t *out, uint32_t frames)
{
    /* ---- the events from the main loop */
    while (nq_r != nq_w) {
        nev_t e = nq[nq_r % NQ];
        nq_r++;
        switch (e.type) {
        case EV_ON: voice_on(e.note, e.pitch, e.vel); break;
        case EV_OFF: voice_off(e.note, hold_on); break;
        default: voices_all_off(); break;
        }
    }
    if (!hold_on && hold_kept) { hold_kept = 0; if (!stk.n) gate = 0; }
    int32_t bend = bend_q12() >> 4;             /* (MIDI pitch bend, Q8) */

    for (uint32_t b = 0; b < frames; b += SUB) {
        uint32_t n = frames - b < SUB ? frames - b : SUB;
        seq_arp_block(n);

        /* ---- the touche */
        if (art_now) {
            if (t_mode == TM_PERC) tch = mul15(t_full_q15, vel_q15);   /* struck */
            else if (art_now == 2u && ruban_mode == RM_CLAVIER) tch = mul15(tch, 19000);   /* a new key: a breath */
            bloom_from = tch;
            bloom_t = 0;
            bloom_len = t_open_blocks;
            since_art = 0;
            art_pub++;
            gong_strike = mul15(t_full_q15, vel_q15);   /* (the gong is struck by the attack, whatever the note) */
            art_now = 0;
        }
        tch_target = mul15(t_full_q15, vel_q15);
        if (t_mode == TM_PERC) {                /* struck: it falls away, held or not (let go: twice as fast) */
            tch = (int32_t)(((int64_t)tch * (t_fade >> 9)) >> 15);
            if (!gate) tch = (int32_t)(((int64_t)tch * (t_fade >> 9)) >> 15);
        } else if (gate) {                      /* AUTO: a bloom, slow at first, then full (a hand pressing the glass) */
            if (bloom_len && bloom_t < bloom_len) {
                bloom_t++;
                int32_t f = (int32_t)(bloom_t * 32768u / bloom_len);
                int32_t e = (int32_t)((((int64_t)f * f >> 15) * (98304 - 2 * f)) >> 15);
                tch = bloom_from + mul15(tch_target - bloom_from, e);
            } else tch += (tch_target - tch) >> 4;
        }
        else tch = (int32_t)(((int64_t)tch * (t_fade >> 9)) >> 15);
        if (tch < 8) tch = 0;
        touche_pub = tch;
        gate_pub = gate;
        since_art++;

        /* ---- the ring: where it goes, how it slides, the magnets */
        /* (a hand's move: it sets off gently, travels, and arrives gently, in GLISS, however far it goes) */
        if (tgt_q8 != glide_to) { glide_to = tgt_q8; glide_from = cur_q16; glide_t = 0; glide_len = gliss_blocks; }
        int32_t tgt16 = glide_to << 8;
        if (!glide_len || glide_t >= glide_len) cur_q16 = tgt16;
        else {
            glide_t++;
            int32_t f = (int32_t)(glide_t * 32768u / glide_len);
            int32_t e = (int32_t)((((int64_t)f * f >> 15) * (98304 - 2 * f)) >> 15);   /* smoothstep, Q15 */
            cur_q16 = glide_from + (int32_t)(((int64_t)(tgt16 - glide_from) * e) >> 15);
        }
        int32_t diff = tgt16 - cur_q16;
        int32_t p = cur_q16 >> 8;
        if (aimant_q15) p += mul15(aimant_nearest(p) - p, aimant_q15);
        int32_t sliding = diff < 0 ? -diff : diff;   /* (Q16 semitones still to go) */

        /* ---- the vibrato: after DELAY, fading in over 0.4 s, deeper with GROW, wandering, easing off in a slide */
        if (since_art >= vib_next || vib_next > since_art + 2000u) {   /* (a new aim for the wandering, ~4 a second) */
            vib_drift_to = (int32_t)(rnd_next(&vib_rnd) & 0x1FFFu) - 4096;   /* speed +-12 % */
            vib_wob_to = (int32_t)(rnd_next(&vib_rnd) & 0x1FFFu) - 4096;     /* depth +-12 % */
            vib_next = since_art + 500u + (rnd_next(&vib_rnd) & 511u);
        }
        vib_drift += (vib_drift_to - vib_drift) >> 7;
        vib_wob += (vib_wob_to - vib_wob) >> 7;
        vib_ph += vib_inc + (uint32_t)(int32_t)(((int64_t)(int32_t)vib_inc * vib_drift) >> 15);
        int32_t on = (int32_t)since_art - vib_delay;
        int32_t fade = on <= 0 ? 0 : on >= 1100 ? Q15 : on * 29;          /* (0.4 s) */
        int32_t grown = on <= 0 ? 0 : on >= 11000 ? Q15 : on * 3;         /* (4 s) */
        int32_t depth = vib_on ? vib_depth_q8 + mul15(vib_depth_q8, mul15(vib_grow_q15, grown)) : 0;
        depth += mod_q8;
        depth = mul15(depth, Q15 + vib_wob);
        depth = mul15(depth, fade);
        if (sliding > (128 << 8)) depth >>= 2;  /* (a slide: the hand moves, the vibrato rests) */
        int32_t vib = mul15(sinq(vib_ph), depth);
        vib_pub = vib;
        p += vib;
        pitch_pub = p + ring_q8 + transpose_q8;
        target_pub = tgt_q8 + transpose_q8;
        uint32_t inc = pitch_inc(p + ring_q8 + transpose_q8 + bend);

        /* ---- the loudness this block: the touche, the pedal; to the frames in a straight line */
        int32_t amp = mul15(mul15(tch, expr_q15), stop_norm_q15);
        int32_t amp0 = amp_prev, amp_step = (amp - amp_prev) / (int32_t)SUB;
        amp_prev = amp;
        int32_t lo = stop_q15[S_O], lc = stop_q15[S_C], lg = stop_q15[S_G], ln = stop_q15[S_N], l8 = stop_q15[S_8];
        int32_t lpg = stop_q15[S_PG], ls = stop_q15[S_S];
        int32_t dr = diff_q15[D_RESONANCE], dm = diff_q15[D_METAL], dpa = diff_q15[D_PALME];
        uint8_t live = amp0 || amp;

        /* the space's numbers */
        int32_t rsize = rev_size_q15;
        int32_t rfb = 21000 + (int32_t)(((int64_t)rsize * 8500) >> 15);   /* (0.64 .. 0.90) */
        int32_t rcomp = Q15 - (int32_t)(((int64_t)rsize * 19000) >> 15);
        int32_t rdamp = 7000 + (int32_t)(((int64_t)(Q15 - rsize) * 12000) >> 15);
        uint32_t rlen[RV_C];
        for (uint32_t c = 0; c < RV_C; c++) rlen[c] = (uint32_t)rv_comb_len[c] * (9830u + ((uint32_t)rsize * 22937u >> 15)) >> 15;   /* (30 .. 100 %: the four stay apart) */
        int32_t a1[6], a2[6], gg[6];
        for (uint32_t m = 0; m < 6u; m++) { a1[m] = gong_a1[m]; a2[m] = gong_a2[m]; gg[m] = gong_g[m]; }
        uint32_t sl8[NSTR];
        int32_t sloss[NSTR], sin_[NSTR];
        for (uint32_t k = 0; k < NSTR; k++) { sl8[k] = str_len_q8[k]; sloss[k] = str_loss_q15[k]; sin_[k] = str_in_q15[k]; }
        int32_t strpk[NSTR] = {0}, gpk = 0, spk = 0, rpk = 0, rraw = 0, ppk = 0, lvl = level_q15;
        for (uint32_t i = 0; i < DIFFS; i++) lv_now[i] += (diff_q15[i] - lv_now[i]) >> 2;
        int32_t lp_ = lv_now[D_PRINCIPAL], lr_ = mul15(lv_now[D_RESONANCE], R_GAIN), lm_ = mul15(lv_now[D_METAL], M_GAIN);
        int32_t la_ = mul15(lv_now[D_PALME], A_GAIN);
        uint8_t r_run = rv_quiet <= 2000u || (dr && live), g_run = gong_quiet <= 200u || (dm && live), s_run = str_quiet <= 200u || (dpa && live);

        for (uint32_t s = 0; s < n; s++) {
            /* ---- the voice: the drawer's timbres, added */
            int32_t x = 0;
            if (live) {
                ph += inc;
                int32_t sn = sinq(ph);
                if (lo) x += mul15(sn, lo);
                if (lc) {                       /* creux: a triangle, its peaks cut */
                    int32_t t = (int32_t)(ph >> 16), tri = t < 32768 ? t * 2 - 32767 : (65535 - t) * 2 - 32767;
                    int32_t cut = clampi(tri + (tri >> 1), -26000, 26000);
                    x += mul15(cut + (cut >> 2), lc);
                }
                if (lg) x += mul15(softq(sn * 4), lg);
                if (lpg) x += mul15(softq(sn + (sn >> 1)), lpg);
                if (ln) x += mul15(sinq(ph + (uint32_t)(sn * 26000)), ln);
                if (l8) x += mul15(((sn < 0 ? -sn : sn) * 2 - 20860 * 2) * 3 / 4, l8);
                if (ls) {
                    int32_t w = (int32_t)rnd_next(&noise_s) - 32768;
                    noise_lp += (w - noise_lp) >> 2;
                    x += mul15(noise_lp + (noise_lp >> 1), ls);
                }
                x = mul15(x, amp0 + amp_step * (int32_t)s);
            }

            /* ---- the loudspeakers. Each gets the voice as it is (if it is on at all) and its level is its volume:
             * turned down, its ringing goes down with it. Each rings down to silence by itself. Headroom: one of
             * them at 100 and the touche full peaks near -6 dBFS; all of them together, the limiter catches. */
            int32_t pr = mul15(x, lp_) >> 1;    /* PRINCIPAL */
            int32_t L = pr, R = pr;

            /* RESONANCE: the springs, then the room (32-bit: nothing clips inside) */
            int32_t rl = 0, rr = 0;
            if (r_run) {
                int32_t rin = dr ? mul15(x >> 2, rcomp) : 0;   /* (a bigger room builds up more: it gets less) */
                rin = spring_ap(2, spring_ap(1, spring_ap(0, rin)));
                int32_t racc = 0;
                for (uint32_t c = 0; c < RV_C; c++) {
                    int32_t d = rv_comb[c][(rv_w - rlen[c]) & 4095u];
                    rv_lp[c] += (int32_t)(((int64_t)(d - rv_lp[c]) * (Q15 - rdamp)) >> 15);
                    rv_comb[c][rv_w & 4095u] = clampi(rin + mul15r(rv_lp[c], rfb), -(1 << 24), 1 << 24);
                    racc += d;
                }
                racc >>= 1;
                int32_t ra = racc < 0 ? -racc : racc;
                if (ra > rraw) rraw = ra;
                rl = allpass(1, allpass(0, racc)) + (rin >> 2);
                rr = allpass(3, allpass(2, racc)) + (rin >> 2);
                rv_w++;
                rl = mul15(rl, lr_);
                rr = mul15(rr, lr_);
                int32_t ar = rl < 0 ? -rl : rl;
                if (ar > rpk) rpk = ar;
            }
            L += rl;
            R += rr;

            /* METALLIQUE: the gong (a little left): six modes, each a two-pole resonator, rounded, with extra bits */
            int32_t g = 0;
            if (g_run) {
                int32_t gin = dm ? x : 0, gsum = 0;
                /* (what sets the modes ringing: the voice; a rattle as loud as the voice (the gong buzzing on the cone:
                 * it reaches every mode, whatever the note); and at a new note, a knock: a few ms of noise) */
                int32_t gn = (int32_t)rnd_next(&gong_rnd) - 32768;
                int32_t gk = gin + mul15(gn, gin < 0 ? -gin : gin) * GONG_RATTLE;
                if (gong_strike) {
                    gk += mul15(gn, gong_strike) * GONG_KNOCK;
                    gong_strike -= (gong_strike >> 7) + 1;
                    if (gong_strike < 0 || !dm) gong_strike = 0;
                }
                for (uint32_t m = 0; m < 6u; m++) {
                    int32_t y = (int32_t)(((int64_t)a1[m] * gong_y1[m] - (int64_t)a2[m] * gong_y2[m] + (1 << 28)) >> 29)
                              + (int32_t)(((int64_t)gg[m] * gk) >> (29 - GONG_SH));
                    y = clampi(y, -(200000 << GONG_SH), 200000 << GONG_SH);
                    gong_y2[m] = gong_y1[m];
                    gong_y1[m] = y;
                    gsum += y >> GONG_SH;
                }
                g = mul15((gsum >> 1) + (gin >> 3), lm_);
                int32_t ag = gsum < 0 ? -gsum : gsum;
                if (ag > gpk) gpk = ag;
            }
            L += g;
            R += g - (g >> 2);

            /* PALME: twelve strings (to the right); the voice sets them ringing when it is in tune with them */
            int32_t ps = 0;
            if (s_run) {
                int32_t pin = dpa ? x : 0, psum = 0;
                for (uint32_t k = 0; k < NSTR; k++) {
                    uint32_t l = sl8[k], li = l >> 8, f = l & 255u;
                    int32_t *buf = str_buf[k];
                    int32_t a = buf[(str_w - li) & (STR_N - 1u)], bb = buf[(str_w - li - 1u) & (STR_N - 1u)];
                    int32_t rd = a + (int32_t)(((int64_t)(bb - a) * (int32_t)f) >> 8);
                    int32_t avg = (rd + str_prev[k]) >> 1;
                    str_prev[k] = rd;
                    int32_t v = mul15r(avg, sloss[k]) + ((pin * sin_[k]) >> (15 - STR_SH));
                    buf[str_w & (STR_N - 1u)] = clampi(v, -(1 << 26), 1 << 26);
                    int32_t o = rd >> STR_SH;
                    psum += k & 1u ? o : o - (o >> 2);
                    int32_t ab = o < 0 ? -o : o;
                    if (ab > strpk[k]) strpk[k] = ab;
                }
                str_w++;
                ps = mul15((psum >> 2) + mul15(pin, 5000), la_);
            }
            L += ps - (ps >> 3);
            R += ps;

            int32_t ax = pr < 0 ? -pr : pr;
            if (ax > ppk) ppk = ax;

            /* ---- the limiter: a safety, not a sound. Below its threshold nothing is touched; above it the gain comes
             * down at once and comes back slowly (no wobble on low notes); a soft knee only over the last few dB */
            int32_t o[2] = {mul15(L, lvl), mul15(R, lvl)}, pk = 0;
            for (uint32_t c = 0; c < 2u; c++) {
                out_dc[c] += o[c] - (out_dc[c] >> 10);
                o[c] -= out_dc[c] >> 10;
                int32_t a = o[c] < 0 ? -o[c] : o[c];
                if (a > pk) pk = a;
            }
            if (pk > lim_env) lim_env = pk; else lim_env -= (lim_env >> 15) + 1;   /* (back in ~0.75 s) */
            if (lim_env < 0) lim_env = 0;
            if (lim_env > LIM_TH) { if (lim_env != lim_at) { lim_at = lim_env; lim_gain = (int32_t)((uint32_t)LIM_TH * 32768u / (uint32_t)lim_env); } }
            else lim_gain = Q15;
            for (uint32_t c = 0; c < 2u; c++) {
                int32_t v = mul15(o[c], lim_gain), av = v < 0 ? -v : v;
                if (av > KNEE) { av = KNEE + (av - KNEE) * 6000 / (av - KNEE + 6000); v = v < 0 ? -av : av; }
                out[2u * (b + s) + c] += v;
            }
        }
        /* ---- each loudspeaker, near silent with nothing coming in for a while, is set to rest: its last trace is
         * cleared (a fixed-point resonance can otherwise hang on at a whisper) and it stops costing anything */
        { int32_t smax = 0; for (uint32_t k = 0; k < NSTR; k++) if (strpk[k] > smax) smax = strpk[k];
          uint8_t fed = live != 0;
          if (r_run && !(dr && fed) && rraw < 4) { if (++rv_quiet > 2000u) { memset(rv_comb, 0, sizeof rv_comb); memset(rv_ap, 0, sizeof rv_ap); memset(sp_ap, 0, sizeof sp_ap); for (uint32_t c = 0; c < RV_C; c++) rv_lp[c] = 0; } } else rv_quiet = 0;
          if (g_run && !(dm && fed) && gpk < 24) { if (++gong_quiet > 200u) { memset(gong_y1, 0, sizeof gong_y1); memset(gong_y2, 0, sizeof gong_y2); } } else gong_quiet = 0;
          if (s_run && !(dpa && fed) && smax < 4) { if (++str_quiet > 200u) { memset(str_buf, 0, sizeof str_buf); memset(str_prev, 0, sizeof str_prev); } } else str_quiet = 0; }
        spk = rpk;
        /* ---- for the screen: how much each loudspeaker sounds */
        for (uint32_t k = 0; k < NSTR; k++) {
            str_env[k] += strpk[k] > str_env[k] ? (strpk[k] - str_env[k]) >> 2 : (strpk[k] - str_env[k]) >> 6;
            str_pub[k] = str_env[k];
        }
        gong_pub += gpk > gong_pub ? (gpk - gong_pub) >> 2 : (gpk - gong_pub) >> 6;
        spring_pub += spk > spring_pub ? (spk - spring_pub) >> 2 : (spk - spring_pub) >> 6;
        prin_pub += ppk > prin_pub ? (ppk - prin_pub) >> 2 : (ppk - prin_pub) >> 6;
        static uint32_t win;
        win += n;
        if (win >= 2048u) {
            win = 0;
            out_lev_pub = lim_env;
            lim_pub = lim_gain;
        }
    }
}
