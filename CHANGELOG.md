# Changelog

## 0.0.2

Released 2026-12-12. Clean sound, and loudspeakers that ring down.

- **No more distortion.** The end of the chain squeezed every sound (a soft clipper always at work, and a limiter that
  wobbled on low notes): even a plain onde carried 4 % of distortion. Now a pure onde is clean to -90 dB, low or high.
  The limiter is only a safety: one loudspeaker at 100 with the touche full stays under it; all four at 100 reach it,
  and it turns the sound down smoothly. The springs and the strings computed in 16 bits and clipped inside when
  turned up: now they have room (32 bits). The levels are balanced again (the factory sounds peak well under the limit).
- **The gong rings down.** Its resonators were caught in fixed point's trap: once excited, they hung on forever. Now they
  carry extra bits, round, and ring down to silence in a few seconds. And it is a real gong-speaker: it buzzes against
  the cone as loud as the voice and each new note knocks it, so it shimmers whatever note you play.
- **Every loudspeaker the same.** A diffuseur's level is now its volume: turned down, its ringing goes quiet at once
  (before, only what went into it was turned down). Each rings down to silence by itself and then rests.
- RÉSONANCE: a bigger SPRING no longer gets much louder, and the four springs stay apart at the smallest size.
- The sound check: a distortion test (low, middle and high), the gong and all four loudspeakers ringing down, and
  turning them down while they ring.

## 0.0.1

Released 2026-12-12.

The first PALME, on Dinghy (taken from SCANLINE 0.0.1's platform, look and pages): an Ondes Martenot. See [the operator manual](docs/OPERATOR-MANUAL.md).

- **One voice on a wire**: MODE CLAVIER (the keys play notes) or RUBAN (the keys send the ring, it always slides,
  legato); GLISS (a hand's move, 14 ms to 4.5 s); RING (a nudge up to a whole tone that springs back); the AIMANT,
  magnets that pull the ring toward the scale.
- **Le tiroir**: seven timbres added like stops (O onde, C creux, G gambe, N nasillard, 8 octaviant, g petite gambe,
  S souffle); TRANSPOS. (±1/4 ton, +quarte, +quinte, ±octave); nine registrations on the ALGORITHM knob.
- **La touche**: AUTO, a bloom a note (OUVERTURE on the SELECT knob from any page, PLEIN, ÉTEINTE); PERC, the wire
  struck. MIDI velocity, and CC 11 / CC 2 as an expression pedal.
- **A player's vibrato**: DELAY, a fade in, GROW, a wandering speed and depth, resting during slides.
- **Les diffuseurs**: PRINCIPAL, RÉSONANCE (springs, SPRING), MÉTALLIQUE (a gong of six modes, GONG), PALME (twelve
  sympathetic strings, CORDES, ACCORD chromatique or gamme), all together.
- HOLD on SEL; the ARP with LATCH; the SEQ with 4 motion lanes; 48 scales; 8 factory sounds (ONDE, MESSIAEN, CREUX,
  GAMBES, NASILLARD, SOUFFLE, MÉTALLIQUE, TURANGALILA) and 8 USER slots.
- **The classic look**, in amber: the wire and the ring's trail, the drawer sliding up with its glass touche, the swell,
  the vibrato, the four loudspeakers lit where they sound. French where the Ondes is, an É in the screen font.
- MIDI in and out (CC 70 to 76 for GLISS, VIBRATO, ÉTEINTE, OUVERTURE, PALME, MÉTALLIQUE, AIMANT), MIDI clock sync,
  USB audio, FM-1 Mirror, the backup page.
