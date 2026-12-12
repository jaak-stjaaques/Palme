# PALME

<p align="center">
  <img src="docs/screenshots/boot.png" width="320" alt="PALME boot screen: CLASSIC SERIES 02 on top; the palme, a lyre-shaped loudspeaker with its strings fanning out, drawn in thin lines, one string amber; PALME, ONDES MARTENOT">
  <img src="docs/screenshots/ruban.png" width="320" alt="LE RUBAN: a thin wire with the keys as ticks under it, an amber ring sliding along it, and under it the amber trail of the ring's path over the last seconds; MODE RUBAN, GLISS 192 MS, RING ON THE KEY, VIBRATO 23 CENTS">
</p>
<p align="center">
  <img src="docs/screenshots/tiroir.png" width="320" alt="LE TIROIR: one cycle of the sound on top, the glass touche as an amber lozenge, seven riders O C G N 8 g S, O pulled to 80 percent; O ONDE 80%, C CREUX OFF, G GAMBE OFF, N NASILLARD OFF">
  <img src="docs/screenshots/diffuseurs.png" width="320" alt="LES DIFFUSEURS: four loudspeakers in thin lines lettered A B C D: a cone, springs, a gong, the palme's strings lit amber where they ring; PRINCIPAL 70%, RÉSONANCE 35%, MÉTALLIQUE OFF, PALME 100%">
</p>

> [!WARNING]
> Tested on a real FM-1, but use at your own risk.

PALME is an **Ondes Martenot** for the **M‑VAVE FM‑1**, after Maurice Martenot's instrument of 1928: one singing voice,
a ring that slides along a wire, a glass key that swells the sound, a drawer of timbres and four loudspeakers, one of
them a gong and one a palm of twelve strings. The second of the **classic series**, after
[SCANLINE](https://github.com/jaak-stjaaques/Scanline), in its look. Classic and easy: four knobs on each page, and
the sound is there.

- **Le ruban**: in **RUBAN** mode the keys tell the **ring** where to go, and it **slides** there, legato, like a hand
  on the wire; in **CLAVIER** mode they play notes. **GLISS** sets the slide, **RING** nudges the ring by hand and
  springs back, and the **AIMANT** (magnets under the wire) can pull it toward the notes of the scale.
- **La touche**, **AUTO**: every note **swells** open by itself, at the speed of the **SELECT** knob, from any page;
  **PERC** strikes it like the wire. A MIDI expression pedal rides it too.
- **Le tiroir**: the Ondes' timbres **added like organ stops**: O onde, C creux, G gambe, N nasillard, 8 octaviant,
  g petite gambe, S souffle; the drawer's transposition buttons (a quarter tone up or down, a fourth, a fifth, an
  octave); registrations on the ALGORITHM knob.
- **A player's vibrato**: it waits, fades in, grows on a long note, and never quite repeats itself.
- **Les diffuseurs**, played together: **PRINCIPAL**, **RÉSONANCE** (springs), **MÉTALLIQUE** (a gong for a cone)
  and **PALME**, **twelve strings that ring along with what you play** when it is in tune with them.
- HOLD; the ARP (LATCH); a 32‑step SEQ with 4 lanes of recorded knob moves; 48 scales; 8 sounds and 8 USER slots.
- **Dinghy inside**: MIDI clock sync, MIDI in and out, USB audio, FM‑1 Mirror, the backup page.

The screen speaks French where the Ondes does, English where it only helps.

[Read the operator manual](docs/OPERATOR-MANUAL.md) · [Credits and licenses](LICENSING.md) · [Changelog](CHANGELOG.md)

**Version 0.0.1** builds as `palme_0.0.1.fwsc` (on the `build` branch; a tagged release: `palme-0.0.1.fwsc`).
The host tests and the sound check pass.

## Build

PALME builds like [Dinghy](https://github.com/zvenson/dinghy), the platform it is written on: Python 3 with Pillow,
the JieLi toolchain (`tools/get_toolchain.sh`) and three files of the JieLi AC79 SDK, then `sh build.sh` (macOS:
through Docker). `sh tests/run_host.sh` runs PALME on your computer: the screens as PNG, the sound as WAV;
`python3 tests/sound_check.py` checks the tuning, the ring's slides, the touche, HOLD, the palme's strings, the gong,
every sound and the worst case. Every push to `main` builds the package on GitHub and leaves it on the `build` branch.
A release is a pull request that raises the version and adds to the changelog: merging it tags it and publishes the
release.

## Credits

PALME is written on [Dinghy](https://github.com/zvenson/dinghy) by zvenson (its platform, MIDI clock sync, MIDI,
mirror and backup kit), which carries the [Felucca](https://github.com/hugelton/Felucca) and
[SLOOP](https://github.com/isod89/sloop-fm1) platform work. Its look, scales, ARP, SEQ, motion lanes, reverb and
limiter come from [SCANLINE](https://github.com/jaak-stjaaques/Scanline) and before it
[ORRERY](https://github.com/jaak-stjaaques/Orrery) and its lineage. The screen type is
[Inter](https://github.com/rsms/inter). The Ondes Martenot is Maurice Martenot's (1928); PALME copies none of its
circuits or recordings: its voice, its loudspeakers and its pictures are made here.

The firmware is distributed under [GPL-3.0-only](LICENSE). The [full credits](LICENSING.md) keep the upstream notices
and list the separately licensed assets.
