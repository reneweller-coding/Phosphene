"""Phosphene's factory sets (17.10.2026): 512 sets to begin a night with -> Core/src/FactorySetsData.inc.

A Phosphene set starts in a style and runs along an energy arc (compose.arc) over its length (compose.set_minutes);
its tracks blend into each other. The bank's first half has each of the five start styles through the five arcs, ten sets an arc
(250), and six long nights of five hours, the most a set is planned for. A set is what a player would save after an
evening of curating: a seed, its style, its arc, its length, and a few of the composer's knobs drawn near their
defaults -- the tempo's range, a track's length, how much acid, lead, arp, pad and effects, the percussion's density,
the melodies' temperature, the squelches and the gates. The composer picks every track's sounds as always.

Since 01.01.2027 a set also begins in a key, a mode and a tempo of its style: until then all 256 began in F# Phrygian at
145 BPM, and a mode was kept for an hour. The modes' weights are the style profiles' (Form.cpp, Profiles), the tempos
their centres and ranges, and the keys those whose bass root lies between D and B under 62 Hz, where the kick leaves room.

**The second half** (01.01.2027). The first one's sets lie near the knobs' defaults: every one of them has some of
everything. These 256 go to the edges: ten characters from each of the five styles -- the acid line alone, the melody, the
arpeggio, space without drums to speak of, drums without much else, a stripped night, one full of voices and places, tracks of
four minutes through all styles, tracks of twelve in one, the rarer modes -- and six more long nights. CANDIDATES of each are
drawn, composed and described, and spread.py takes those that lie farthest from the first 256 and from each other
(chosen.json keeps which):

    python Tools/sets/make_sets.py --choose bin/msvc/phos_plandump.exe

Only needed when the characters change or the composer plays something else altogether. The tempi stay in the styles' own
windows, and no voice is set higher.

Every set a name of its own (two words of light, geometry and ritual), drawn without repeats; the draws are seeded, so
the bank is the same every time. A set plays exactly its length (the plan fills compose.set_minutes), so the table
carries it without measuring.

    python Tools/sets/make_sets.py
"""
import json
import math
import pathlib
import random
import re
import sys

import spread

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Core" / "src" / "FactorySetsData.inc"
CHOSEN = pathlib.Path(__file__).resolve().parent / "chosen.json"
DESCRIBED = ROOT / "work" / "sets_described.txt"

STYLES = ["Goa", "Full-On", "Progressive", "Dark Forest", "Hi-Tech"]
ARCS = {   # ArcNames with the lengths each is played at, minutes
    "Warm-up": [45, 60, 90, 120],
    "Peak-Time": [45, 60, 90, 120],
    "Morning": [60, 90, 120, 180],
    "Closing": [45, 60, 90, 120],
    "Flat": [30, 45, 60, 90],
}
PER_ARC = 10
START = {   # a style's tempo, its range, and the weights of its modes (Form.cpp, Profiles)
    "Goa": (145.0, 3.0, [0.15, 0.20, 0.15, 0.30, 0.15, 0.05]),
    "Full-On": (144.0, 2.0, [0.30, 0.25, 0.15, 0.15, 0.05, 0.10]),
    "Progressive": (136.5, 1.5, [0.35, 0.10, 0.05, 0.05, 0.00, 0.45]),
    "Dark Forest": (151.5, 3.5, [0.20, 0.40, 0.25, 0.10, 0.05, 0.00]),
    "Hi-Tech": (165.0, 4.0, [0.20, 0.35, 0.25, 0.15, 0.05, 0.00]),
}
SCALES = ["Aeolian", "Phrygian", "Harmonic Minor", "Phrygian Dominant", "Double Harmonic", "Dorian"]
KEYS = {"D": 1, "D#": 2, "E": 4, "F": 5, "F#": 6, "G": 6, "G#": 4, "A": 3, "A#": 1, "B": 1}
LONG = "Long night"
LONG_ARCS = ["Peak-Time", "Morning", "Warm-up", "Peak-Time", "Morning", "Closing"]

FIRST = ["Fractal", "Prism", "Lucid", "Astral", "Spiral", "Mystic", "Solar", "Ultraviolet", "Infrared", "Liquid",
         "Electric", "Cosmic", "Lotus", "Jungle", "Mandala", "Neon", "Quantum", "Crystal", "Dream", "Ancient", "Sacred",
         "Hidden", "Twisted", "Burning", "Glowing", "Tribal", "Phantom", "Ether", "Plasma", "Nebula", "Vortex",
         "Serpent", "Desert", "Forest", "Temple", "Galactic", "Orbital", "Morphic", "Sonic", "Golden", "Emerald",
         "Indigo", "Velvet", "Silver", "Hyper", "Inner", "Outer", "Endless"]
SECOND = ["Gateway", "Spiral", "Vision", "Dimension", "Portal", "Ritual", "Journey", "Pulse", "Garden", "Machine",
          "Signal", "Frequency", "Matrix", "Labyrinth", "Oracle", "Mantra", "Dragon", "Sunrise", "Eclipse", "Equinox",
          "Dawn", "Nexus", "Fields", "Code", "Geometry", "Rain", "Fire", "Tribe", "Gathering", "Awakening", "Paradox",
          "Echo", "Sphere", "Horizon", "Wave", "Bloom", "Waters", "Visions", "Circuit", "Ascent", "Spectrum",
          "Mirage", "Kingdom", "Engine", "Flight", "Current", "Totem", "Sanctuary"]


def length_text(minutes):
    """A set's length as people say it."""
    if minutes < 60 or minutes % 60:
        return f"{minutes} min"
    h = minutes // 60
    return "1 hour" if h == 1 else f"{h} hours"


def names(rng, count, first=None, second=None, seen=()):
    """Two words each, never the same word twice in a name, never a name twice."""
    out, seen = [], set(seen)
    while len(out) < count:
        a, b = rng.choice(first or FIRST), rng.choice(second or SECOND)
        if a == b or a + " " + b in seen:
            continue
        seen.add(a + " " + b)
        out.append(a + " " + b)
    return out


def first_half():
    """The first 256 sets: (name, style, group, note, text, seconds)."""
    rng = random.Random(17102029)
    own = random.Random(1012027)   # the start's draws, so that the older ones keep their place
    plan = []
    for s, style in enumerate(STYLES):
        for arc, lengths in ARCS.items():
            for k in range(PER_ARC):
                plan.append((style, arc, arc, lengths[k % len(lengths)]))
        # its long nights after its arcs (one each, Goa two), so the browser lists them under the style
        for k, arc in enumerate(LONG_ARCS):
            if k % len(STYLES) == s:
                plan.append((style, LONG, arc, 300))
    out = []
    for (style, group, arc, minutes), name in zip(plan, names(rng, len(plan))):
        knobs = [
            ("compose.set_minutes", f"{minutes}"),
            ("compose.tempo_range", f"{rng.uniform(0.5, 3.0):.1f}"),
            ("compose.track_bars", f"{rng.choice([192, 224, 256, 288, 320])}"),
            ("compose.track_variation", f"{rng.uniform(0.35, 0.7):.2f}"),
            ("compose.acid_amount", f"{rng.uniform(0.4, 0.85):.2f}"),
            ("compose.lead_amount", f"{rng.uniform(0.35, 0.7):.2f}"),
            ("compose.arp_amount", f"{rng.uniform(0.35, 0.7):.2f}"),
            ("compose.pad_amount", f"{rng.uniform(0.5, 0.85):.2f}"),
            ("compose.sfx_amount", f"{rng.uniform(0.5, 0.85):.2f}"),
            ("compose.perc_density", f"{rng.uniform(0.45, 0.75):.2f}"),
            ("compose.melody_temperature", f"{rng.uniform(0.85, 1.2):.2f}"),
            ("compose.squelch_chance", f"{rng.uniform(0.15, 0.45):.2f}"),
            ("compose.gate_chance", f"{rng.uniform(0.2, 0.5):.2f}"),
        ]
        centre, spread, modes = START[style]
        knobs += [
            ("compose.key", own.choices(list(KEYS), list(KEYS.values()))[0]),
            ("compose.scale", own.choices(SCALES, modes)[0]),
            ("compose.bpm", f"{round(2 * own.uniform(centre - spread, centre + spread)) / 2:.1f}"),
        ]
        seed = rng.randrange(1, 2 ** 31)
        text = ["phosset 2", f"seed={seed}", f"style={style}", f"arc={arc}"]
        text += [f"{k}={v}" for k, v in knobs]
        note = length_text(minutes) + (f", {arc} from {style}" if group == LONG else f", from {style}")
        out.append((name, style, group, note, "\n".join(text) + "\n", minutes * 60.0))
    return out


# ---------------------------------------------------------------- the second half (01.01.2027)

FIRST_2 = ["Iridescent", "Opal", "Turquoise", "Amber", "Crimson", "Saffron", "Coral", "Obsidian", "Lunar", "Stellar",
           "Tropical", "Arctic", "Monsoon", "Volcanic", "Submerged", "Floating", "Folding", "Breathing", "Dancing",
           "Whispering", "Humming", "Wandering", "Forgotten", "Parallel", "Recursive", "Elastic", "Magnetic", "Organic",
           "Synthetic", "Barefoot", "Nomadic", "Himalayan", "Amazonian", "Saharan", "Balearic", "Arambol", "Full Moon",
           "New Moon", "Midnight", "Sunrise", "Seventh", "Ninth", "Third Eye", "Double", "Hollow", "Radiant", "Feral",
           "Gentle"]
SECOND_2 = ["Beach", "Canopy", "River", "Canyon", "Grove", "Cave", "Shore", "Summit", "Bazaar", "Caravan", "Carnival",
            "Ceremony", "Pilgrimage", "Procession", "Trance", "Reverie", "Mirror", "Kaleidoscope", "Lantern", "Lens",
            "Helix", "Lattice", "Membrane", "Pollen", "Seed", "Root", "Spore", "Mycelium", "Firefly", "Chameleon", "Jaguar",
            "Python", "Hummingbird", "Octopus", "Beetle", "Moth", "Comet", "Meteor", "Satellite", "Antenna", "Transmission",
            "Telepathy", "Hypnosis", "Alchemy", "Theorem", "Riddle", "Cipher", "Afterglow"]
PER_CHARACTER = 5
CANDIDATES = 24
CHARACTERS = {
    "Acid": "the acid line instead of a lead",
    "Anthems": "melodies with an answer, wide pads, little acid",
    "Arpeggios": "arpeggios, stabs and gates instead of a lead",
    "Space": "pads, drones and places, few drums",
    "Percussion": "the drums lead, an acid line and stabs beside them",
    "Stripped": "kick, bass and the acid line, a pad now and then",
    "Voices and places": "voices, the jungle, the field",
    "Short tracks": "a new track every four minutes, through all styles",
    "Long tracks": "tracks of eight minutes, one style",
    "Rare modes": "the modes the style seldom has",
}
RARE = {   # the modes a style's sets seldom begin in
    "Goa": ["Dorian", "Double Harmonic", "Harmonic Minor"], "Full-On": ["Double Harmonic", "Dorian", "Phrygian Dominant"],
    "Progressive": ["Harmonic Minor", "Phrygian Dominant", "Phrygian"],
    "Dark Forest": ["Double Harmonic", "Phrygian Dominant", "Harmonic Minor"],
    "Hi-Tech": ["Double Harmonic", "Phrygian Dominant", "Harmonic Minor"],
}
BASSES = {   # the bass figures a whole set may keep to; else the composer's choice
    "Goa": ["Rolling", "Gallop", "Offbeat"], "Full-On": ["Rolling", "Gallop", "Triplet"], "Progressive": ["Offbeat", "Skip"],
    "Dark Forest": ["Rolling", "Skip", "Triplet"], "Hi-Tech": ["Rolling", "Gallop", "Triplet"],
}
# Above 0 an amount only says how often a voice plays between the drops, in the drops it plays all the same; at 0 the whole
# set does without it. So a character leaves voices out: an amount under its number here is 0.
LEAVES_OUT = {
    "Acid": dict(lead_amount=1.0, arp_amount=0.15, stab_amount=0.4),
    "Anthems": dict(acid_amount=0.2),
    "Arpeggios": dict(lead_amount=1.0, acid_amount=0.25),
    "Space": dict(acid_amount=0.3, arp_amount=0.3, stab_amount=1.0),
    "Percussion": dict(lead_amount=1.0, arp_amount=1.0, drone_amount=0.5),
    "Stripped": dict(lead_amount=1.0, arp_amount=1.0, stab_amount=1.0, drone_amount=1.0),
}
KNOB = re.compile(r"(?!seed=)([^=#]+)=(.*)")


def second_half_candidates():
    """The cells of the second half: [(style, group, how many are taken, [(note, text, seconds), ...]), ...]."""
    rng = random.Random(1012029)
    u = rng.uniform
    cells = []

    def member(style, name, lengths):
        centre, spread_, modes = START[style]
        minutes, arc = rng.choice(lengths), rng.choice(list(ARCS))
        k = dict(acid_amount=u(0.3, 0.8), lead_amount=u(0.3, 0.7), arp_amount=u(0.3, 0.7), pad_amount=u(0.4, 0.8),
                 sfx_amount=u(0.4, 0.85), perc_density=u(0.4, 0.75), melody_temperature=u(0.85, 1.2),
                 squelch_chance=u(0.1, 0.5), gate_chance=u(0.1, 0.5), track_variation=u(0.3, 0.8), sound_variation=u(0.3, 1.0),
                 tempo_range=u(0.5, 3.0), track_bars=rng.choice([192, 224, 256, 288, 320]), stab_amount=u(0.2, 0.7),
                 drone_amount=u(0.3, 0.8), scale=rng.choices(SCALES, modes)[0])
        if name == "Acid":
            k.update(acid_amount=u(0.95, 1.0), squelch_chance=u(0.65, 1.0), lead_amount=u(0.0, 0.2), arp_amount=u(0.0, 0.25),
                     pad_amount=u(0.25, 0.6))
        elif name == "Anthems":
            k.update(lead_amount=1.0, counter_amount=1.0, arp_amount=u(0.5, 0.9), pad_amount=u(0.85, 1.0),
                     acid_amount=u(0.05, 0.35), lead_density=rng.choice(["Auto (Style)", "Medium", "Dense"]),
                     counter_mode=rng.choice(["Echo", "Answer", "Timbral", "Hocket"]))
        elif name == "Arpeggios":
            k.update(arp_amount=1.0, stab_amount=u(0.7, 1.0), gate_chance=u(0.65, 1.0), lead_amount=u(0.0, 0.2),
                     acid_amount=u(0.05, 0.4))
        elif name == "Space":
            k.update(pad_amount=1.0, drone_amount=1.0, sfx_amount=u(0.85, 1.0), bed_density=u(1.4, 2.0),
                     field_density=u(1.3, 2.0), perc_density=u(0.1, 0.3), lead_amount=u(0.05, 0.4), acid_amount=u(0.1, 0.45),
                     arp_amount=u(0.1, 0.5))
        elif name == "Percussion":
            k.update(perc_density=u(0.92, 1.0), perc_variation=u(0.85, 1.0), lead_amount=u(0.0, 0.2), arp_amount=u(0.0, 0.25),
                     pad_amount=u(0.1, 0.35), stab_amount=u(0.5, 1.0), sfx_amount=u(0.3, 0.6))
        elif name == "Stripped":
            k.update(acid_amount=u(0.3, 0.7), lead_amount=u(0.0, 0.1), arp_amount=u(0.0, 0.15), pad_amount=u(0.1, 0.4),
                     drone_amount=u(0.0, 0.25), stab_amount=u(0.0, 0.2), sfx_amount=u(0.2, 0.4), perc_density=u(0.25, 0.5),
                     counter_amount=0.0, field_density=u(0.0, 0.5))
        elif name == "Voices and places":
            k.update(voice_density=u(1.6, 2.0), field_density=u(1.6, 2.0), bed_density=u(1.2, 2.0), sfx_amount=1.0)
        elif name == "Short tracks":
            k.update(track_bars=rng.choice([144, 160]), track_variation=u(0.8, 1.0), sound_variation=1.0, style_mix="All",
                     tempo_range=u(2.0, 4.0))
        elif name == "Long tracks":
            k.update(track_bars=rng.choice([384, 416, 448, 512]), track_variation=u(0.6, 1.0), style_mix="Off",
                     tempo_range=u(0.0, 1.0))
        elif name == "Rare modes":
            k.update(scale=rng.choice(RARE[style]), pitch_entropy=rng.choice(["Medium", "High"]),
                     melody_temperature=u(1.15, 1.45))
        for voice, least in LEAVES_OUT.get(name, {}).items():
            k[voice] = k[voice] if k[voice] >= least else 0.0
        if "style_mix" not in k:
            k["style_mix"] = rng.choices(["Walk", "Off", "All"], [0.6, 0.25, 0.15])[0]
        if rng.random() < 0.3:
            k["bass_pattern"] = rng.choice(BASSES[style])
        k["key"] = rng.choices(list(KEYS), list(KEYS.values()))[0]
        k["bpm"] = f"{round(2 * u(centre - spread_, centre + spread_)) / 2:.1f}"
        k = {a: b if isinstance(b, str) else f"{b}" if isinstance(b, int) else f"{b:.2f}" for a, b in k.items()}
        text = ["phosset 2", f"seed={rng.randrange(1, 2 ** 31)}", f"style={style}", f"arc={arc}",
                f"compose.set_minutes={minutes}"] + [f"compose.{a}={b}" for a, b in k.items()]
        what = CHARACTERS.get(name, "the whole night")
        return f"{length_text(minutes)}, {arc} from {style}: {what}", "\n".join(text) + "\n", minutes * 60.0

    for s, style in enumerate(STYLES):
        for name in CHARACTERS:
            lengths = [60, 90, 120, 180] if name == "Long tracks" else [30, 45, 60, 75, 90, 150]
            cells.append((style, name, PER_CHARACTER, [member(style, name, lengths) for _ in range(CANDIDATES)]))
        nights = 2 if s == 4 else 1   # (the first half has Goa twice)
        cells.append((style, LONG, nights, [member(style, LONG, [210, 240, 270]) for _ in range(CANDIDATES // 2)]))
    return cells


# What a character shows itself by: only the half of its candidates that has the most of it is taken from.
SHOWS = {
    "Acid": lambda d: d["cov"][ACID] - d["cov"][LEAD],
    "Anthems": lambda d: d["cov"][LEAD] + d["cov"][COUNTER],
    "Arpeggios": lambda d: d["cov"][ARP] + 0.5 * d["cov"][STAB],
    "Space": lambda d: d["cov"][PAD] + d["cov"][DRONE] - 0.1 * d["cov"][PERC] * d["rate"][PERC],
    "Percussion": lambda d: d["cov"][PERC] * d["rate"][PERC],
    "Stripped": lambda d: -sum(d["cov"][v] for v in (ACID, LEAD, COUNTER, ARP, STAB, PAD, DRONE)),
    "Voices and places": lambda d: d["cov"][VOCAL] + d["cov"][FIELD],
    "Short tracks": lambda d: d["pieces"] / d["secs"],
    "Long tracks": lambda d: -d["pieces"] / d["secs"],
}
KICK, BASS, PERC, ACID, LEAD, COUNTER, ARP, STAB, PAD, DRONE, SFX, TEXTURE, VOCAL, FIELD = range(14)   # PartE (Score.h)
SHOWN = ((1, "BPM"), (4, "tracks an hour"), (5, "drum hits a bar"), (7, "acid"), (8, "lead"), (10, "arpeggio"), (12, "pad"))


def features(d, knobs):
    """A set's numbers for spread.py: what is heard of it (Describe.h)."""
    cov, rate = d["cov"], d["rate"]
    f = [1.5 * math.log(d["secs"]), d["bpm"][0], d["bpm"][0], d["bpm"][2] - d["bpm"][1],
         60.0 * d["pieces"] / (d["secs"] / 60.0), cov[PERC] * rate[PERC], cov[PERC] * rate[PERC], cov[ACID], cov[LEAD],
         cov[COUNTER], cov[ARP], cov[STAB], cov[PAD], cov[DRONE], cov[SFX] * rate[SFX], cov[TEXTURE], cov[VOCAL], cov[FIELD],
         rate[LEAD], rate[ACID], rate[ARP], rate[BASS], d["pit"][BASS]]
    return f + [0.7 * x for x in d["styles"]] + d["modes"] + d["arc"] + [float(knobs.get("compose.sound_variation", 0.5))]


def good(d):
    """Whether a set may be taken: beside the kick, the bass and the drums something plays in most of it."""
    return sum(d["cov"][v] for v in (ACID, LEAD, ARP, STAB, PAD, DRONE)) > 0.5


def knobs_of(text):
    """The knobs a set's text names."""
    return dict(KNOB.match(line).groups() for line in text.splitlines() if KNOB.match(line))


def choose(tool):
    """Composes and describes every candidate, takes the farthest of each cell, and writes chosen.json."""
    old, cells = first_half(), second_half_candidates()
    texts = [row[4] for row in old] + [m[1] for cell in cells for m in cell[3]]
    described = spread.describe(tool, texts, 8, str(DESCRIBED))
    values = [features(d, knobs_of(t)) for d, t in zip(described, texts)]
    points = spread.points(values)
    first = points[:len(old)]
    groups, at = [], len(old)
    for _, name, count, members in cells:
        may = [i for i in range(len(members)) if good(described[at + i])]
        if name in SHOWS:
            may.sort(key=lambda i: -SHOWS[name](described[at + i]))
            may = sorted(may[:max(count + 2, len(may) // 2)])
        groups.append((count, [(i, points[at + i]) for i in may]))
        at += len(members)
    taken = spread.choose(first, groups)
    with open(CHOSEN, "w", encoding="utf-8", newline="\n") as f:
        json.dump([sorted(i for i, _ in t) for t in taken], f)
        f.write("\n")
    new, at = [], len(old)
    for t, (_, _, _, members) in zip(taken, cells):
        new += [at + i for i, _ in t]
        at += len(members)
    near = spread.nearest(first + [points[i] for i in new])
    print(f"nearest neighbour, median: the first 256 among themselves {spread.median(spread.nearest(first)):.2f}, the new ones "
          f"among all {spread.median(near[len(first):]):.2f}, the least of these {min(near[len(first):]):.2f}")
    for k, what in SHOWN:
        a, b = [v[k] for v in values[:len(old)]], [values[i][k] for i in new]
        print(f"  {what}: {min(a):.2f} to {max(a):.2f} before, {min(b):.2f} to {max(b):.2f} in the new ones")


def second_half(seen):
    """The second 256 sets, as chosen.json has them: (name, style, group, note, text, seconds)."""
    rng = random.Random(1012031)
    rows = []
    for (style, group, _, members), picks in zip(second_half_candidates(), json.load(open(CHOSEN, encoding="utf-8"))):
        rows += [(style, group, *members[i]) for i in picks]
    return [(name, *row) for name, row in zip(names(rng, len(rows), FIRST_2, SECOND_2, seen), rows)]


def sets():
    """The 512 sets, a style's together and in it a group's: (name, style, group, note, text, seconds)."""
    rows = first_half()
    rows += second_half({row[0] for row in rows})
    order = list(ARCS) + [LONG] + list(CHARACTERS)
    return sorted(rows, key=lambda row: (STYLES.index(row[1]), order.index(row[2])))


def c_string(s):
    """A C string literal, a line of the set to a line of the source."""
    lines = s.split("\n")
    parts = [line.replace("\\", "\\\\").replace('"', '\\"') + "\\n" for line in lines[:-1]]
    return "\n".join(f'      "{p}"' for p in parts)


def main():
    if "--choose" in sys.argv:
        choose(sys.argv[sys.argv.index("--choose") + 1])
        return
    rows = sets()
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("// The factory's sets (FactorySets.h), written by Tools/sets/make_sets.py -- not by hand.\n")
        for name, style, group, note, text, seconds in rows:
            f.write(f'    {{ "{name}", "{style}", "{group}", "{note}",\n{c_string(text)},\n      {seconds:.1f} }},\n')
    print(f"{len(rows)} sets -> {OUT}")


if __name__ == "__main__":
    main()
