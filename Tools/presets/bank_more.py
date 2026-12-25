"""The second round of Phosphene's factory banks (25.12.2026): groups appended behind the sixteen of bank_spec.py.

The user (25.12.2026): "Bitte generiere fuer die internen Synth ... noch deutlich mehr, jeweils den an die Genres
angepasste Presets, so dass wir dort deutlich mehr Vielfalt bekommen."

Counted first: in the first sixteen groups nothing used a voice's own flanger, phaser and comb, the band pass, the high
pass and the notch, the all-pass chain, or a wavetable beyond the library's; bass, acid and kick had eight archetypes for
sixteen groups. So the new groups begin there, and each belongs to the styles that play its sound:

- Goa: strings and reeds of the east, the phased saws of the nineties, the long decays of the 303, jaw harp and tanpura;
- Full-On: layered anthems, triplet gates, flanged jets, the twisted leads of the night floor, the biting bass;
- Progressive: organs, struck bars, stacked FM, thin airy pads, plucked and held off-beat basses, the ping-pong acid;
- Dark Forest: insects, swamps, overtone singing, combs and tubes, the croaking bass and the swarm drones;
- Hi-Tech: stepped digital spectra, wave folders, chips, dispersers, the zapping bass and the short knocking kick.

A group here is (name, weights in the five styles, nouns, sound). An index stays the sound it was: new groups go to the
end of a bank, never between. The drawn wavetables (WaveTableDrawn.cpp) stand behind the library's indices, so they are
counted from the library's list.
"""
import os
import re

from bank_spec import *  # noqa: F401,F403

_LIST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Core", "include", "phos",
                     "WaveTableList.inl")
_FIRST = 6 + int(re.search(r"#define PHOS_WT_LIBRARY_COUNT (\d+)", open(_LIST, encoding="utf8").read()).group(1))
(T_ORGAN, T_BELL, T_STEPS, T_REED, T_SOPRANO, T_GROWL, T_FOLD, T_STACK, T_STAIRS, T_PAIR, T_STRING,
 T_OVERTONE) = range(_FIRST, _FIRST + 12)

STRING_OSC = 4                                             # poly.osc "String", the plucked string over the jawari
O2_SAW, O2_VA, O2_FM, O2_WT = 1, 2, 3, 4                  # poly.osc2
DOWN2, DOWN, FIFTH_DOWN, UNISON, FIFTH, UP1 = range(6)     # poly.osc2_interval
D16, D8, D316, D4, D38, D2 = range(6)                      # the delay's times
LOW, BAND, HIGH, NOTCH = range(4)                          # poly.filter_type (the voice's own filter)
FLANGER, PHASER, COMB = 1, 2, 3                            # poly.mod, the voice's insert

F_LOW = [(OWN, 0, 0), (JUNO, 0, 0), (PROPHET, 0, 0)]       # plain low passes
F_FAT = [(MOOG, 0, 0), (PROPHET, 0, 0), (OWN, 0, 0)]
F_SOFT = [(OWN, 0, 0), (SEM, 0, 0.1), (JUNO, 0, 0)]
F_HARD = [(KORG, 0, 0), (DIODE, 0, 0), (MOOG, 0, 0)]
F_BAND = [(OWN, 0, 0), (XPANDER, XBP2, XBP2)]              # with filter_type BAND
F_HIGH = [(OWN, 0, 0), (XPANDER, XHP2, XHP2)]              # with filter_type HIGH
F_NOTCH = [(OWN, 0, 0), (XPANDER, XPHASER, XPHASER)]       # with filter_type NOTCH


def osc(kind, *more):
    """The first oscillator's engine and whatever else belongs to it."""
    return [("osc", kind, kind, "C")] + list(more)


def saw(det=(.3, .7)):
    """The unison saw."""
    return osc(SUPERSAW, ("detune", det[0], det[1], "B"))


def va(wave=(0, .4), pw=None):
    """The analogue oscillator between saw and pulse."""
    return osc(VA, ("wave", wave[0], wave[1], "R"), *([("pulse_width", pw[0], pw[1], "B")] if pw else []))


def fm(ratio, index, decay=None):
    """Two operators."""
    return osc(FM, ("fm_ratio", ratio[0], ratio[1], "R"), ("fm_index", index[0], index[1], "B"),
               *([("fm_decay", decay[0], decay[1], "B")] if decay else []))


def wt(tables, pos=(0, 1), move=None):
    """A drawn wavetable: its position along the nouns, and how far the position's envelope moves it."""
    k = osc(WT, ("table", "list:" + ",".join(str(t) for t in tables), None, "R"), ("position", pos[0], pos[1], "B"))
    return k + ([("pos_env", move[0], move[1], "R"), ("pos_decay", move[2], move[3], "B")] if move else [])


def string(edge, place, ring, buzz, tarab):
    """The plucked string (JawariString.h): the plectrum's edge, its place, the ring, the jawari, the sympathetic pair."""
    return osc(STRING_OSC, ("wave", edge[0], edge[1], "R"), ("pulse_width", place[0], place[1], "R"),
               ("fm_decay", ring[0], ring[1], "B"), ("position", buzz[0], buzz[1], "B"), ("pos_lfo_depth", 0, 0, "C"),
               ("mix", tarab[0], tarab[1], "R"))


def body(mix, detune):
    """How wide the unison of a wavetable or an FM voice is (a narrow one sounds like one instrument)."""
    return [("mix", mix[0], mix[1], "R"), ("detune", detune[0], detune[1], "R")]


def two(kind, interval, mix, det=(0, 0)):
    """A second oscillator: its engine, its interval, its share, its cents."""
    return [("osc2", kind, kind, "C"), ("osc2_interval", interval, interval, "C"), ("osc2_mix", mix[0], mix[1], "R"),
            ("osc2_detune", det[0], det[1], "R")]


def flt(cut, res=(.05, .3), env=None, decay=None, kind=None):
    """The filter: its cutoff along the adjectives, its resonance, its envelope, the own filter's response."""
    k = [("cutoff", cut[0], cut[1], "A"), ("resonance", res[0], res[1], "R")]
    if env:
        k.append(("env_amount", env[0], env[1], "R"))
    if decay:
        k.append(("filter_decay", decay[0], decay[1], "B"))
    if kind is not None:
        k.append(("filter_type", kind, kind, "C"))
    return k


def adsr(a, d, s, r):
    """An amplitude envelope of its own."""
    return [("amp_attack", a[0], a[1], "R"), ("amp_decay", d[0], d[1], "B"), ("amp_sustain", s[0], s[1], "R"),
            ("amp_release", r[0], r[1], "B")]


def ins(kind, beats, depth, feedback, mix):
    """The voice's insert: flanger, phaser or the still comb, its period in beats."""
    return [("mod", kind, kind, "C"), ("mod_beats", beats[0], beats[1], "R"), ("mod_depth", depth[0], depth[1], "R"),
            ("mod_feedback", feedback[0], feedback[1], "R"), ("mod_mix", mix[0], mix[1], "R")]


def echo(left, right, send, feedback):
    """The voice's delay: its two times, its send and its feedback."""
    return [("delay_left", left, left, "C"), ("delay_right", right, right, "C"), ("delay_send", send[0], send[1], "R"),
            ("delay_feedback", feedback[0], feedback[1], "R")]


def disp(stages, freq):
    """The all-pass chain: a click becomes a chirp."""
    return [("disperse", stages[0], stages[1], "B"), ("disperse_freq", freq[0], freq[1], "R")]


def G(name, style, nouns, knobs, filters=(), mods=()):
    """A group: its name, its weights (Goa, Full-On, Progressive, Dark Forest, Hi-Tech), its nouns, its sound."""
    return (name, style, [n.strip() for n in nouns.split(",")], dict(knobs=knobs, filters=list(filters), mods=list(mods)))


VIB = lfo(.8, P, .06, .1, rate=(4.8, 6.2), retrig=1, fade=(.3, 1))
SHORT = SHORT_AMP
PLUCKED = adsr((.3, 2), (200, 1000), (0, .08), (100, 450))
CHORD = adsr((.5, 4), (120, 500), (0, .25), (60, 280))
TICK = adsr((.3, 2), (60, 260), (0, .15), (40, 160))

MORE = {}

# ================================================================= the lead
MORE["lead"] = [
    G("Sitar Lead", (4.5, .3, 1, .6, .2), "Varanasi, Rishikesh, Pushkar, Hampi, Jaipur, Udaipur, Mysore, Kochi",
      string((.55, .95), (.05, .2), (700, 2000), (.35, 1), (.35, .9)) + flt((2500, 14000), (.05, .3))
      + adsr((.3, 1.5), (900, 2800), (.7, 1), (150, 500)) + [("glide", 30, 110, "B")] + ins(FLANGER, (16, 48), (.1, .35), (.3, .6), (.25, .5)),
      F_SOFT, [lfo(.8, P, .08, .14, rate=(4.5, 6.2), retrig=1, fade=(.2, .8)), src(.7, VEL, TP, .1, .3)]),
    G("Phased Goa Lead", (5, .5, 1.2, .5, .3), "Moonrise, Full Moon, Night Market, Shoreline, Palm Beach, Sandbar, Bonfire Night, Red Cliff",
      va((0, .3)) + two(O2_VA, UNISON, (.35, .5), (8, 20)) + flt((900, 6000), (.25, .55), (1, 3), (150, 700)) + LEAD_AMP
      + ins(PHASER, (8, 32), (.6, 1), (.35, .75), (.5, .8)),
      F_FAT, [lfo(.6, CUT, .06, .16, sync=BARS4, shape=TRI), VIB, src(.4, VEL, CUT, .1, .25)]),
    G("Reed Lead", (4, .3, .7, 1.2, .2), "Cobra, Charmer, Viper, Python, Adder, Mamba, Anaconda, Basilisk",
      wt([T_REED], (.05, .8)) + body((.1, .4), (.1, .3)) + flt((1500, 9000), (.1, .35)) + adsr((8, 40), (400, 1200), (.75, .95), (120, 400)) + [("glide", 30, 120, "B")],
      F_SOFT, [lfo(.9, P, .08, .13, rate=(4.8, 6.4), retrig=1, fade=(.2, .8)), src(.6, VEL, TP, .1, .3), lfo(.4, LVL, .05, .15, rate=(4, 6))]),
    G("Overtone Lead", (2.5, .3, .8, 3, .4), "Steppe Wind, Altai, Tuva, Throat Song, Jaw Harp, Vargan, Morsing, Harmonic Chant",
      wt([T_OVERTONE], (.1, .9)) + body((.1, .4), (.1, .3)) + flt((2500, 14000), (.05, .25)) + LEAD_AMP,
      F_SOFT, [lfo(1, TP, .15, .4, sync=QUARTER, shape=TRI), VIB, src(.4, RND, TP, .1, .25)]),
    G("Layered Full-On", (.3, 4.5, 1, .3, 1), "Ignition, Afterburn, Full Thrust, Escape Velocity, Liftoff, Orbit Burn, Booster Stage, Re-entry",
      saw((.35, .7)) + two(O2_FM, UP1, (.4, .6)) + [("fm_ratio", 2, 5, "R"), ("fm_index", 1.5, 5, "B"), ("fm_decay", 150, 1200, "B")]
      + flt((1800, 10000), (.1, .35), (1, 3), (100, 500)) + LEAD_AMP,
      F_LOW, [lfo(.5, CUT, .05, .12, sync=BARS4), src(.6, VEL, CUT, .1, .25), src(.4, VEL, FMI, .1, .3)]),
    G("Night Twister", (.4, 3, .3, 2.2, 1), "Twister, Tornado, Whirlwind, Hurricane, Typhoon, Cyclone, Dust Devil, Squall",
      va((0, 1)) + flt((500, 2800), (.4, .7), (.5, 2.5), (80, 400), BAND) + LEAD_AMP + [("glide", 20, 80, "R")],
      F_BAND, [lfo(1, CUT, .15, .35, sync=QUARTER, shape=TRI), lfo(.6, RES, .1, .25, sync=BARS2), src(.5, VEL, CUT, .1, .25)]),
    G("Triplet Gate Lead", (.5, 3.5, .8, .4, 1), "Gallop, Canter, Trot, Stampede, Hoofbeat, Cavalcade, Rodeo, Mustang",
      saw((.35, .7)) + flt((1200, 8000), (.15, .45), (0, 1.5), (150, 600)) + LEAD_AMP,
      F_LOW, [lfo(1, LVL, .5, .9, sync=ET, shape=SAWDN), lfo(.7, CUT, .12, .3, sync=ET, shape=SAWDN), lfo(.3, PAN, .2, .4, sync=HALF)]),
    G("Talking Lead", (.4, 2, .3, 1.5, 3), "Talkbox, Robot, Android, Cyborg, Automaton, Replicant, Vocoder, Droid",
      wt([T_GROWL, T_SOPRANO], (.1, .9)) + body((.2, .6), (.15, .45)) + flt((1500, 9000), (.15, .45)) + LEAD_AMP + [("glide", 15, 70, "R")],
      F_HARD, [lfo(1, TP, .25, .5, sync=EIGHTH, shape=TRI), menv(.5, TP, -.4, .4, decay=(60, 300)), src(.5, VEL, CUT, .1, .25)]),
    G("Airy Twin Saw", (.6, .8, 4, .2, .3), "Gemini, Castor, Pollux, Binary Star, Tandem, Duet, Twofold, Mirror Image",
      va((0, .5)) + two(O2_VA, UP1, (.3, .5), (7, 18)) + flt((500, 2600), (.1, .4), (0, 1), (150, 900), HIGH) + LEAD_AMP + echo(D316, D4, (.3, .5), (.35, .55)),
      F_HIGH, [lfo(.7, CUT, .08, .2, sync=BARS2, shape=TRI), VIB, src(.4, VEL, CUT, -.2, -.1)]),
    G("Organ Lead", (1.5, .4, 3.5, .4, .2), "Jukebox, Parlour, Vaudeville, Boardwalk, Roller Rink, Matinee, Ballroom, Speakeasy",
      wt([T_ORGAN], (0, 1)) + body((0, .4), (0, .25)) + flt((1500, 9000), (.05, .3), (.5, 2), (60, 300)) + adsr((.5, 3), (200, 900), (.4, .8), (50, 220)),
      F_FAT, [lfo(.7, P, .04, .08, rate=(5.5, 7)), lfo(.5, LVL, .05, .2, rate=(5.5, 7)), src(.5, VEL, CUT, .1, .25)]),
    G("Stacked FM Lead", (.6, 1, 3, 1, 1), "Operator, Carrier, Modulator, Sideband, Algorithm, Ratio, Index, Bessel",
      wt([T_STACK], (.02, .5), (.15, .5, 150, 1200)) + body((.1, .5), (.1, .4)) + flt((2500, 13000), (.05, .2)) + LEAD_AMP,
      F_SOFT, [src(.7, VEL, TP, .1, .3), lfo(.6, TP, .05, .2, sync=BARS2, shape=TRI), VIB]),
    G("Insect Lead", (.4, .3, .2, 4.5, 2), "Cicada, Locust, Mantis, Hornet, Scarab, Cricket, Dragonfly, Centipede",
      fm((3, 7), (1.5, 5), (100, 800)) + body((0, .3), (0, .2)) + flt((3000, 15000), (.1, .4)) + LEAD_AMP + [("glide", 20, 90, "R")],
      F_SOFT, [lfo(1, LVL, .4, .8, rate=(16, 36), shape=TRI), lfo(.7, FMI, .15, .4, shape=SH, sync=SIXTEENTH), src(.5, RND, FMI, .1, .3)]),
    G("Swamp Filter Lead", (.6, .4, .3, 4, .8), "Bullfrog, Marsh Light, Will-o'-the-wisp, Swamp Gas, Bog Witch, Tadpole, Mudskipper, Quicksand",
      va((0, 1)) + flt((350, 2200), (.45, .72), (1, 3), (50, 250), BAND) + adsr((1, 8), (250, 800), (.5, .85), (80, 300)),
      F_BAND, [lfo(1, CUT, .15, .35, shape=SH, sync=SIXTEENTH), lfo(.5, CUT, .1, .25, sync=BARS2), src(.5, RND, CUT, .1, .2)]),
    G("Digital Steps", (.2, .7, .3, 1, 4.5), "Binary Code, Hexadecimal, Byte, Nibble, Opcode, Bitstream, Register, Machine Code",
      wt([T_STEPS, T_STAIRS], (.05, .95)) + body((0, .4), (0, .3)) + flt((900, 7000), (.25, .6), (1, 3), (50, 250)) + LEAD_AMP,
      [(PROPHET, 0, 0), (KORG, 0, 0), (OWN, 0, 0)], [lfo(1, TP, .3, .6, shape=SH, sync=SIXTEENTH), lfo(.5, CUT, .15, .3, shape=SH, sync=EIGHTH), src(.5, RND, TP, .1, .3)]),
    G("Folded Lead", (.4, 1, .8, 1.5, 3), "Origami, Crease, Pleat, Paper Fan, Tesseract, Hyperfold, Kirigami, Crumple",
      wt([T_FOLD], (.05, .45), (.2, .6, 100, 900)) + body((.1, .5), (.1, .4)) + flt((2000, 12000), (.05, .3)) + LEAD_AMP,
      F_FAT, [src(.7, VEL, TP, .1, .35), lfo(.7, TP, .08, .25, sync=HALF, shape=TRI), VIB]),
    G("Flanged Twin Lead", (1, 2.5, 1, .5, 1.5), "Slipstream, Contrail, Jetwash, Vapour, Sonic Wake, Tailwind, Mach One, Shockwave",
      wt([T_PAIR], (.1, .9)) + body((.3, .7), (.2, .5)) + flt((1500, 9000), (.1, .35), (.5, 2), (150, 600)) + LEAD_AMP
      + ins(FLANGER, (4, 16), (.5, 1), (.4, .75), (.4, .7)),
      F_LOW, [lfo(1, TP, .2, .45, sync=BAR1, shape=TRI), src(.4, VEL, CUT, .1, .25)]),
]

# ================================================================= the counter: dry, short, answering
MORE["counter"] = [
    G("Low Pass Gate", (3, .3, 2.2, 1, .3), "Bongo, Wooden Drop, Vactrol, Calabash, Acorn, Pebble Drop, Coconut, Log Drum",
      fm((1, 2), (.3, 1.6), (20, 120)) + body((0, .2), (0, .15)) + flt((500, 3500), (0, .15), (1.5, 4), (50, 260)) + TICK,
      [(SEM, 0, .1), (MOOG, 0, 0)], [src(.8, VEL, CUT, .15, .35), src(.5, VEL, FMI, .2, .5), src(.4, RND, CUT, .05, .15)]),
    G("Reed Answer", (3.5, .3, .5, 1, .2), "Shawm, Zurna, Mizmar, Suona, Bombarde, Hornpipe, Crumhorn, Musette",
      wt([T_REED], (.1, .85)) + body((.1, .4), (.1, .3)) + flt((1500, 9000), (.1, .35)) + adsr((3, 14), (150, 500), (.2, .6), (60, 220)),
      F_SOFT, [src(.7, VEL, TP, .1, .35), VIB]),
    G("Jaw Harp Answer", (3, .4, .3, 3, .6), "Jaw Harp, Vargan, Morsing, Kouxian, Khomus, Dan Moi, Guimbarde, Marranzano",
      wt([T_OVERTONE], (.1, .9)) + body((0, .25), (0, .2)) + flt((2000, 12000), (.05, .3)) + adsr((.5, 4), (150, 600), (.1, .4), (60, 260)),
      F_SOFT, [lfo(.9, TP, .2, .5, sync=EIGHTH, shape=TRI), menv(.6, TP, .2, .5, decay=(60, 350)), src(.4, RND, TP, .1, .3)]),
    G("Plucked Answer", (3, .4, 2, .6, .3), "Rabab, Oud, Saz, Bouzouki, Charango, Balalaika, Dutar, Tanbur",
      string((.3, .9), (.08, .4), (250, 1400), (0, .8), (.1, .5)) + flt((2000, 13000), (.03, .2)) + adsr((.3, 1), (400, 1500), (.4, .8), (100, 400)),
      F_FAT, [src(.8, VEL, TP, .1, .3), src(.4, RND, CUT, .05, .15), lfo(.3, PAN, .2, .5, sync=HALF)]),
    G("Organ Answer", (1.5, .5, 3, .4, .2), "Percussive Stop, Quint, Nazard, Tierce, Larigot, Sifflet, Octavin, Bourdon",
      wt([T_ORGAN], (0, 1)) + body((0, .35), (0, .25)) + flt((1200, 8000), (.05, .3), (.5, 2.5), (40, 220)) + SHORT,
      F_FAT, [src(.7, VEL, CUT, .1, .3), lfo(.4, PAN, .2, .5, sync=BAR1)]),
    G("Struck Bar", (1.5, .7, 3.5, .5, .5), "Crotale, Finger Cymbal, Wind Chime, Saron, Bonang, Metallophone, Altar Bell, Vibraphone",
      wt([T_BELL], (.8, .1), (.1, .4, 150, 1000)) + body((0, .25), (0, .15)) + flt((3000, 16000), (.02, .15)) + adsr((.3, 2), (250, 1200), (0, .05), (150, 600)),
      F_SOFT, [src(.7, VEL, TP, -.3, -.1), lfo(.4, PAN, .3, .6, sync=BAR1)]),
    G("Soprano Answer", (1, .7, 3, .6, .2), "Solfege, Vocalise, Descant, Responsory, Aria, Cantabile, Falsetto, Madrigal",
      wt([T_SOPRANO], (0, 1)) + body((.2, .6), (.15, .4)) + flt((2500, 13000), (.05, .25)) + adsr((3, 16), (180, 600), (.2, .5), (80, 300)),
      F_SOFT, [menv(.8, TP, -.45, .45, decay=(60, 350)), src(.5, RND, TP, .1, .3), VIB]),
    G("Bubble Answer", (1.5, .5, .5, 3.5, 1.2), "Drip, Splash, Plop, Puddle, Trickle, Dribble, Sploosh, Water Drop",
      va((0, .6)) + flt((500, 3000), (.4, .7), (2, 4.5), (15, 80)) + TICK + disp((12, 44), (400, 2200)),
      F_HARD, [src(.7, RND, CUT, .1, .3), src(.5, VEL, CUT, .1, .3)]),
    G("Insect Answer", (.3, .3, .2, 4.5, 1.6), "Katydid, Beetle, Earwig, Termite, Ant March, Firebug, Weevil, Grasshopper",
      fm((3, 7), (1.5, 6), (30, 250)) + body((0, .2), (0, .15)) + flt((3500, 16000), (.1, .4)) + adsr((.3, 3), (100, 400), (.1, .4), (50, 200)),
      F_SOFT, [lfo(1, LVL, .4, .85, rate=(18, 38), shape=SQUARE), src(.7, RND, FMI, .2, .5), lfo(.4, PAN, .3, .6, sync=HALF, shape=SH)]),
    G("Growl Answer", (.4, .8, .2, 3.5, 1.5), "Croak, Gnarl, Rasp, Mutter, Snort, Hiss, Gurgle, Bark",
      wt([T_GROWL], (.1, .9)) + body((.1, .4), (.1, .35)) + flt((900, 7000), (.1, .45), (.5, 2.5), (50, 300)) + SHORT,
      F_HARD, [menv(.9, TP, -.5, .5, decay=(50, 300)), src(.6, VEL, TP, .1, .3)]),
    G("Random Digital", (.3, .7, .3, 1, 4.5), "Dice, Raffle, Lottery, Roulette, Coin Toss, Wild Card, Joker, Jackpot",
      wt([T_STEPS], (.2, .8)) + body((.1, .5), (.1, .4)) + flt((1500, 11000), (.1, .4), (.5, 2), (50, 260)) + SHORT,
      [(PROPHET, 0, 0), (OWN, 0, 0)], [src(1, RND, TP, .3, .6), src(.5, RND, PAN, .2, .5)]),
    G("Chip Answer", (.2, .6, .3, .5, 4), "Cartridge, Joystick, Sprite, Power-Up, Extra Life, High Score, Bonus Stage, Arcade",
      wt([T_STAIRS], (.05, .9)) + body((0, .25), (0, .25)) + flt((2500, 14000), (0, .15)) + adsr((.3, 1), (60, 260), (.1, .4), (15, 60)),
      [(OWN, 0, 0)], [menv(.7, P, .18, .32, decay=(8, 26)), lfo(.6, TP, .15, .4, sync=SIXTEENTH, shape=SQUARE)]),
    G("Folded Answer", (.5, 1, 1, 1, 3), "Hinge, Gusset, Seam, Placket, Dart, Hem, Pinch, Tuck",
      wt([T_FOLD], (.02, .3), (.2, .7, 30, 300)) + body((0, .4), (0, .3)) + flt((2000, 12000), (.05, .25)) + SHORT,
      F_SOFT, [src(.8, VEL, TP, .1, .35), lfo(.4, TP, .05, .2, sync=BARS2)]),
    G("Flanged Answer", (.8, 3, 1, .5, 1.2), "Jet, Turbine, Fly-by, Sonic Boom, Afterglow, Propwash, Tailspin, Barrel Roll",
      wt([T_PAIR], (.1, .9)) + body((.2, .6), (.2, .45)) + flt((1500, 10000), (.05, .3), (1, 2.5), (60, 350)) + SHORT
      + ins(FLANGER, (4, 16), (.5, 1), (.4, .75), (.4, .7)), F_LOW, [lfo(.8, TP, .2, .45, sync=BARS2, shape=TRI), src(.5, VEL, CUT, .1, .25)]),
    G("Radio Answer", (.5, 3, .4, 1.5, 1.2), "Walkie-Talkie, Intercom, Megaphone, Tannoy, Dispatch, Cockpit, Control Tower, Mission Control",
      va((0, 1)) + flt((700, 3800), (.35, .62), (.5, 2.5), (40, 300), BAND) + SHORT,
      F_BAND, [src(.7, VEL, CUT, .1, .3), lfo(.7, CUT, .1, .3, sync=BARS2, shape=TRI)]),
    G("Comb Answer", (.8, 1, .6, 2.5, 2), "Drainpipe, Corrugated, Tin Roof, Stovepipe, Culvert, Downpipe, Oil Drum, Radiator",
      fm((1, 3.5), (.8, 3.5), (30, 250)) + body((0, .3), (0, .2)) + flt((3000, 14000), (.05, .3)) + SHORT + ins(COMB, (8, 8), (0, 0), (.5, .85), (.5, .85)),
      F_SOFT, [src(.6, VEL, FMI, .15, .4), src(.4, RND, FMI, .1, .25)]),
]

# ================================================================= the arpeggio (notes of twenty milliseconds)
MORE["arp"] = [
    G("Twin Saw Arp", (1, 3.5, 1, .4, .8), "Relay, Ferris Wheel, Merry-go-round, Roundabout, Windmill, Waterwheel, Tandem Arp, Flywheel",
      va((0, .2)) + two(O2_VA, UNISON, (.4, .5), (8, 20)) + flt((900, 7000), (.15, .45), (1.5, 3.5), (60, 260)) + SHORT,
      F_FAT, [lfo(.9, CUT, .1, .25, sync=BARS4, shape=TRI), src(.5, VEL, CUT, .1, .25)]),
    G("Phased Arp", (4.5, .6, 1.5, .5, .3), "Kaleido Wheel, Peacock, Batik, Tie-Dye, Paisley, Lava Lamp, Oil Projector, Incense",
      va((0, .4)) + two(O2_VA, UNISON, (.3, .5), (6, 16)) + flt((900, 7000), (.2, .5), (1, 3), (80, 350)) + SHORT
      + ins(PHASER, (8, 32), (.6, 1), (.4, .8), (.5, .8)), F_FAT, [src(.5, VEL, CUT, .1, .3), lfo(.5, CUT, .08, .2, sync=BARS2)]),
    G("Plucked Arp", (3.5, .4, 2, .6, .3), "Santur, Qanun, Cimbalom, Kora, Harp Guitar, Autoharp, Aeolian Harp, Dulcimer",
      string((.2, .8), (.08, .45), (400, 1800), (0, .55), (.2, .7)) + flt((1800, 12000), (.03, .2)) + adsr((.3, 1), (400, 1600), (.4, .8), (120, 450)),
      F_FAT, [lfo(.7, TP, .1, .3, sync=BARS4, shape=TRI), src(.7, VEL, TP, .1, .3), lfo(.4, PAN, .3, .6, sync=HALF)]),
    G("Organ Arp", (1.5, .4, 3.5, .3, .2), "Calliope Arp, Barrel Organ, Fairground, Hurdy-Gurdy, Orchestrion, Pianola, Steam Organ, Street Organ",
      wt([T_ORGAN], (0, 1)) + body((0, .35), (0, .25)) + flt((1000, 8000), (.05, .3), (.5, 2.5), (50, 250)) + SHORT,
      F_FAT, [lfo(.8, TP, .1, .35, sync=BARS4, shape=TRI), src(.5, VEL, CUT, .1, .3)]),
    G("Reed Arp", (3.5, .3, .5, 1, .2), "Snake Dance, Pungi, Bansuri, Ney, Minaret, Oasis, Caravan, Dune",
      wt([T_REED], (.05, .85)) + body((.05, .35), (.05, .3)) + flt((1500, 9000), (.05, .3)) + adsr((2, 9), (120, 450), (.2, .5), (50, 200)),
      F_SOFT, [src(.8, VEL, TP, .15, .35), lfo(.6, TP, .1, .3, sync=BARS4, shape=TRI)]),
    G("Struck Arp", (1.5, .7, 3.5, .5, .4), "Gamelan, Vibes, Tubular, Tingsha Arp, Music Box, Celesta, Glass Harp, Handbell",
      wt([T_BELL], (.8, .1), (.1, .35, 150, 900)) + body((0, .25), (0, .15)) + flt((3000, 16000), (.02, .15)) + adsr((.3, 2), (250, 1200), (0, .05), (150, 600)),
      F_SOFT, [src(.7, VEL, TP, -.3, -.1), lfo(.6, PAN, .3, .7, sync=BAR1), lfo(.4, TP, .05, .2, sync=BARS4)]),
    G("Overtone Arp", (2, .3, .6, 3.5, .5), "Formant, Harmonic Series, Flageolet, Partial, Node, Antinode, Eigenmode, Whistle Tone",
      wt([T_OVERTONE], (.05, .95)) + body((0, .3), (0, .25)) + flt((2500, 13000), (.05, .25)) + adsr((.5, 5), (120, 500), (.05, .4), (60, 260)),
      F_SOFT, [lfo(1, TP, .2, .5, sync=BARS2, shape=TRI), src(.6, RND, TP, .1, .3)]),
    G("Dispersed Arp", (.6, 1, .6, 1.5, 3), "Echo Sounder, Depth Charge, Bathyscaphe, Submarine, Periscope, Torpedo, Hydrophone, Sonobuoy",
      va((0, .5)) + flt((1200, 9000), (.05, .3), (1, 3), (40, 200)) + SHORT + disp((8, 36), (500, 3500)),
      F_LOW, [lfo(.8, CUT, .1, .25, sync=BARS4, shape=TRI), src(.5, VEL, CUT, .1, .25)]),
    G("Insect Arp", (.3, .3, .2, 4.5, 1.6), "Beehive, Ant Hill, Wasp Nest, Mosquito, Gnat, Midge, Horsefly, Bumblebee",
      fm((3, 7), (1, 4.5), (30, 250)) + body((0, .2), (0, .15)) + flt((3000, 15000), (.1, .4)) + adsr((.3, 3), (100, 400), (.1, .4), (60, 240)),
      F_SOFT, [lfo(1, LVL, .4, .8, rate=(18, 38), shape=TRI), src(.7, RND, FMI, .2, .5), lfo(.5, FMI, .1, .3, sync=BARS2)]),
    G("Random Digital Arp", (.3, .6, .4, 1, 4.5), "Scatter, Permutation, Anagram, Jumble, Scramble, Randomiser, Bit Shift, Hash",
      wt([T_STEPS], (.2, .8)) + body((.1, .5), (.1, .4)) + flt((1500, 11000), (.1, .45), (.5, 2.5), (50, 260)) + SHORT,
      [(PROPHET, 0, 0), (OWN, 0, 0), (JUNO, 0, 0)], [lfo(1, TP, .3, .6, shape=SH, sync=SIXTEENTH), src(.5, RND, PAN, .2, .5), lfo(.5, CUT, .08, .2, sync=BARS4)]),
    G("Chip Arp", (.3, .6, .3, .5, 4), "Eight-Bit, Joypad, Console, Handheld, Sidescroller, Maze, Pellet, Invader",
      wt([T_STAIRS], (0, .9)) + body((0, .25), (0, .25)) + flt((2000, 13000), (0, .2)) + adsr((.3, 1), (80, 300), (.1, .4), (20, 90)),
      [(OWN, 0, 0)], [lfo(.9, TP, .2, .5, sync=HALF, shape=SQUARE), src(.5, VEL, TP, .1, .3)]),
    G("Folded Arp", (.5, 1, 1.2, 1.2, 2.8), "Zigzag, Chevron, Fishbone, Sawtooth Ridge, Serration, Dogtooth, Bunting, Concertina",
      wt([T_FOLD], (.02, .5)) + body((0, .35), (0, .3)) + flt((1500, 10000), (.03, .25), (.5, 2.5), (60, 300)) + SHORT,
      F_SOFT, [lfo(1, TP, .15, .35, sync=BARS2, shape=TRI), src(.7, VEL, TP, .1, .3)]),
    G("Triplet Arp", (.6, 3.5, 1, .5, 1), "Tarantella, Gigue, Siciliana, Hemiola, Triplet, Shuffle Step, Polka Dot, Waltz",
      va((0, .4)) + flt((1000, 7000), (.15, .45), (1, 3), (60, 260)) + adsr((.3, 3), (150, 500), (.1, .4), (80, 300)) + echo(D316, D38, (.25, .5), (.35, .6)),
      F_LOW, [lfo(1, CUT, .1, .28, sync=QT, shape=SAWDN), lfo(.7, LVL, .2, .5, sync=ET, shape=SAWDN)]),
    G("Telescope Arp", (1, 1.5, 2.5, .8, .7), "Funnel, Aperture, Iris, Keyhole, Slit, Pinhole, Porthole, Spyglass",
      va((0, 1)) + flt((700, 3600), (.35, .68), (.5, 2), (50, 260), BAND) + SHORT,
      F_BAND, [lfo(1, CUT, .2, .45, sync=BARS4, shape=TRI), src(.5, VEL, CUT, .1, .25)]),
    G("Flanged Arp", (1, 3, 1, .5, 1), "Propeller, Rotorblade, Airscrew, Vane, Impeller, Centrifuge, Gyroscope, Ceiling Fan",
      wt([T_PAIR], (.05, .95)) + body((.2, .6), (.2, .45)) + flt((1500, 10000), (.1, .35), (1, 3), (60, 300)) + SHORT
      + ins(FLANGER, (4, 16), (.5, 1), (.4, .75), (.4, .7)), F_LOW, [lfo(.8, TP, .2, .45, sync=BAR1), lfo(.5, CUT, .1, .2, sync=BARS4)]),
    G("Stacked FM Arp", (.6, 1, 3, 1, 1.5), "Molecule, Atom, Isotope, Polymer, Catalyst, Valence, Covalent, Crystal Seed",
      wt([T_STACK], (.02, .55), (.1, .4, 40, 300)) + body((0, .4), (0, .35)) + flt((2000, 13000), (.05, .2)) + SHORT,
      F_SOFT, [lfo(1, TP, .15, .4, sync=BARS4, shape=TRI), src(.6, VEL, TP, .1, .3), lfo(.3, PAN, .3, .6, sync=BAR1)]),
]

# ================================================================= the stab
MORE["stab"] = [
    G("Phased Stab", (4, .7, 1.5, .5, .4), "Temple Hit, Carnival, Marigold, Rangoli, Spice Hit, Sari, Lantern Hit, Firecracker",
      saw((.3, .65)) + flt((900, 7000), (.15, .4), (1, 3), (80, 350)) + CHORD + ins(PHASER, (4, 16), (.5, 1), (.4, .75), (.5, .8)),
      F_FAT, [src(.6, VEL, CUT, .1, .3)]),
    G("Layered Stab", (.4, 4, 1, .3, 1), "Fireworks, Confetti, Pyro, Hands Up, Laser Show, Encore Hit, Showtime, Grand Finale",
      saw((.35, .7)) + two(O2_FM, UP1, (.4, .6)) + [("fm_ratio", 2, 6, "R"), ("fm_index", 2, 6, "B"), ("fm_decay", 30, 250, "B")]
      + flt((1200, 8000), (.1, .3), (1.5, 3.5), (60, 280)) + CHORD, F_LOW, [src(.7, VEL, CUT, .1, .3), src(.4, VEL, FMI, .1, .3)]),
    G("House Organ Stab", (1, .4, 4, .3, .2), "Church Basement, Sunday Hit, Revival, Testify, Soul Stop, Deep Stop, Jackin, Dance Hall",
      wt([T_ORGAN], (0, .9)) + body((0, .4), (0, .3)) + flt((900, 7500), (.05, .3), (1, 3), (50, 260)) + CHORD,
      F_FAT, [src(.7, VEL, CUT, .1, .3), lfo(.3, P, .03, .06, rate=(5.5, 7))]),
    G("Harmonium Stab", (3.5, .3, .8, 1, .2), "Shruti, Accordion, Concertina, Bandoneon, Melodeon, Sheng, Squeezebox, Bellows",
      wt([T_REED], (.05, .8)) + body((.3, .7), (.2, .4)) + flt((1200, 8000), (.05, .3)) + adsr((3, 14), (150, 600), (.1, .4), (80, 320)),
      F_SOFT, [src(.7, VEL, TP, .1, .35), menv(.5, TP, -.3, .3, decay=(60, 350))]),
    G("Soprano Stab", (1.5, 1, 2.5, .5, .3), "Glee, Choral Hit, Hosanna, Anthem Hit, Encomium, Paean, Canticle, Doxology",
      wt([T_SOPRANO], (0, 1)) + body((.4, .8), (.25, .5)) + flt((2000, 12000), (.05, .25)) + adsr((2, 10), (180, 700), (.1, .35), (100, 400)),
      F_SOFT, [menv(.8, TP, -.4, .4, decay=(80, 400)), src(.5, VEL, CUT, .1, .3)]),
    G("Bell Stab", (1.5, .8, 3, .6, .6), "Carillon Hit, Belfry, Campanile, Doorbell, Ship's Bell, Fire Bell, Alarm Clock, Gong Hit",
      wt([T_BELL], (.8, .1), (.1, .4, 100, 900)) + body((.1, .5), (.1, .35)) + flt((2500, 15000), (.02, .2)) + adsr((.3, 2), (250, 1200), (0, .08), (150, 700)),
      F_SOFT, [src(.7, VEL, TP, -.3, -.1), lfo(.3, PAN, .2, .5, sync=BAR1)]),
    G("Filtered Stab", (.8, 1, 4, .4, .4), "Telephone, Basement Hit, Next Room, Behind the Door, Filter House, French Touch, Hallway, Backstage",
      saw((.3, .65)) + flt((500, 3000), (.3, .6), (.5, 2), (80, 400), BAND) + CHORD,
      F_BAND, [lfo(.9, CUT, .15, .35, sync=BARS4, shape=TRI), src(.6, VEL, CUT, .1, .3)]),
    G("Dispersed Stab", (.3, 1.2, .5, 1.2, 3.5), "Zing, Boing, Twang Hit, Ptchew, Whipcrack, Spring Hit, Ricochet Hit, Slinky Hit",
      saw((.2, .5)) + flt((1200, 8000), (.1, .35), (1.5, 3.5), (30, 160)) + adsr((.3, 2), (100, 350), (0, .15), (60, 220)) + disp((16, 56), (500, 3000)),
      F_LOW, [src(.6, VEL, CUT, .1, .3), src(.4, RND, CUT, .05, .2)]),
    G("Folded Stab", (.4, 1, .8, 1.2, 3.5), "Paper Tiger, Card Trick, House of Cards, Envelope, Pop-Up Book, Papercut, Blueprint, Wrapper",
      wt([T_FOLD], (.05, .5), (.2, .6, 40, 300)) + body((.2, .6), (.15, .45)) + flt((1500, 11000), (.05, .3), (.5, 2.5), (60, 300)) + CHORD,
      F_FAT, [src(.8, VEL, TP, .1, .35)]),
    G("Digital Stab", (.2, .7, .4, .8, 4.5), "System Error, Kernel, Reboot, Interrupt, Core Dump, Overflow, Segfault, Blue Screen",
      wt([T_STEPS, T_STAIRS], (.05, .95)) + body((.1, .5), (.1, .4)) + flt((1200, 9000), (.15, .5), (.5, 2.5), (40, 220)) + CHORD,
      [(PROPHET, 0, 0), (KORG, 0, 0), (OWN, 0, 0)], [src(1, RND, TP, .3, .6), lfo(.5, TP, .2, .5, shape=SH, sync=SIXTEENTH), src(.5, VEL, CUT, .1, .3)]),
    G("Overtone Stab", (2, .3, .5, 3.5, .5), "Monk Shout, Cave Hit, Totem Hit, Bone Flute, Hunting Call, Bullroarer, Ritual Hit, War Cry",
      wt([T_OVERTONE], (.05, .95)) + body((.2, .5), (.1, .35)) + flt((2000, 12000), (.05, .3)) + CHORD,
      F_SOFT, [menv(.9, TP, -.5, .5, decay=(60, 350)), src(.5, RND, TP, .1, .3)]),
    G("Comb Stab", (.7, 1, .5, 3, 2), "Boiler, Girder, Scaffold, Manhole, Iron Gate, Rail, Container, Locker",
      fm((1, 3), (1, 4), (30, 250)) + body((.2, .6), (.15, .4)) + flt((2500, 13000), (.05, .3)) + CHORD + ins(COMB, (8, 8), (0, 0), (.5, .85), (.5, .85)),
      F_SOFT, [src(.7, VEL, FMI, .15, .4), src(.4, RND, FMI, .1, .25)]),
    G("Flanged Stab", (1, 3, 1, .5, 1), "Overtake, Drag Race, Pit Stop, Burnout, Checkered Flag, Hairpin, Grid Start, Final Lap",
      saw((.3, .7)) + flt((1500, 9000), (.1, .3), (1, 3), (80, 350)) + CHORD + ins(FLANGER, (2, 8), (.5, 1), (.5, .8), (.4, .7)),
      F_LOW, [src(.7, VEL, CUT, .1, .3)]),
    G("Swelling Stab", (1, 1.2, 3.5, .8, .5), "Inbreath, Rush, Onrush, Backdraft, Suction, Slingshot, Bow Draw, Riptide",
      saw((.35, .7)) + flt((300, 1800), (.1, .4), (2, 4)) + [("filt_attack", 40, 220, "B"), ("filt_sustain", .3, .7, "R")] + adsr((8, 40), (250, 700), (.2, .5), (120, 450)),
      F_LOW, [src(.5, VEL, CUT, .1, .3)]),
    G("Airy Stab", (.7, 1.2, 3.5, .3, .5), "Paper Lantern, Feather Hit, Kite, Dandelion, Balloon, Thistledown, Snowball, Cloudburst",
      saw((.45, .85)) + flt((500, 3000), (.1, .4), (0, 1), (100, 400), HIGH) + CHORD,
      F_HIGH, [lfo(.7, CUT, .08, .25, sync=BARS4, shape=TRI), src(.4, VEL, LVL, .1, .3)]),
    G("Strummed Stab", (3, .4, 1.5, .5, .3), "Strum, Rasgueado, Bazaar Hit, Campfire, Porch, Gypsy Jazz, Tremolo Hit, Tango",
      wt([T_STRING], (.05, .9)) + body((.2, .5), (.15, .4)) + flt((1200, 9000), (.03, .2), (1, 3), (80, 450)) + PLUCKED,
      F_FAT, [src(.8, VEL, TP, .1, .3), src(.4, RND, CUT, .05, .15)]),
]

# ================================================================= the pad
SAWS = two(O2_SAW, UNISON, (.3, .5))   # (a narrow voice brings a wide partner, bank_spec.py)
SLOWS = [lfo(.5, PAN, .2, .45, rate=(.04, .14), shape=SMOOTH)]
MORE["pad"] = [
    G("Phaser Pad", (3.5, .8, 1.5, .8, .5), "Borealis, Australis, Curtain Light, Solar Wind, Magnetosphere, Van Allen, Arcus, Noctilucent",
      saw((.35, .7)) + [("mix", .6, .9, "R")] + flt((900, 6000), (.05, .3)) + PAD_AMP + ins(PHASER, (32, 64), (.6, 1), (.3, .7), (.5, .8)),
      F_LOW, [lfo(.5, CUT, .05, .15, rate=(.02, .09))] + SLOWS),
    G("Drawbar Pad", (1.5, .4, 3.5, .5, .2), "Swell Box, Tremulant, Vox Humana, Celeste Stop, Gedackt, Salicional, Gamba Stop, Dulciana",
      wt([T_ORGAN], (0, 1)) + body((.5, .8), (.3, .5)) + flt((900, 9000), (.02, .15)) + PAD_AMP,
      F_LOW, [lfo(.9, TP, .1, .4, sync=BARS4, shape=TRI), lfo(.5, LVL, .06, .18, rate=(4.5, 6.8))]),
    G("Harmonium Pad", (4, .3, 1, 1.2, .2), "Harmonium, Shruti Box, Bagpipe, Musette Pad, Bandoneon Pad, Melodica, Sheng Pad, Pump Organ",
      wt([T_REED], (.05, .7)) + body((.5, .85), (.3, .5)) + flt((1200, 8000), (.05, .2)) + PAD_AMP,
      F_SOFT, [lfo(.9, TP, .08, .25, sync=BARS2, shape=SMOOTH), lfo(.5, LVL, .05, .15, rate=(.2, .6))] + SLOWS),
    G("Overtone Pad", (2.5, .3, .8, 3.5, .4), "Monastery, Gompa, Prayer Wheel, Himalaya, Plateau, Shrine, Hermitage, Pilgrimage",
      wt([T_OVERTONE], (.05, .85)) + body((.5, .8), (.25, .45)) + flt((2500, 13000), (.03, .2)) + PAD_AMP,
      F_SOFT, [lfo(1, TP, .2, .45, sync=BARS4, shape=TRI)] + SLOWS),
    G("Soprano Pad", (1.5, 1.2, 3.5, .4, .3), "Vesper, Compline, Evensong, Lauds, Magnificat, Kyrie, Sanctus, Benediction",
      wt([T_SOPRANO], (.05, .95)) + body((.5, .85), (.3, .55)) + flt((2000, 12000), (.03, .2)) + PAD_AMP,
      F_SOFT, [lfo(1, TP, .15, .4, sync=BARS4, shape=TRI), lfo(.5, P, .04, .07, rate=(4.5, 5.8), fade=(.5, 1.5))] + SLOWS),
    G("Flanged Pad", (1, 3, 1.2, .6, 1), "Trade Wind, Chinook, Levanter, Bora, Foehn, Jet Stream, Crosswind, Headwind",
      wt([T_PAIR], (.1, .9)) + body((.5, .85), (.3, .55)) + flt((1000, 9000), (.05, .25)) + PAD_AMP + ins(FLANGER, (16, 64), (.6, 1), (.4, .7), (.4, .7)),
      F_LOW, [lfo(.8, TP, .25, .5, rate=(.04, .2), shape=TRI), lfo(.5, CUT, .06, .15, sync=BARS4)]),
    G("Stepped Pad", (.3, .7, .5, 1, 4), "Terrace, Stratum, Plinth, Parapet, Scaffold Pad, Stairwell, Mezzanine, Server Room",
      wt([T_STEPS], (.1, .9)) + body((.5, .85), (.3, .5)) + flt((1200, 9000), (.05, .3)) + PAD_AMP,
      [(PROPHET, 0, 0), (SEM, 0, .1), (OWN, 0, 0)], [lfo(1, TP, .2, .5, sync=QUARTER, shape=SH), lfo(.6, CUT, .1, .25, sync=BARS4, shape=TRI)]),
    G("Bell Pad", (1.5, .8, 3.5, .5, .4), "Carillon Pad, Belfry Pad, Angelus, Tintinnabuli, Chimes, Steeple, Toll, Glass Armonica",
      wt([T_BELL], (.1, .8)) + two(O2_SAW, UNISON, (.25, .45), (-5, 5)) + body((.4, .8), (.3, .5)) + flt((2000, 14000), (.02, .15)) + PAD_AMP,
      F_SOFT, [lfo(.9, TP, .1, .3, sync=BARS2, shape=SMOOTH)] + SLOWS),
    G("Swelling Pad", (.8, 1.5, 3.5, 1, .6), "Groundswell, Breaker, High Tide, Flood Tide, Upwelling, Spring Tide, Long Wave, Rip Current",
      saw((.4, .75)) + [("mix", .7, .95, "R")] + flt((300, 1600), (.1, .35), (2, 4)) + [("filt_attack", 800, 3500, "B"), ("filt_sustain", .7, 1, "R"), ("filt_release", 800, 3000, "R")] + PAD_AMP,
      F_LOW, SLOWS + [lfo(.4, CUT, .04, .1, rate=(.03, .1))]),
    G("Thin Air Pad", (.7, 1, 4, .5, .5), "Contrail Pad, Cirrostratus, Vapour Trail, Ether, Summit Air, Stratosphere, Ozone, Cirrus",
      saw((.5, .85)) + [("mix", .7, .95, "R")] + flt((450, 2600), (.05, .3), (0, .5), None, HIGH) + PAD_AMP,
      F_HIGH, [lfo(1, CUT, .1, .3, sync=BARS4, shape=TRI)] + SLOWS),
    G("Insect Swarm", (.3, .2, .2, 4.5, 1), "Swarm, Night Chorus, Rainforest, Canopy, Mangrove, Leaf Litter, Rotting Log, Nettle Field",
      fm((3, 6), (.6, 2.5), (800, 2000)) + SAWS + body((.7, 1), (.4, .7)) + flt((1800, 9000), (.05, .3)) + PAD_AMP,
      F_SOFT, [lfo(1, LVL, .15, .35, rate=(12, 26), shape=TRI), lfo(1, FMI, .2, .5, shape=SMOOTH, rate=(.1, .7)), lfo(.5, CUT, .1, .25, shape=SMOOTH, rate=(.05, .3))]),
    G("Comb Pad", (.6, .5, .6, 3.5, 1.5), "Cistern, Cooling Tower, Aqueduct, Silo, Gasometer, Water Tower, Ventilation, Boiler Room",
      wt([T_PAIR, T_REED], (.1, .8)) + body((.5, .85), (.3, .5)) + flt((900, 7000), (.05, .3)) + PAD_AMP + ins(COMB, (8, 8), (0, 0), (.5, .85), (.4, .75)),
      F_LOW, [lfo(.8, TP, .15, .4, rate=(.03, .15), shape=SMOOTH), lfo(.6, CUT, .08, .2, rate=(.03, .12))]),
    G("Growl Pad", (.3, .5, .2, 4, 1.5), "Cave Bear, Sleeping Beast, Lair, Den, Burrow, Under the Roots, Hollow Tree, Old Forest",
      wt([T_GROWL], (.05, .8)) + body((.5, .85), (.3, .5)) + flt((500, 4000), (.15, .45)) + PAD_AMP,
      F_HARD, [lfo(1, TP, .2, .45, rate=(.05, .3), shape=SMOOTH), lfo(.6, CUT, .08, .2, rate=(.03, .12))] + SLOWS),
    G("Twin Pulse Pad", (2.5, 1, 2, .7, .6), "Two Moons, Twin Peaks, Twin Rivers, Double Rainbow, Parallel, Symmetry, Reflection, Mirror Lake",
      osc(VA, ("wave", .8, 1, "R"), ("pulse_width", .2, .5, "B")) + body((.8, 1), (.45, .7)) + two(O2_SAW, DOWN, (.25, .45)) + flt((700, 5000), (.05, .25)) + PAD_AMP,
      F_LOW, [lfo(1, PW, .3, .65, shape=TRI, rate=(.1, .6)), lfo(.5, CUT, .06, .16, sync=BARS4)] + SLOWS),
    G("Drifting FM Pad", (.8, .7, 3, 1.2, 1), "Interstellar, Deep Field, Parallax, Dark Nebula, Cosmic Web, Redshift, Heliopause, Oort Cloud",
      wt([T_STACK], (.02, .5)) + body((.5, .85), (.3, .5)) + flt((1500, 11000), (.03, .2)) + PAD_AMP,
      F_SOFT, [lfo(1, TP, .15, .4, rate=(.03, .15), shape=SMOOTH), lfo(.5, CUT, .05, .15, sync=BARS4)] + SLOWS),
    G("Pulsing Twin Pad", (.7, 3.5, 1, .4, 1), "Tidal Clock, Pacemaker, Lighthouse, Semaphore, Metro Line, Conveyor, Assembly Line, Bellows Pad",
      saw((.4, .7)) + two(O2_VA, UP1, (.2, .4), (-6, 6)) + [("mix", .7, .9, "R")] + flt((1200, 8000), (.05, .3)) + PAD_AMP,
      F_LOW, [lfo(1, LVL, -.45, -.25, sync=ET, shape=TRI), lfo(.8, CUT, .08, .2, sync=QUARTER, shape=SAWUP), lfo(.4, CUT, .05, .12, sync=BARS4)]),
]

# ================================================================= the drone
MORE["drone"] = [
    G("Tanpura String", (4.5, .4, 1.5, 1, .2), "Jawari, Kharaj, Pancham, Shadja, Swarmandal, Surbahar, Ektara, Dotara",
      wt([T_STRING], (.3, 1)) + body((.3, .7), (.1, .3)) + flt((900, 7000), (.05, .25)) + DRONE_AMP + ins(FLANGER, (32, 64), (.2, .6), (.3, .6), (.3, .6)),
      F_SOFT, [lfo(1, TP, .2, .5, sync=BARS2, shape=TRI), lfo(.6, LVL, .1, .25, sync=HALF, shape=SAWDN)]),
    G("Harmonium Drone", (3.5, .4, 1.2, 1.2, .2), "Reed Organ, Bagpipe Drone, Hurdy-Gurdy Drone, Squeezebox Drone, Bellows Drone, Pump Drone, Duduk Drone, Launeddas",
      wt([T_REED], (.05, .7)) + body((.3, .7), (.1, .3)) + flt((700, 5000), (.05, .2)) + DRONE_AMP,
      F_SOFT, [lfo(.9, TP, .1, .3, shape=SMOOTH, rate=(.03, .15)), lfo(.5, LVL, .05, .15, rate=(.1, .4))]),
    G("Overtone Drone", (3, .3, .8, 3.5, .4), "Steppe Chant, Cave Monk, Gyuto, Mountain Pass, Yurt, Shaman Song, Stone Circle, Deep Chant",
      wt([T_OVERTONE], (.05, .9)) + body((.2, .5), (.1, .25)) + flt((1800, 10000), (.03, .2)) + DRONE_AMP,
      F_SOFT, [lfo(1, TP, .25, .55, sync=BARS4, shape=TRI), lfo(.4, TP, .1, .25, sync=HALF)]),
    G("Organ Pedal", (1, .6, 3.5, .6, .3), "Pedal Point, Subbass Stop, Contra Bourdon, Resultant, Organ Loft, Nave, Crypt, Buttress",
      wt([T_ORGAN], (0, .8)) + body((.2, .6), (.1, .3)) + flt((400, 4000), (.02, .15)) + DRONE_AMP,
      F_LOW, [lfo(.8, TP, .1, .3, rate=(.02, .1), shape=SMOOTH), lfo(.5, LVL, .05, .15, rate=(.08, .3))]),
    G("Swarm Drone", (.3, .2, .2, 4.5, 1.2), "Locust Cloud, Hive Mind, Night Insects, Cicada Drone, Fly Room, Humming Tree, Nest, Brood",
      fm((2, 5), (.4, 2), (800, 2000)) + two(O2_SAW, UNISON, (.25, .45)) + flt((900, 6000), (.05, .3)) + DRONE_AMP,
      F_SOFT, [lfo(1, LVL, .15, .35, rate=(14, 30), shape=TRI), lfo(1, FMI, .2, .5, shape=SMOOTH, rate=(.05, .4))]),
    G("Comb Drone", (.6, .5, .5, 3.5, 1.5), "Pipeline, Sewer, Storm Drain, Mineshaft, Lift Shaft, Tunnel Drone, Catacomb, Bunker",
      wt([T_PAIR, T_ORGAN], (.05, .8)) + body((.3, .7), (.15, .35)) + flt((600, 5000), (.05, .3)) + DRONE_AMP + ins(COMB, (8, 8), (0, 0), (.5, .85), (.4, .75)),
      F_LOW, [lfo(.9, TP, .15, .4, rate=(.02, .1), shape=SMOOTH), lfo(.6, CUT, .08, .2, rate=(.02, .08))]),
    G("Growl Drone", (.3, .6, .2, 4, 2), "Dragon's Breath, Subway Monster, Engine Growl, Idle Beast, Hunger, Lurker, Old One, Under the Bridge",
      wt([T_GROWL], (.05, .85)) + body((.3, .7), (.15, .35)) + flt((350, 3000), (.15, .45)) + DRONE_AMP,
      F_HARD, [lfo(1, TP, .2, .45, sync=HALF, shape=TRI), lfo(.6, CUT, .08, .2, rate=(.02, .1))]),
    G("Phaser Drone", (3, 1, 1.5, 1, .8), "Orbit Drone, Precession, Libration, Perihelion, Aphelion, Ecliptic, Zodiac, Solstice",
      saw((.2, .5)) + flt((500, 5000), (.05, .3)) + DRONE_AMP + ins(PHASER, (32, 64), (.6, 1), (.4, .8), (.5, .85)),
      F_FAT, [lfo(.5, CUT, .06, .16, rate=(.02, .08))]),
    G("Machine Drone", (.2, .8, .4, 1, 4), "Server Farm, Reactor Hum, Transformer, Substation, Coolant Loop, Data Centre, Mainframe Drone, Power Grid",
      wt([T_STEPS, T_STAIRS], (.05, .9)) + body((.3, .7), (.15, .35)) + flt((500, 5000), (.1, .35)) + DRONE_AMP,
      [(PROPHET, 0, 0), (OWN, 0, 0), (KORG, 0, 0)], [lfo(1, TP, .15, .4, shape=SH, sync=BAR1), lfo(.6, CUT, .08, .2, sync=BARS4, shape=TRI)]),
    G("Soprano Drone", (1.5, .7, 3, .5, .3), "Siren Rock, Lorelei, Nereid, Undine, Sea Cave, Selkie, Mermaid, Calypso",
      wt([T_SOPRANO], (.05, .95)) + body((.4, .8), (.2, .4)) + flt((1200, 8000), (.03, .2)) + DRONE_AMP,
      F_SOFT, [lfo(1, TP, .15, .4, shape=SMOOTH, rate=(.03, .15)), lfo(.4, P, .03, .06, rate=(4.5, 5.8), fade=(1, 3))]),
    G("Pulsing Drone", (.8, 3.5, 1, .6, 1.5), "Generator, Diesel Drone, Rotor Drone, Turbine Hall, Pumping Station, Compressor, Flywheel Drone, Dynamo Drone",
      saw((.2, .5)) + flt((400, 3500), (.1, .4)) + DRONE_AMP,
      F_FAT, [lfo(1, LVL, -.45, -.2, sync=EIGHTH, shape=SAWUP), lfo(.8, CUT, .08, .2, sync=EIGHTH, shape=SAWUP)]),
    G("Stacked FM Drone", (.7, .7, 2.5, 1.5, 1.2), "Molten Core, Convection, Lithosphere, Asthenosphere, Magma Chamber, Hot Spot, Rift Valley, Continental Drift",
      wt([T_STACK], (.02, .45)) + body((.3, .7), (.15, .35)) + flt((800, 7000), (.03, .2)) + DRONE_AMP,
      F_SOFT, [lfo(1, TP, .15, .4, rate=(.02, .1), shape=SMOOTH), lfo(.5, CUT, .05, .15, rate=(.02, .08))]),
]


# ================================================================= the bass
def bs(wave, cut, res, env, dec, extra=()):
    """A bass: its wave, the filter along the adjectives, its resonance, envelope and decay."""
    return [("wave", wave[0], wave[1], "R"), ("cutoff", cut[0], cut[1], "A"), ("resonance", res[0], res[1], "R"),
            ("env_amount", env[0], env[1], "R"), ("filter_decay", dec[0], dec[1], "B")] + list(extra)


def bite(amount, cut, env, decay, drive=(.3, .6), res=(.1, .3)):
    """The mid layer that gives a rolling bass its articulation on small speakers."""
    return [("bite", amount[0], amount[1], "R"), ("bite_cutoff", cut[0], cut[1], "A"), ("bite_env", env[0], env[1], "R"),
            ("bite_decay", decay[0], decay[1], "B"), ("bite_drive", drive[0], drive[1], "R"), ("bite_resonance", res[0], res[1], "R")]


def bamp(d, s, r):
    """The amplitude's decay, sustain and release."""
    return [("amp_decay", d[0], d[1], "B"), ("amp_sustain", s[0], s[1], "R"), ("amp_release", r[0], r[1], "R")]


MORE["bass"] = [
    G("Rubber Roller", (2.5, 2, .5, 1, .8), "Rubber Tyre, Inner Tube, Trampoline Bass, Bouncer, Spacehopper, Basketball, Squash Ball, Elastic Bass",
      bs((0, .3), (180, 700), (.35, .6), (.5, 2), (60, 160)), [(MOOG, 0, 0), (KORG, 0, 0), (OWN, 0, 0)],
      [menv(1, B_CUT, .3, .55, decay=(60, 200), attack=(3, 16)), src(.4, VEL, B_CUT, .1, .2)]),
    G("Plucked Bass", (.8, .6, 4, .4, .5), "Upright, Double Bass, Contrabass, Guitarron, Kontra, Pizzicato, Tea Chest, Washtub",
      bs((0, .25), (180, 800), (0, .2), (2, 4.5), (40, 160)) + bamp((60, 160), (0, .2), (20, 60)) + bite((.2, .5), (300, 1000), (2, 4), (40, 120)),
      [(MOOG, 0, 0), (JUNO, 0, 0), (OWN, 0, 0)], [src(.7, VEL, B_CUT, .15, .3)]),
    G("Held Off-beat", (.6, .4, 4.5, .4, .3), "Long Road, Horizon Line, Cruise Control, Glider, Barge, Slow Boat, Airship, Sail",
      bs((0, .4), (180, 900), (.05, .3), (.5, 2.5), (120, 500)) + bamp((400, 1000), (.7, 1), (50, 140)) + bite((.2, .5), (300, 1200), (1, 2.5), (100, 400)),
      [(JUNO, 0, 0), (SEM, 0, .1), (MOOG, 0, 0)], [lfo(.7, B_CUT, .06, .18, sync=BARS4, shape=TRI)]),
    G("Reedy Pulse", (4, .7, 1, 1, .6), "Clarinet Bass, Didgeri-bass, Serpent, Ophicleide, Bassoon, Contra Reed, Drone Pipe, Rackett",
      [("pulse_width", .08, .28, "B")] + bs((.85, 1), (250, 1000), (.1, .35), (1.5, 4), (50, 180)), [(SEM, 0, .1), (JUNO, 0, 0), (PROPHET, 0, 0)],
      [lfo(.7, B_PW, .15, .35, sync=BARS2, shape=TRI), src(.4, VEL, B_CUT, .1, .2)]),
    G("Biting Full-On", (.4, 5, .4, .4, 1.5), "Bite, Fang, Canine, Incisor, Bear Trap, Shark, Pit Bull, Bulldog",
      bs((0, .25), (200, 800), (.15, .35), (3, 6), (25, 90)) + bite((.7, 1), (900, 2800), (2, 4.5), (40, 110), (.4, .8), (.3, .7)),
      [(OWN, 0, 0), (PROPHET, 0, 0)], [src(.6, VEL, B_CUT, .1, .25)]),
    G("Night Growl", (.3, 3, .2, 2.5, 1), "Dire Wolf, Hyena, Jackal, Wolverine, Panther, Black Mamba, Grizzly, Mastiff",
      bs((.1, .6), (200, 900), (.3, .55), (1.5, 4), (40, 160), [("drive", .4, .8, "R")]) + bite((.5, .9), (500, 1800), (1, 3), (50, 160), (.5, .9), (.2, .6)),
      [(POLIVOKS, 0, .1), (KORG, 0, 0), (DIODE, 0, 0)], [lfo(1, B_CUT, .15, .35, sync=QUARTER, shape=TRI), lfo(.4, B_RES, .1, .2, sync=HALF)]),
    G("Forest Croak", (.4, .3, .2, 5, 1), "Bullfrog Bass, Toadstool, Pond, Heron, Leech, Newt Bass, Catfish, Salamander Bass",
      bs((0, .6), (220, 1000), (.45, .7), (1, 3.5), (30, 130)), [(SEM, .3, .6), (KORG, 0, 0), (XPANDER, XBP2, XBP2)],
      [lfo(1, B_CUT, .12, .3, shape=SH, sync=SIXTEENTH), lfo(.5, B_FMODE, .1, .3, sync=BAR1, shape=TRI)]),
    G("Zap Bass", (.2, 1, .2, 1, 5), "Zapper, Taser, Tesla Coil, Arc Weld, Spark Gap, Fuse, Short Circuit, Voltage",
      bs((0, .5), (220, 900), (.2, .5), (5, 8), (8, 34)) + bamp((60, 180), (.2, .5), (5, 20)) + bite((.5, .9), (800, 2800), (3, 5), (10, 50), (.4, .8), (.3, .7)),
      [(OWN, 0, 0), (DIODE, 0, 0), (PROPHET, 0, 0)], [src(.6, VEL, B_CUT, .15, .3), src(.3, RND, B_CUT, .05, .15)]),
    G("Crushed Bass", (.2, 1, .2, 2, 4), "Concrete, Gravel Pit, Demolition, Rubble, Scrapyard, Car Crusher, Landslide, Quarry",
      bs((.2, .8), (300, 1300), (.15, .45), (1.5, 4), (30, 130), [("drive", .7, 1, "R")]) + bite((.6, 1), (700, 2500), (1.5, 3.5), (30, 120), (.8, 1), (.1, .4)),
      [(WASP, 0, .1), (DIODE, 0, 0), (POLIVOKS, 0, .1)], [src(.5, VEL, B_CUT, .1, .25)]),
    G("Ladder Bass", (2.5, .8, 2.5, .8, .4), "Minimoog, Taurus, Ladder Bass, Transistor Bass, Walnut, Patch Cord, Voltage Bass, Rack Unit",
      bs((0, .5), (120, 600), (.3, .6), (2, 4.5), (60, 260), [("drive", .15, .45, "R"), ("key_track", .7, 1, "R")]), [(MOOG, 0, 0)],
      [src(.6, VEL, B_CUT, .1, .3), lfo(.4, B_CUT, .06, .15, sync=BARS4)]),
    G("Triplet Wobble", (.5, 2.5, .4, 1, 2.5), "Tumble Dryer, Spin Cycle, Washing Machine, Cement Mixer, Paint Shaker, Tumbler, Egg Beater, Outboard",
      bs((0, .5), (200, 900), (.25, .55), (1, 3), (60, 220)), [(MOOG, 0, 0), (PROPHET, 0, 0), (KORG, 0, 0)],
      [lfo(1, B_CUT, .18, .38, sync=ET, shape=SINE), lfo(.4, B_RES, .1, .2, sync=BAR1)]),
    G("Velvet Bass", (.6, .4, 5, .5, .2), "Velvet Curtain, Satin Bass, Cashmere, Velour, Suede, Plush, Felt, Moleskin",
      bs((0, .3), (150, 600), (0, .15), (.5, 2), (80, 300), [("sub", .4, .7, "R"), ("sub_octave", .6, 1, "R"), ("drive", 0, .15, "R")])
      + bite((0, .2), (250, 700), (.5, 2), (60, 200), (0, .3)), [(JUNO, 0, 0), (SEM, 0, 0), (OWN, 0, 0)], [lfo(.6, B_CUT, .05, .15, sync=BARS4, shape=TRI)]),
    G("Octave Bass", (1.5, 2.5, 1, .4, .8), "Ladder Rung, Double Decker, Upstairs, Elevator, Leapfrog, Stilts, Escalator, Two Storeys",
      bs((0, .4), (250, 1100), (.1, .35), (2, 4.5), (40, 160), [("sub", .1, .3, "R"), ("sub_octave", .8, 1, "R")]) + bite((.4, .8), (500, 1800), (2, 4), (40, 130)),
      [(PROPHET, 0, 0), (OWN, 0, 0), (JUNO, 0, 0)], [src(.5, VEL, B_CUT, .1, .25)]),
    G("Vowel Bass", (.6, 1.5, .3, 3, 2.5), "Yoi, Wow, Quack, Mouth Bass, Yawn, Gulp, Chew, Burp",
      bs((0, .7), (250, 900), (.4, .68), (.3, 1.5), (60, 200)), [(SEM, .3, .5), (XPANDER, XBP2, XBP2), (KORG, 0, 0)],
      [menv(1, B_CUT, .35, .65, decay=(60, 260), attack=(10, 60)), src(.5, VEL, B_CUT, .1, .2)]),
    G("Tape Bass", (3, .6, 2, .8, .3), "Reel to Reel, Ferric, Wow and Flutter, Splice, Leader Tape, Capstan, Four-Track, Cassette",
      bs((0, .4), (180, 700), (.1, .4), (1, 3), (70, 260), [("vel_to_cutoff", .6, 1, "R"), ("key_track", .7, 1, "R"), ("drive", .4, .7, "R")]),
      [(JUNO, 0, 0), (MOOG, 0, 0)], [lfo(.8, B_CUT, .06, .16, shape=SMOOTH, rate=(.3, 1.5)), src(.6, VEL, B_CUT, .1, .3)]),
    G("Notch Bass", (.8, 1, .8, 2.5, 2), "Moire Bass, Interference Bass, Phase Bass, Cancellation, Null Point, Standing Wave Bass, Fringe, Diffraction Bass",
      bs((.1, .8), (300, 1200), (.2, .5), (1, 3), (50, 200)), [(XPANDER, XNOTCH, XNOTCH), (SEM, .4, .6), (XPANDER, XPHASER, XPHASER)],
      [lfo(1, B_CUT, .2, .45, sync=BARS2, shape=TRI), src(.4, VEL, B_CUT, .1, .2)]),
]


# ================================================================= the 303
def ac(wave, cut, res, env, dec, drive, extra=()):
    """An acid line: wave, cutoff along the adjectives, resonance along the nouns, envelope, decay, drive."""
    return [("wave", wave[0], wave[1], "R"), ("cutoff", cut[0], cut[1], "A"), ("resonance", res[0], res[1], "B"),
            ("env_amount", env[0], env[1], "R"), ("decay", dec[0], dec[1], "R"), ("drive", drive[0], drive[1], "R")] + list(extra)


MORE["acid"] = [
    G("Long Decay", (4, .4, 1.2, 1, .3), "Sunrise Acid, Slow Burn, Long Fuse, Ember Acid, Incense Stick, Smoulder, Afterimage, Marathon",
      ac((0, .2), (300, 1600), (.5, .78), (2, 4), (700, 1900), (.4, .8), [("amp_decay", 1500, 4000, "R")]), (), [lfo(.6, A_CUT, .08, .2, sync=BARS4, shape=TRI)]),
    G("Short Blip", (.5, 2.5, 2.5, .6, 1.5), "Blip Acid, Ping, Tap Dance, Pinprick, Woodblock Acid, Ticker, Tiptoe, Hopscotch",
      ac((0, .5), (500, 3000), (.3, .6), (2, 4.5), (30, 95), (.15, .5), [("amp_decay", 50, 200, "B")]), (), [src(.7, VEL, A_CUT, .1, .3)]),
    G("Filter Rider", (3.5, 1, 2.5, 1, .5), "Rollercoaster, Big Dipper, Switchback, Surfer, Skateboard, Half-Pipe, Ski Jump, Toboggan",
      ac((0, .3), (350, 1700), (.55, .82), (1.5, 3.5), (120, 400), (.4, .8)), (), [lfo(1, A_CUT, .22, .45, sync=BARS4, shape=TRI)]),
    G("Resonance Rider", (2, 1, 1, 2, 1), "Singing Saw, Kettle Whistle, Wet Finger, Glass Rim, Tuning Fork, Feedback Loop, Theremin Acid, Howl Round",
      ac((0, .4), (400, 2200), (.45, .7), (2, 4), (100, 450), (.3, .7)), (), [lfo(1, A_RES, .15, .3, sync=BARS2, shape=TRI), lfo(.5, A_CUT, .06, .16, sync=BARS4)]),
    G("Dispersed Acid", (.5, 1.5, .5, 1.5, 4), "Zipline, Whiplash, Bullwhip, Slinky Acid, Spring Reverb, Ricochet Acid, Bungee Acid, Tripwire",
      ac((0, .5), (500, 3000), (.4, .75), (2.5, 5), (50, 220), (.4, .8), [("disperse", 10, 48, "B"), ("disperse_freq", 500, 3500, "R")]), (), [src(.6, VEL, A_CUT, .1, .25)]),
    G("Tube Acid", (.6, .8, .3, 3.5, 2), "Test Tube, Bagpipe Acid, Vacuum Tube, Garden Hose, Drinking Straw, Blowpipe, Pipette, Hosepipe",
      ac((0, .5), (350, 2200), (.6, .88), (2, 4), (80, 320), (.4, .8), [("squelch", 1, 1, "C"), ("squelch_start", 3, 14, "B"), ("squelch_time", 50, 140, "R"), ("comb_mix", .7, 1, "R"), ("comb_feedback", .8, .93, "R")]),
      (), [src(.5, RND, A_CUT, .1, .25)]),
    G("Triplet Acid", (.8, 3.5, .5, .8, 1.5), "Galloper, Steeplechase, Horse Race, Jockey, Hurdle, Derby, Show Jump, Bronco",
      ac((0, .3), (450, 2400), (.5, .8), (1, 3), (100, 350), (.5, .9)), (), [lfo(1, A_CUT, .18, .36, sync=ET, shape=SAWDN), lfo(.4, A_PAN, .3, .6, sync=QT)]),
    G("Gated Acid", (.6, 3.5, .6, .6, 1.8), "Portcullis, Turnstile, Lock Gate, Drawbridge, Sluice, Swing Door, Shutter, Toll Gate",
      ac((0, .4), (500, 3200), (.45, .75), (.5, 2), (250, 900), (.5, .9), [("amp_decay", 1200, 3500, "R")]), (), [lfo(1, A_LVL, -.85, -.5, sync=SIXTEENTH, shape=SQUARE), lfo(.6, A_CUT, .1, .25, sync=BARS2)]),
    G("Clean Acid", (1.5, .4, 4.5, .4, .3), "Spring Water Acid, Distilled, Clear Broth, Rainwater, Morning Acid, Glacier Melt, Lemonade, Cucumber",
      ac((0, .5), (350, 2200), (.35, .62), (1.5, 3.5), (120, 500), (0, .2)), (), [lfo(.8, A_CUT, .08, .22, sync=BARS4, shape=TRI), src(.4, VEL, A_CUT, .1, .2)]),
    G("Distorted Square", (.5, 1.5, .2, 2.5, 3.5), "Brick Acid, Cinder Block, Concrete Acid, Bulldozer Acid, Chainsaw, Angle Grinder, Belt Sander, Road Drill",
      ac((.85, 1), (400, 2400), (.55, .85), (1.5, 4), (60, 280), (.88, 1), [("accent", .7, 1, "R")]), (), [src(.5, VEL, A_CUT, .1, .25)]),
    G("Random Acid", (.4, .8, .2, 2, 4), "Fruit Machine, Pinball, Bagatelle, Bingo, Tombola, Scrabble, Pachinko, Slot Machine",
      ac((0, 1), (400, 2400), (.55, .85), (1.5, 4), (50, 250), (.5, .9)), (), [lfo(1, A_CUT, .18, .4, shape=SH, sync=SIXTEENTH), src(.5, RND, A_CUT, .1, .25)]),
    G("Accented", (3.5, 1, .5, 1, .8), "Exclamation, Stress Mark, Staccato, Marcato, Sforzando, Downbeat, Backbeat, Syncopation",
      ac((0, .2), (250, 1400), (.6, .88), (1.5, 3), (80, 260), (.4, .8), [("accent", .9, 1, "R")]), (), [src(1, VEL, A_CUT, .2, .4), src(.6, VEL, A_RES, .05, .15)]),
    G("Slippery Acid", (2, .8, .8, 3.5, .8), "Eel, Banana Skin, Wet Soap, Ice Rink, Oil Spill, Slug, Mudslide, Grease",
      ac((0, .7), (350, 2200), (.5, .8), (1, 3), (200, 700), (.3, .7), [("slide_time", 120, 200, "R")]), (), [lfo(.9, A_CUT, .12, .28, shape=SMOOTH, rate=(.3, 1.5))]),
    G("Ping-Pong Acid", (1.5, .8, 4, .6, .6), "Table Tennis, Squash Court, Racquet, Rally, Volley, Backhand, Topspin, Deuce",
      ac((0, .5), (450, 2600), (.4, .7), (1.5, 3.5), (60, 240), (.2, .6), [("delay_left", D316, D316, "C"), ("delay_right", D38, D38, "C"), ("delay_send", .4, .7, "R"), ("delay_feedback", .5, .75, "R")]),
      (), [lfo(.8, A_PAN, .4, .8, sync=HALF, shape=SQUARE)]),
    G("Yelping Acid", (.5, 1.8, .2, 2.5, 3), "Yelp, Puppy, Coyote, Seagull, Squeaky Toy, Rubber Chicken, Hiccup, Slide Whistle",
      ac((0, .4), (300, 1500), (.55, .82), (0, 1), (100, 400), (.5, .9)), (), [menv(1, A_CUT, .35, .65, decay=(60, 260), attack=(12, 70)), src(.5, VEL, A_CUT, .1, .2)]),
    G("Throbbing Acid", (1, 1.5, .6, 3, 1), "Jungle Drum, Heartbeat Acid, Frog Chorus, Bass Frog, Swamp Pulse, Engine Acid, Paddle Steamer, Generator Acid",
      ac((0, .6), (300, 1100), (.5, .78), (.5, 2), (150, 500), (.5, .9), [("low_cut", 150, 220, "R")]), (), [lfo(1, A_CUT, .15, .32, sync=QUARTER, shape=SAWUP), lfo(.5, A_LVL, .15, .35, sync=EIGHTH, shape=SAWUP)]),
]


# ================================================================= the kick
def ki(start, decay, amp, click, extra=(), engine=0):
    """A kick: where its pitch starts, how fast it lands, how long it rings, how loud its click is."""
    return [("engine", engine, engine, "C"), ("pitch_start", start[0], start[1], "A"), ("pitch_decay", decay[0], decay[1], "B"),
            ("amp_decay", amp[0], amp[1], "B"), ("click_level", click[0], click[1], "R")] + list(extra)


MORE["kick"] = [
    G("Rolling Punch", (.7, 3.5, .8, .5, 1.5), "Speed Bag, Sparring, Ringside, Southpaw, Left Hook, Clinch, Tenth Round, Bell Punch",
      ki((400, 900), (6, 12), (120, 210), (.3, .6), [("punch", .8, 1, "R"), ("punch_decay", 6, 14, "B"), ("drive", .2, .5, "R")])),
    G("Soft Round", (1, .3, 4.5, .6, .2), "Slipper, Moccasin, Sock, Cloud Kick, Marshmallow, Dumpling, Beanbag, Mittens",
      ki((110, 260), (10, 16), (180, 380), (0, .12), [("tone", 1500, 5000, "A"), ("drive", 0, .15, "R"), ("amp_attack", .5, 2, "R"), ("punch", .1, .4, "R")])),
    G("Saturated Body", (.5, 2.5, .4, 1.5, 2.5), "Valve Kick, Tube Amp, Hot Tape, Transformer Kick, Preamp, Red Light, Warm Fuse, Power Amp",
      ki((250, 600), (8, 14), (160, 320), (.2, .5), [("drive", .6, .9, "B"), ("clip", 0, 0, "C"), ("amp_hold", 20, 60, "R"), ("tone", 5000, 14000, "A")])),
    G("Hard Clip", (.2, 1.5, .2, 1.5, 4.5), "Square Peg, Brick Wall, Ceiling, Zero Headroom, Ten Tonne, Sledge Clip, Bolt Gun, Hydraulic",
      ki((300, 800), (6, 12), (110, 220), (.4, .8), [("clip", 1, 1, "C"), ("drive", .45, .85, "B"), ("click_tone", 6000, 12000, "A"), ("click_decay", 1, 4, "R")])),
    G("Wooden", (3, .4, 1, 2, .4), "Cajon, Slit Drum, Teak, Mahogany, Cork, Barrel, Doorframe, Broomstick",
      ki((250, 650), (10, 16), (140, 320), (.4, .8), [("click_tone", 800, 2200, "A"), ("click_decay", 5, 16, "B"), ("tone", 3000, 9000, "A")], engine=1)),
    G("Noise Tick", (.5, 1, 1.8, 1, 2), "Typewriter, Stapler, Ballpoint, Zip Tie, Light Switch, Mousetrap, Turnkey, Snap Button",
      ki((200, 600), (8, 14), (150, 300), (.7, 1), [("click_tone", 8000, 12000, "A"), ("click_decay", .5, 1.6, "R"), ("tone", 12000, 20000, "R")])),
    G("Long Boom", (3, .5, 1.2, 1, .2), "Depth Boom, Avalanche, Rockfall, Geyser Kick, Volcano, Canyon Kick, Echo Valley, Cathedral Kick",
      ki((130, 380), (12, 16), (650, 1300), (.1, .4), [("amp_hold", 10, 40, "R"), ("tone", 3000, 9000, "A")])),
    G("Short Knock", (.3, 1, .5, .8, 4.5), "Knuckle, Door Knock, Domino, Dice Kick, Chess Clock, Drumstick, Ruler, Matchbox",
      ki((350, 950), (5, 9), (70, 140), (.4, .8), [("punch", .6, 1, "R"), ("punch_decay", 2, 6, "R")])),
    G("High Dive", (.6, 3, .6, .7, 2), "Cliff Diver, Springboard, Free Fall, Parachute, Skydive, Bungee Kick, Base Jump, Plunge",
      ki((850, 1500), (5, 9), (160, 300), (.3, .6), [("tone", 8000, 18000, "A"), ("punch", .5, .9, "R")])),
    G("Low Dive", (1, .4, 3, 1.5, .3), "Snorkel, Scuba, Flippers, Wetsuit, Free Diver, Pearl Diver, Diving Bell, Shipwreck",
      ki((80, 190), (10, 16), (220, 480), (.05, .3), [("punch", .2, .5, "R"), ("tone", 2500, 8000, "A")])),
    G("Driven Membrane", (1.2, 1, .4, 3, 1.5), "Oil Barrel, Steel Drum Kick, Dustbin, Water Tank, Bathtub, Boiler Kick, Tin Bath, Rain Barrel",
      ki((200, 600), (9, 15), (180, 400), (.3, .6), [("drive", .45, .85, "B"), ("tone", 4000, 14000, "A")], engine=1)),
    G("Airy Kick", (.5, 1.5, 3, .3, .7), "Hot Air, Wind Tunnel, Windsock, Weather Balloon, Paraglider, Gull Wing, Hang Glider, Open Window",
      ki((220, 600), (7, 13), (150, 300), (.3, .6), [("tone", 14000, 20000, "R"), ("click_tone", 4000, 9000, "A"), ("click_decay", 6, 20, "B"), ("drive", .05, .3, "R")])),
]
