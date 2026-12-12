# PALME operator manual

## The idea in one minute

<p align="center"><img src="screenshots/boot.png" width="320" alt="The boot screen: the palme drawn in thin lines, a lyre-shaped loudspeaker with its strings fanning out, one string amber; PALME in spaced capitals, ONDES MARTENOT under it"></p>

The **Ondes Martenot** is one of the first electronic instruments, made in Paris by Maurice Martenot in 1928. It sings
**one note at a time**, a voice close to a human one. You play it in two ways: on a **keyboard**, or by sliding a
**ring** along a **wire** in front of it, which glides from note to note. Your other hand rests on a small **drawer**,
**le tiroir**: there is the **touche d'intensité**, a glass key that makes the sound swell and fade, and a row of
switches for the timbres. The sound comes out of special loudspeakers, **les diffuseurs**: a plain one, one full of
springs, one with a **gong** for a cone, and **la palme**, a palm of twelve strings that ring along with the music.

PALME brings all of that to the FM‑1:

- **Le ruban**: in **RUBAN** mode the keys don't play notes, they tell the **ring** where to go, and it **slides**
  there. In **CLAVIER** mode the keys play notes, as on the Ondes' keyboard.
- **La touche**, **AUTO**: every note **swells** open by itself, at the speed you set with the **SELECT** knob (from any
  page), and fades when you let go. **PERC** strikes it instead, like a hand tapping the wire.
- **Le tiroir**: the Ondes' timbres, **added together like organ stops**: O onde, C creux, G gambe, N nasillard,
  8 octaviant, g petite gambe, S souffle.
- **The vibrato** is a player's: it waits a moment after a note starts, fades in, grows on a long note, and is never
  quite even.
- **Les diffuseurs**: the four loudspeakers, played together: **PRINCIPAL**, **RÉSONANCE**, **MÉTALLIQUE**, **PALME**.
- The screen speaks French where the Ondes does (le ruban, le tiroir, la touche, les diffuseurs) and English where it
  only helps.

```
 keys / MIDI / ARP / SEQ ─► the ring (CLAVIER or RUBAN, GLISS, RING, the magnets) ─► one voice
      LE TIROIR: O + C + G + N + 8 + g + S ─► LA TOUCHE (AUTO: OUVERTURE, PLEIN, ÉTEINTE  /  PERC) ─┐
                                                                                                    ▼
   LES DIFFUSEURS:  PRINCIPAL  +  RÉSONANCE (springs)  +  MÉTALLIQUE (a gong)  +  PALME (12 strings) ─► LIMITER ─► out
```

**Classic and easy**: every page has four knobs, the sound is there at power‑on, and nothing you turn can hurt your
ears.

## The first minute

1. Switch it on and play a few keys: **ONDE**, the plain Ondes. Each note blooms open and sings; hold one and the
   vibrato arrives after a moment.
2. Turn the **SELECT** knob: the **OUVERTURE**, how slowly the touche opens each note. Turn it up for slow swells.
3. On **HOME**, turn knob 1 to **RUBAN**. Now hold a key, then press another: the ring **slides** to it. Let go of the
   second and it slides back. Knob 2 (**GLISS**) is how long a slide takes.
4. Turn **PRESETS** to **MESSIAEN**: the soaring sound, with the palme's strings ringing after each phrase.
5. Press **FX**: the four loudspeakers. Turn knob 4 (**PALME**) up, and stop on a note: the strings answer it.
6. **SAVE** keeps your sound in a USER slot.

## The buttons

| Button | What it does |
| --- | --- |
| **HOME** | **LE RUBAN** (or **LE CLAVIER**): MODE, GLISS, RING, VIBRATO. The picture: the wire and the ring. |
| **EDIT** | **LE TIROIR**, two pages (EDIT again): O, C, G, N; then 8, g, S, TRANSPOS. |
| **ENV** | **LA TOUCHE**: OUVERTURE, PLEIN, ÉTEINTE, MODE (AUTO, PERC). |
| **LFO** | **VIBRATO**: VIBRATO (depth), RATE, DELAY, GROW. LFO again: vibrato on / off. |
| **FX** | **LES DIFFUSEURS**, two pages (FX again): PRINCIPAL, RÉSONANCE, MÉTALLIQUE, PALME; then SPRING, GONG, CORDES, ACCORD. |
| **ARP** | PATTERN, RATE, RANGE, GATE. ARP again: on / off. **Hold ARP: LATCH**. |
| **SEQ** | The sequencer and the motion lanes: RATE, GATE, LENGTH, MOTION. Hold SEQ: clear the notes. |
| **GLO** | KEY, SCALE, SCALE ON / OFF, AIMANT. GLO again: TEMPO, CONCERT, MIDI CH, SYNC. On GLO, the keys choose the KEY. |
| **SEL** | **HOLD**: the touche stays down when you let go, the note sings on; SEL again lets it fade. With the ARP on, SEL is LATCH. While recording notes with the transport stopped: a rest. |
| **OCT− / OCT+** | The keys' octave, −2 .. +2. They stay free while you play. |
| **PLAY** | Starts and stops the SEQ and the motion lanes. |
| **REC** | Records notes into the SEQ, and with PLAY running, knob moves into the motion lanes. Hold REC: clear the motion. |
| **SAVE** | The sound into a USER slot (the one you are on, or the last one you used). |

| Encoder | |
| --- | --- |
| **SELECT** | **OUVERTURE**, on any page: how slowly the touche opens each note |
| **ALGORITHM** | A **registration**: a few of the tiroir's stops pulled at once (O, O + 8, C, C + O, G, PETITE GAMBE, N, O + S, TUTTI) |
| **PRESETS** | The sounds: 8 factory, 8 USER |

## HOME: le ruban

<p align="center"><img src="screenshots/ruban.png" width="320" alt="HOME, LE RUBAN: a thin wire across the top with the keys as ticks under it, C4 and C5 marked; an amber ring on the wire near C5; below it an amber trail running down the picture, the ring's path over the last seconds, steps and a wobble of vibrato; the small glass touche at the top right; MODE RUBAN, GLISS 192 MS, RING ON THE KEY, VIBRATO 23 CENTS"></p>

The picture is the **wire**. The keys are the ticks under it, the notes of the scale a little brighter. The **ring** is
the circle on the wire, amber while it sounds; a dotted mark shows where it is going during a slide. Under the wire the
ring leaves a **trail**, its way over the last few seconds, running down the screen: slides are slopes, held notes are
straight, vibrato is a wobble. Top left, the note it is on and how many cents off; top right, the glass touche.

- **MODE**: **CLAVIER**, the keys play notes, as on the Ondes' keyboard: a note from silence starts on its pitch,
  GLISS adds a portamento. **RUBAN**, the keys only tell the ring where to go and it **always slides**, legato, from
  wherever it last was, even after a silence. Hold several keys and let go of the top one: it slides back to the one
  held before.
- **GLISS**: how long the ring takes to get where it goes, 14 ms to 4.5 s. It moves like a hand: sets off gently,
  travels, arrives gently, however far it goes. In CLAVIER, OFF jumps.
- **RING**: a knob on the ring itself. Turn it to nudge the pitch up or down, up to a whole tone; let go and it
  **springs back** to the key. For small bends and in‑between notes, now and then.
- **VIBRATO**: its depth, the same knob as on the VIBRATO page.

## EDIT: le tiroir

<p align="center">
  <img src="screenshots/tiroir.png" width="320" alt="LE TIROIR: one cycle of the sound drawn across the top; the glass touche as an amber lozenge on the left, TOUCHE under it; seven vertical riders labelled O C G N 8 g S, O raised to 80 percent with an amber tip, 8 raised a little; O ONDE 80%, C CREUX OFF, G GAMBE OFF, N NASILLARD OFF">
  <img src="screenshots/tiroir2.png" width="320" alt="LE TIROIR 2: the same drawer, this page's riders 8, g and S in white; 8 OCTAVIANT 40%, G PETITE OFF, S SOUFFLE OFF, TRANSPOS. OFF">
</p>

The drawer **slides up** as it opens. On the left the glass **touche**, filling with amber as it is pressed. Then the
seven **stops** as riders, each as high as it is pulled, the ones this page turns in white. On top, one cycle of the
sound the stops make together.

The Ondes' timbres are **added like organ stops**: pull several and they sound together.

- **O onde**: a sine. Pure, like a flute or an ocarina. The Ondes' own voice.
- **C creux**: a triangle with its peaks cut: hollow, a clarinet up high.
- **G gambe**: a rounded square: the strings.
- **N nasillard**: a sine bent by itself: nasal, reedy.
- **8 octaviant** (page 2): the octave above, reinforced, like an organ's 4' stop.
- **g petite gambe** (page 2): a softer gambe, fewer harmonics.
- **S souffle** (page 2): breath, a soft noise with no pitch. Add a little to O.
- **TRANSPOS.** (page 2): the drawer's transposition buttons, one held down for good: **+1/4 TON** and **−1/4 TON**
  (a quarter tone: the slightly‑off Ondes shimmer), **+QUARTE**, **+QUINTE**, **+OCTAVE**, **−OCTAVE**.

The stops move in fives, as a rider clicks. More stops get louder, but not by all of it. The **ALGORITHM** knob pulls a
whole **registration** at once.

## ENV: la touche

<p align="center"><img src="screenshots/touche.png" width="320" alt="LA TOUCHE: AUTO: IT SWELLS; the swell of a note held and let go, a rise, a long level stretch, the fall after KEY UP over 5 seconds; a large amber glass lozenge on the right; OUVERTURE 177 MS, PLEIN 80%, ÉTEINTE 930 MS, MODE AUTO"></p>

On the Ondes there is no sound until the left hand presses the **touche d'intensité**, the glass key in the drawer: how
deep it goes is how loud it is. PALME presses it for you, note by note: **AUTO**. The picture is a note held and let
go; the glass lozenge on the right shows the touche now.

- **OUVERTURE**: how slowly it opens, 5 ms to 6 s. A **bloom**: slow at first, then full. The **SELECT knob turns it
  from any page**, while you play.
- **PLEIN**: how far it opens, how loud a note gets.
- **ÉTEINTE**: how long the sound takes to fade when you let go.
- **MODE**: **AUTO**, the swell. **PERC**, the wire struck: the sound starts at once and falls away even while the key
  is held (ÉTEINTE sets how fast), lovely through the MÉTALLIQUE.

In **CLAVIER**, a new key while another is down takes a little breath, and swells again. In **RUBAN** the touche stays
open while the ring slides: legato. A **MIDI expression pedal** (CC 11, or a breath controller on CC 2) rides the
touche too, as a foot on it would. MIDI velocity sets how far each note opens.

## LFO: vibrato

<p align="center"><img src="screenshots/vibrato.png" width="320" alt="VIBRATO: A PLAYER'S HAND; a held note's pitch over five seconds: flat at first, then a vibrato fading in and growing deeper, never quite even; a DELAY mark under the flat part; VIBRATO 23 CENTS, RATE 5.5 HZ, DELAY 400 MS, GROW 50%"></p>

The silicone keys of the FM‑1 can't be shaken sideways, as the Ondes' keys can, so the vibrato plays like a player's
hand. The picture is a held note's pitch over five seconds.

- **VIBRATO**: how deep, up to 50 cents either way. The mod wheel adds more.
- **RATE**: how fast, 3 to 8 Hz. It wanders a little, as a hand does.
- **DELAY**: how long it waits after a note starts, then it fades in.
- **GROW**: how much deeper it gets the longer a note is held.

It eases off while the ring slides. **LFO again** switches it on and off.

## FX: les diffuseurs

<p align="center">
  <img src="screenshots/diffuseurs.png" width="320" alt="LES DIFFUSEURS: four loudspeakers in thin lines, lettered A B C D as on the Ondes' drawer: the principal, a cabinet with a cone; the résonance, with springs; the métallique, a gong; the palme, a lyre of strings, some amber where they ring; PRINCIPAL 70%, RÉSONANCE 35%, MÉTALLIQUE OFF, PALME 100%">
  <img src="screenshots/diffuseurs2.png" width="320" alt="DIFFUSEURS 2: the same four loudspeakers; SPRING MOYEN, GONG 233 HZ, CORDES 3.2 S, ACCORD CHROMATIQUE">
</p>

The Ondes' four loudspeakers, played together, each as loud as you set it. A level is the loudspeaker's **volume**:
turn it down and its ringing goes down with it, at once. Each one also **rings down to silence by itself** after you
stop: the springs in a few seconds, the gong in three to four, the strings as long as CORDES says. They are lettered **A B C D**, as the
switches on the Ondes' drawer were. Each drawing is as bright as its level, and lights amber where it sounds: the cone,
the springs, the gong, each string of the palme.

- **PRINCIPAL** (A): the plain loudspeaker, in the middle.
- **RÉSONANCE** (B): a cabinet of **springs**: a spring reverb, with the springs' slight smear on high notes.
- **MÉTALLIQUE** (C): a **gong** for a cone (to the left). What you play makes the gong shimmer: it buzzes against
  the cone as loud as the voice, and each new note knocks it. It rings on for a few seconds after you stop.
- **PALME** (D): **twelve strings**, tuned to the twelve notes of an octave (to the right). Nobody plucks them: they
  **ring along with what you play** when it is in tune with them, and sing on after you stop. A note a quarter tone off
  leaves them almost still.

Page 2 (**FX again**):

- **SPRING**: the springs' room: COURT, MOYEN, LONG.
- **GONG**: the gong's size, from small and bright to large and dark.
- **CORDES**: how long the palme's strings ring, 0.3 to 9 seconds.
- **ACCORD**: how the strings are tuned: **CHROMATIQUE**, the twelve notes from the KEY; **GAMME**, the notes of the
  scale (GLO), so the halo always fits.

With every diffuseur at OFF there is nothing to hear: the footer says so.

## ARP

<p align="center"><img src="screenshots/arp.png" width="320" alt="ARP ON: the held notes as short bars at their pitches, the one playing amber; PATTERN UP, RATE 1/16, RANGE 1 OCTAVE, GATE 80%"></p>

Hold some keys: the ARP plays them one after another, at the tempo. In RUBAN, the ring slides from one to the next.

- **PATTERN**: UP, DOWN, UP DOWN, RANDOM, AS PLAYED. **RATE**: 1/4 to 1/32 (T: triplets). **RANGE**: 1 to 3 octaves.
  **GATE**: how long each note is.
- **Hold ARP** (or SEL, with the ARP on): **LATCH**, let go and it plays on.

## SEQ

<p align="center"><img src="screenshots/seq.png" width="320" alt="SEQ PLAY: the recorded notes as bars at their pitches, the one playing amber; under it a GLISS lane, a line of recorded knob moves, an amber playhead; RATE 1/16, GATE 60%, LENGTH 5 STEPS, MOTION AS RECORDED"></p>

**Notes**: press **REC** with the transport stopped and play the notes one by one (SEL adds a rest); REC again to
finish. **PLAY** plays them in a loop, at the tempo.

**Motion**: press **REC** while PLAY runs and **turn any knob**: the moves are recorded into a lane, and played back
every time round. Up to 4 lanes, drawn under the notes. (GLISS, OUVERTURE or the PALME level make lovely lanes.)

- **RATE**: 1/8, 1/16, 1/32. **GATE**. **LENGTH**: the notes recorded. **MOTION**: how the lanes play back: OFF, HALF,
  AS RECORDED, DOUBLE, BACKWARDS.
- **Hold SEQ**: clear the notes. **Hold REC**: clear the motion.

## GLO: key, scale, the magnets

<p align="center">
  <img src="screenshots/glo.png" width="320" alt="GLOBAL: a large amber C, MAJOR, THE KEYS SNAP TO IT; a row of twelve squares, C amber, the scale's notes white; KEY C, SCALE MAJOR, SCALE ON, AIMANT 40%">
  <img src="screenshots/glo2.png" width="320" alt="GLOBAL 2: the key and scale as on GLOBAL; TEMPO 120 BPM, CONCERT A = 440, MIDI CH OMNI, SYNC AUTO">
</p>

- **KEY**: the home note. **On the GLO pages the keyboard chooses the KEY** (the keys play no notes there); the SEQ
  and the ARP move with it, and the footer says how far.
- **SCALE**: 48 scales: the classics, the modes, pentatonics, ragas, Japanese and more. The twelve squares show its
  notes.
- **SCALE ON / OFF**: ON, every key plays the nearest note of the scale (no wrong notes). OFF, the keys play exactly
  the notes they are.
- **AIMANT**: **magnets under the wire**. The ring leans toward the notes of the scale (with SCALE OFF: toward the
  twelve notes) while it slides or while you nudge it with RING. A little keeps your slides expressive but lands them
  in tune; all the way, a slide climbs in steps.
- **GLOBAL 2** (GLO again): **TEMPO**, **CONCERT** (the whole instrument ±50 cents), **MIDI CH**, **SYNC** (AUTO: a
  MIDI clock leads; INTERNAL: PALME's own tempo).

## The sounds

| | |
| --- | --- |
| **ONDE** | O through the PRINCIPAL, a little résonance and palme: the plain Ondes. Where to start. |
| **MESSIAEN** | RUBAN, a slow gliss, O and 8, a slow bloom, a vibrato that grows; the palme sings on after each phrase. |
| **CREUX** | C alone, hollow and woody, a clarinet up high. |
| **GAMBES** | G and petite gambe, a string section in one voice, through the springs. |
| **NASILLARD** | N, nasal and reedy, a touch of the gong. |
| **SOUFFLE** | O with breath, a very slow bloom and fade, long springs and strings. |
| **MÉTALLIQUE** | PERC: the wire struck, through the gong. |
| **TURANGALILA** | RUBAN, a long gliss, O + 8 + N, all four diffuseurs: the big soaring sound. |

## MIDI

- Notes in and out, on the MIDI CH (OMNI or 1 to 16); velocity sets how far the touche opens.
- **CC 11** (expression) and **CC 2** (breath): the touche, as a pedal. **CC 1** (mod wheel): more vibrato.
- **CC 70** GLISS, **71** VIBRATO, **72** ÉTEINTE, **73** OUVERTURE, **74** PALME, **75** MÉTALLIQUE, **76** AIMANT.
- Pitch bend (±2 semitones), sustain (CC 64), volume (CC 7), all notes off; program change loads a sound.
- MIDI clock: the ARP, the SEQ and the motion follow it (SYNC AUTO). Through USB and the TRS MIDI IN jack.

## Safe for your ears

Every sound is clean: nothing clips inside PALME, and the limiter at the end is only a safety. With one diffuseur up
and the touche full, the sound stays well under it; only all four at 100 together reach it, and then it turns the
whole sound down smoothly instead of distorting it. A DC blocker and a soft knee over the last few dB close the chain.
The sound check (`tests/sound_check.py`) plays a pure onde low, middle and high and checks its harmonics stay 60 dB
under it, plays every factory sound and the worst case and checks the peaks, and checks that every loudspeaker rings
down to silence by itself and goes quiet when it is turned down.
