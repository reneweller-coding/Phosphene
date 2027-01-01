/**
 * @file Melody.h
 * @brief The melodic layer of a track: chords, acid line, lead phrases, arpeggios and when each plays.
 *
 * Everything is decided once per track from its seed (MelodyPlan) and then played bar by bar, so a
 * track has an identity -- its acid riff, its lead motif, its arp -- that returns and varies instead of
 * being redrawn every bar.
 *
 * **Harmony.** Four chords of two or four bars each, on the degrees of the track's scale. Chord changes
 * follow the chord-root successions measured bar by bar in the arp loops of the corpus (Corpus.h):
 * at a change the chord stays with probability 0.35, otherwise the next root is drawn from the corpus
 * successions with the chord kept removed, among the roots the scale offers. (The corpus keeps its
 * chord in 88 % of bars; used as it is, nearly every progression would be the tonic alone.)
 *
 * **Pitches** are drawn from the corpus pitch model of the role (Witten-Bell order 2) under constraints,
 * by exact constrained sampling (Pachet and Roy 2011): scale tones inside the register, chord tones on
 * strong sixteenths (every eighth step) for lead and arp, the root at the start of an acid line and a
 * chord tone at the end of a lead phrase. **Rhythm** comes from the corpus onset and length counts per
 * sixteenth step of the same role.
 *
 * **Acid.** A one- or two-bar cell A and its variations A' and A'', each redrawing one or two notes
 * of the one before from the model given their neighbours (the same sampler with every other note
 * fixed); A' also moves one accent. A A A' A'' per phrase, and a second set of cells after the
 * track's first breakdown. The corpus carries no usable accents or slides (a MIDI loop rarely
 * records them), so these are design values, set by the genre rules below.
 *
 * **Lead.** An eight-bar phrase A A' B A'': A is a two-bar motif; A' keeps its rhythm and every note
 * that still fits the new chords, redrawing only strong notes that do not; B has its own rhythm and
 * continues from A'; A'' is A again with its last notes redrawn towards a chord tone at the end. Two
 * phrases per track, alternating by eight bars.
 *
 * **Arp.** One bar per chord, every sixteenth, a low anchor under a high stream of sus2 / sus4 / add9
 * tones: up, down, up-down, Euclidean or polymetric, or drawn from the corpus arp model inside those
 * streams (see the genre rules below).
 *
 * **One harmony (29.12.2026, MelodyFit.cpp).** The cells are written against the tonic, or the arp's against its slot's
 * chord; what sounds is each of them played over the bar's own chord (harmonyAt), which pad, bass, drone and stab read as
 * well: long and stressed notes are chord tones, a short one outside steps into the chord. The lead breathes every second,
 * fourth or eighth bar on a held tone and may pick up into its phrase; the lines play in passages (Form.cpp).
 *
 * **Layers.** Which parts play in which bar is no longer decided here. Since Phase 5 the
 * instrumentation matrix of the form grammar (Form.h) answers that per bar from the section type and
 * the energy arc; this file only builds the material and plays the bar it is handed. Since 19.09.2026 the
 * masking rule between the line voices lives here, at the sixteenth: composeMelodyBar's register guard keeps
 * lead, counter-lead, stab and arp in disjoint registers wherever two of them sound at once.
 *
 * **The new voices (19.09.2026, round "voices").** The counter-lead answers the lead in its held notes and
 * over its B phrase, an octave above it (makeCounter); the stab plays the bar's chord, short and in root
 * position, on off-beat sixteenths (makeStab); the tonic drone holds root and fifth under a whole
 * run of the form -- its low octave where kick and bass rest, an octave up and quieter where they play.
 *
 * **Pads.** Four-note voicings in root position -- the root between D2 and C#3 (an octave higher until
 * 26.12.2026), the fifth above it,
 * two upper voices that complete the triad -- the upper pair chosen by the smallest total movement
 * of the voices from the voicing before, the voice-leading rule of the plan (5.7), exact rather than
 * greedy. Pads hold each chord and carry the sections without lead or acid; where kick and bass
 * rest the root goes down to F#1 .. F2 (the sub foundation, 18.09.2026).
 *
 * **Colour (dissonance).** Farbood's tension model counts dissonance among the four quantities an
 * energy arc should move. The flat second and the upper note of an augmented second -- the two
 * intervals Easwaran names as the genre's colour -- therefore get a share of the notes that grows
 * with the track's place on the arc and with the style profile. Since 18.09.2026 that share is a
 * calibrated target per role, met by placing the colour tones as neighbour tones (see the genre
 * rules below), and no longer a weight in the sampler's sets.
 *
 * **Colour (tension curve, measured 16.09.2026).** The per-position weights also carry the tension
 * curve the corpus was measured to have. A review proposed a schedule over
 * an eight-bar phrase (stable to bar 4, rising, peak in bar 7, resolving in bar 8) from Lerdahl's
 * stability hierarchy (*Tonal Pitch Space*, Oxford 2001). Tools/corpus/measure_tension.py counted
 * the hierarchy against position in 655 deduplicated corpus lines and found something else: within
 * the bar instability rises from beat 1 to beat 4 (lead +0.55 Lerdahl levels, 95 % interval [0.32,
 * 0.79], paired per line; acid +0.45 [0.16, 0.76]; arp +0.29 [0.21, 0.36]) and between bars it
 * *alternates* with a period of two -- the second bar of a two-bar pair is the less stable one (lead
 * +0.20 [0.07, 0.32], acid +0.14 [0.04, 0.25], arp +0.12 [0.09, 0.14]). There is no eight-bar arch,
 * and the last note of a bar is *less* often a tonic or a fifth as a four-bar group goes on (arp
 * 0.73 to 0.60, acid 0.64 to 0.54, lead 0.58 to 0.48), which is the opposite of the proposed
 * resolution. So what is implemented is the measured curve and nothing else: an exponential tilt
 * @c exp(TensionTilt * D(beat, bar parity) * instability(pitch class)) on the same per-position
 * weights the arc's colour uses, where D is the measured deviation. A constant factor at a position
 * cancels in the sampler (CorpusSample.inl), so the tilt changes the *shape* of a position's
 * distribution and nothing else.
 *
 * **Motivic operators** (16.09.2026). Partial redrawing alone is not how a composer varies a motif.
 * A'' now also takes one systematic transformation, drawn per phrase: a rhythmic phase shift of the
 * two-bar motif by one sixteenth (syncopation), a contour-preserving expansion (the up/down contour
 * kept sign for sign while the intervals widen), or octave jumps on single offbeat sixteenths -- the
 * Goa lead idiom. Schoenberg's developing variation as Frisch describes it ("Brahms and the
 * Principle of Developing Variation", University of California Press 1984) is the frame; the three
 * operators are the ones PLAN 6.5 names. Every one of them stays inside the scale, the ambitus and
 * the register the masking rule works with.
 *
 * **Depth rule.** Acid lines stay at or above D3 (147 Hz), leads at or above C4, arps above G3. Pads
 * are written from D2 (26.12.2026) and high-passed at 100 Hz while kick and bass play; their sub foundation exists
 * only where both are silent.
 *
 * **Genre rules above the corpus (18.09.2026).** The user decided that genre rules stand *above* the
 * trained MIDI data: "Die Regeln sollten auf jeden Fall über den trainierten Midi-Dateien stehen! Die
 * Midi-Dateien können Mist enthalten." Everything described above still happens, but only inside the
 * rules below, which are hard constraints the learned models cannot leave:
 *  - *Colour tones are neighbour tones.* The flat second and the upper note of an augmented second
 *    appear only on weak sixteenths, one sixteenth long, and the next note is the tonic. They are
 *    kept out of every sampler set and placed at drawn "colour slots" instead, whose number is a
 *    target share per role (ColourShare in Melody.cpp) scaled by the arc's colour. That is the one
 *    mechanism for colour: when the arc's weight and the neural model's mode table both lifted the
 *    same tones, the lead ended up parked on the flat second (0.41 of its notes).
 *  - *No mid-bar collapse, variation per phrase.* Every part fills both halves of the bar; a cell
 *    plays A A A' A'' over four (or eight) bars, and a second set of cells takes over after the
 *    track's first breakdown (MelodyContext::material), so new material arrives at section boundaries.
 *  - *Acid:* 11 to 14 onsets in 16, at most three rests (preferably on kick steps), three to five
 *    pitch classes around 1, 5, b3 and b7, no pitch three times in a row (an octave counts as a
 *    change), accents on the "e" and "a" sixteenths, more slides, D3 to D4 with octave jumps to D5.
 *  - *Arp:* sixteen sixteenths, split into a low anchor stream and a high stream an octave up
 *    (Bregman, *Auditory Scene Analysis*, MIT Press 1990: a fast alternation between two registers
 *    is heard as two streams); the Euclidean and polymetric styles decide which steps jump up; sus2,
 *    sus4 and add9 material; G3 to G5; a short gate.
 *  - *Lead:* a dense one- or two-bar riff (sixteenths, eighths with pickups, or a gallop) in A A' B
 *    A''; the fifth as a resting tone; C4 to G4 and never above G4 (20.09.2026, LeadHighest -- the
 *    rule replaces the earlier "median around A4 to C5, never above A5").
 *  - *Pad:* root position with the fifth above the root at the bottom, from D2; where the form
 *    silences kick and bass the root in F#1 .. F2 (the sub foundation).
 * @author Rene Weller
 */
#pragma once
#include "phos/Form.h"
#include "phos/Params.h"
#include "phos/Score.h"
#include <cstdint>
#include <vector>

namespace phos
{

class PitchModel;
enum class CorpusRoleIdE : int;

// MelodyPart, MelodyParts, mpIndex() and partBit() live in Form.h, because the instrumentation
// matrix needs them as well.
constexpr int AcidLowest = 50;        ///< D3: lowest acid note
constexpr int AcidHighest = 62;       ///< D4: top of the acid's own register
constexpr int AcidJumpHighest = 74;   ///< D5: highest octave jump of the acid
/** @name The two leads' registers (20.09.2026, round "dialogue")
 *  The user's rule, after listening to the standalone on 19.09.2026: "beide Leads klingen zu hoch".
 *  The lead speaks from **C4** and the counter-lead answers exactly one octave above it, from **C5**.
 *  Before that the two spanned B3 .. A5 and C5 .. A6, nearly two octaves each, and both reached
 *  well over the arp's own G3 .. G5; what the user heard as "too high" was the upper half of those
 *  windows, which the register weight only discouraged and never forbade.
 *
 *  **Why an octave and not a fifth.** The rule's note names are "C4-G4" and "C5-G5", and its
 *  parentheses are "about 260-400 Hz" and "500-1000 Hz" -- but 500 to 1000 Hz is C5 to B5, not C5 to
 *  G5, so the rule's own two halves do not agree. A window of a fifth decides the question by itself
 *  and decides it wrongly: eight semitones carry eight of the twelve pitch classes, so in four keys of
 *  twelve the **tonic is not in the window at all** and rules 1 and 18 -- the tonic as the centre, the
 *  fifth as the resting tone -- cannot be met by any line. Measured before the window was widened: 69
 *  of 110 counter answers ended on the tonic or the fifth instead of the 9 in 10 the rule asks for.
 *  So the floor of each window is the rule's note (C4, C5), the top is an octave above it (B4, B5),
 *  and the counter's window is then exactly the 500 .. 1000 Hz the rule's own parenthesis names. The
 *  lead's 262 .. 494 Hz reaches a major third over the "400 Hz" of its parenthesis; the register
 *  weight (LeadCentre, LeadSigma in Melody.cpp) puts the mass of the line in its lower half.
 *
 *  **What it costs, measured rather than hidden:** an octave-wide window has no room for an upward
 *  octave jump, so MotifOperator::OctaveJump -- the Goa lead idiom of PLAN 6.5 -- can no longer place
 *  a note and is no longer drawn for the lead (MelodyLead.cpp, makeLead). docs/rounds/2026-09.md carries the number.
 *  @{ */
constexpr int LeadLowest =
    60;   ///< C4 (262 Hz): the lead window's lowest bottom (MelodyPlan::leadWindowLo moves it up by the style's registerShift)
constexpr int LeadHighest = 71;   ///< B4 (494 Hz): highest lead note
/** @} */
constexpr int ArpLowest = 55;    ///< G3: lowest arp note
constexpr int ArpHighest = 79;   ///< G5: highest arp note
/// D2: lowest pad note while kick and bass play. 26.12.2026: an octave lower than the D3 .. G5 before, on the user's
/// word that the pads lie very high (their mean was D4); pad.hp_floor went from 140 to 100 Hz with it.
constexpr int PadLowest = 38;
constexpr int PadHighest = 67;   ///< G4: highest pad note
constexpr int LowSecondsTop = 56;   ///< G#3: under it no pad note stands a second from the bass, the drone or the acid
constexpr int PadFoundationLowest =
    30;   ///< F#1: lowest note of the sub foundation (22.09.2026; was D2 -- the brief wants octave 1 or 2)
constexpr int    AcidVariants = 3;                             ///< A, A', A'' of one acid cell
constexpr int    MaterialSets = 2;                             ///< cell sets: before and after the first breakdown
constexpr int    AcidCells = MaterialSets * AcidVariants;      ///< entries of MelodyPlan::acid
constexpr int    ArpCells = MaterialSets * AcidVariants * 4;   ///< entries of MelodyPlan::arp (set, variant, chord)
constexpr double ArpGate = 0.2;                                ///< arp note length, in sixteenths (rule: 15-35 %)
/** @name The new voices' registers (19.09.2026, round "voices")
 *  The counter-lead answers exactly an octave above the lead (CounterLowest above); the arp
 *  may leave G3..G5 upwards only to clear a lead it shares a bar with (composeMelodyBar); the stab's chord
 *  is rooted between G3 and F#4 and moves by octaves between D3 and C7 to clear the lead; the drone's root lies
 *  in the pad's octave where kick and bass rest, and an octave over it where they play.
 *  @{ */
constexpr int CounterLowest = 72;    ///< C5 (523 Hz): lowest counter-lead note
constexpr int CounterHighest = 83;   ///< B5 (988 Hz): highest counter-lead note at the lowest window
constexpr int LeadWindow = 12;       ///< the lead's window is one octave (23.09.2026)
constexpr int ArpOverHighest = 91;   ///< G6: the arp's ceiling when it clears a lead from above
constexpr int StabLowest = 50;       ///< D3: lowest stab note (the depth rule's floor, like the acid's)
constexpr int StabHighest = 96;      ///< C7: highest stab note (2.1 kHz, the top of the leads' pocket)
constexpr int DroneLowest = 38;      ///< D2: the drone's root where the floor is silent
/** @} */
/**
 * @brief The minimum distance in semitones between two line voices that sound at the same instant.
 *
 * The rule of the brief -- "two voices never double the same register at the same time" -- made
 * concrete: at every sixteenth, the notes of lead, counter-lead, stab and arp that sound there must lie
 * in disjoint pitch spans with at least this gap between them (Melody.cpp, the register guard).
 */
constexpr int RegisterGap = 3;

/**
 * @brief Index of an acid cell: material set @p set (0, 1), variant @p variant (0 = A, 1 = A', 2 = A'').
 * @param[in] set      the material set, 0..1
 * @param[in] variant  the variant, 0..2
 * @return the cell's index
 */
constexpr int acidCell( int set, int variant )
{
    return set * AcidVariants + variant;
}
/**
 * @brief Index of an arp cell: material set, variant (A, A', A'') and chord (0..3).
 * @param[in] set      the material set, 0..1
 * @param[in] variant  the variant, 0..2
 * @param[in] chord    the chord, 0..3
 * @return the cell's index
 */
constexpr int arpCell( int set, int variant, int chord )
{
    return ( set * AcidVariants + variant ) * 4 + chord;
}

/**
 * @brief Which variant of a cell a bar plays: A A A' A'' over a phrase of four cell lengths.
 * @param[in] barInPhrase  bar within the part's phrase
 * @param[in] cellBars     the cell's length in bars (1 or 2)
 * @return the variant, 0..2
 */
constexpr int variantOfBar( int barInPhrase, int cellBars )
{
    const int cell = barInPhrase / ( cellBars < 1 ? 1 : cellBars );
    return cell <= 1 ? 0 : ( cell == 2 ? 1 : 2 );
}

/**
 * @brief What a bar needs to know beyond its BarPlan, decided by the composer from the whole form.
 *
 * Both fields are functions of the track's plan and the bar's place in it, never of what was played
 * before, so a bar composed alone is the bar composed in sequence.
 */
struct MelodyContext
{
    int m_material = 0;         ///< 0 before the track's first breakdown, 1 after it (new cells at a boundary)
    int m_foundationBars = 0;   ///< > 0 where a pad chord starts in a bar without kick and bass: how many
                                ///< consecutive bars from here on keep kick and bass silent (0 where the
                                ///< drone lays the floor instead: the two never double it)
    /**
     * @brief > 0 where a drone note starts in this bar: how many bars it holds (19.09.2026).
     *
     * A drone note is one held chord per *run* -- consecutive bars of the drone with the same floor
     * (kick and bass silent, or playing) inside one section -- so its length has to be known where it
     * starts, like the pad's sub foundation. The composer counts it from the form (Composer.cpp,
     * melodyContext); a probe sets it by hand.
     */
    int  m_droneBars = 0;
    bool m_droneLow = false;   ///< the drone run lies on a silent floor: its low octave (D2..C#3)
    int  m_droneTail = 0;      ///< bars before the run's end in which the low root stops (the kick returns after it)
    /**
     * @brief Pad or acid sound somewhere in this drone run (20.09.2026, round "dialogue").
     *
     * The drone is a continuous carpet since that round, so it meets the pad's root and fifth and the
     * acid's octave nearly everywhere. Where it does, it holds its **root alone** and leaves the fifth
     * to whoever already has it; a run with the band to itself holds root and fifth (and the octave
     * where the track takes it). Decided once per run -- the drone's attack is 1.5 s.
     */
    bool m_droneShaded = false;
    /**
     * @brief The pad rubs against the drone's fifth somewhere in this run (10.11.2026, the harmony audit).
     *
     * A minor sixth over the key is a semitone over the drone's fifth -- across the octaves the minor ninth the user
     * ruled out of pad and drone (25.09.2026, Harmony.h) -- and it is in the pad whenever the chord is the iv, the bVI
     * or the Phrygian pad on the tonic. It met the drone's fifth where the drone has the band to itself and so holds
     * root and fifth: on the silent floor of an intro or a breakdown, the most exposed bars of a track (10.2 % of the
     * beats the two share, over 80 tracks). In such a run the drone holds its root and the octave over it.
     *
     * Since 30.12.2026 under the key's minor third as well: the third harmonic of a fifth lies a semitone under it (F#
     * under G in E minor), and a drone whose filter rests there sang it as loud as its root through an intro.
     */
    bool m_droneBare = false;
    /**
     * @brief The low notes the pad meets in this bar (28.12.2026): MIDI notes, 0 for none.
     *
     * The bass's octave partial, the drone's root in both its octaves and the acid's root. A pad note under G3 a second from one of
     * them beats at ten to twenty hertz -- E2 and F#2 are 82 and 92 Hz --, so it sounds an octave higher (liftLowSeconds). The composer
     * fills it (Composer.cpp, meetLowNotes); 0 leaves the voicing as it is.
     */
    int m_low[4] = { 0, 0, 0, 0 };
};

/**
 * @brief How an arp picks its steps and its notes (MelodyPlan::arpStyle).
 *
 * The first four are what the program has always offered. Euclid and Polymeter were added on
 * 16.09.2026: Euclid spreads the onsets of a bar as evenly as possible with Bjorklund's algorithm
 * (Toussaint, "The Euclidean algorithm generates traditional musical rhythms", BRIDGES 2005) --
 * E(5,16), E(7,16) and their neighbours, the same generator the percussion lanes use -- and
 * Polymeter runs a three-sixteenth cell against the 4/4 bar, so the cell starts one sixteenth later
 * in every bar and comes home every three bars.
 */
enum class ArpStyleE : int
{
    CORPUS = 0,
    UP,
    DOWN,
    UP_DOWN,
    EUCLID,
    POLYMETER,
    COUNT
};
constexpr int NumArpStyles = static_cast<int>( ArpStyleE::COUNT );   ///< number of arp styles

/** @brief One note of a pattern: position and length in sixteenths, pitch relative to the part's root. */
struct MelodyNote
{
    int16_t m_step = 0;         ///< sixteenths from the pattern start
    int16_t m_len = 1;          ///< sixteenths (to the next note when sliding)
    int8_t  m_rel = 0;          ///< semitones above the part's root
    uint8_t m_velocity = 100;   ///< MIDI velocity
    uint8_t m_flags = 0;        ///< NoteFlag bits
};

/**
 * @brief The melodic material of one borrowed mode: the same track, recoloured over the same tonic.
 *
 * Modal interchange (Form.h) redraws only the *pitches*. Every maker in Melody.cpp draws its rhythm,
 * its accents and its slides before any pitch exists, and it draws them from the track's melody seed,
 * so running a maker again with the same seed and another mode gives back the same rhythm with other
 * notes -- which is what interchange means and what "a change to the allowed set, not a new
 * subsystem" asks for. (The one way the two streams can part is a constrained draw that fails and
 * falls back, or a masked draw that retries; both are rare, both stay deterministic, and both affect
 * only the mode they happen in.)
 */
struct ModeMaterial
{
    std::vector<MelodyNote> m_acid[AcidCells];   ///< acid cells in this mode (acidCell)
    std::vector<MelodyNote> m_lead[2];           ///< the two eight-bar lead phrases
    std::vector<MelodyNote> m_counter[2];        ///< the counter-lead's answers to them (19.09.2026)
    std::vector<MelodyNote> m_lead2[2];          ///< the second theme's two phrases (01.01.2027)
    std::vector<MelodyNote> m_counter2[2];       ///< and the answers to them
    std::vector<MelodyNote> m_arp[ArpCells];     ///< arp cells (arpCell)
    std::vector<int>        m_padVoicing[4];     ///< the pad voicings of the core chords
    std::vector<int>        m_breakVoicing[4];   ///< and of the main breakdown's (22.09.2026)
    std::vector<int>        m_padVoicing2[4];    ///< and of the second half's (23.09.2026)
    bool                    m_built = false;     ///< false: this mode is not used by the track's form
};

/**
 * @brief How the pad states its chord inside a chord block (22.09.2026, round "Figuren").
 *
 * `Held` is the plain pad and is what an intro, a breakdown and an
 * outro play, whatever the track drew: there the pad *is* the music, and an articulated pad under
 * nothing sounds like a mistake. The other three are for the sections that have a kick under them.
 */
enum class PadFigureE : int
{
    HELD = 0,   ///< one chord for the whole block, struck on its first bar
    PULSE,      ///< struck again every bar, each note a bar long
    OFFBEAT,    ///< two hits a bar, on the "and" of two and of four, an eighth and a half long
    SWELL,      ///< the block in two halves: the first quiet and short, the second the full chord
    SYNCOPE,    ///< the downbeat and the "and" of three, the way a stab sits against the kick
    COUNT
};
/** @brief Display names of PadFigure, in its order. */
extern const char *const PadFigureNames[static_cast<int>( PadFigureE::COUNT )];

/**
 * @brief The set's motif (23.09.2026, round "Set-Kurve"): one lead cell the first track states and a later
 *        track recalls, so that a night has a thread and not only a sequence of tracks.
 *
 * The cell is a rhythm (a bit per sixteenth) with an archetype and a density band; its pitches are drawn
 * afresh in the recalling track's key and mode, the way a motif returns in another key. It is decided by the
 * set walk (Composer.cpp, walkAt) from the set seed alone, so rerolling a track moves no other track's recall
 * (PLAN 6.8). `phrase` says which of the two lead phrases plays it in this track: 0 in the first track, 1 in
 * the track that recalls it, -1 in every other.
 */
struct SetMotif
{
    uint16_t m_cell = 0;        ///< the cell's onset mask, 0 = no motif
    int8_t   m_archetype = 0;   ///< LeadArchetype (Form.h)
    int8_t   m_band = 1;        ///< the density band the cell was drawn in
    int8_t   m_phrase = -1;     ///< which lead phrase plays it, -1 = none
};

/**
 * @brief Draws the set's motif cell: a lead cell the rules admit in @p band, with no bass to interlock with
 *        (the set has no one bass), from @p seed alone.
 * @param[in] seed  the seed
 * @param[in] band  the density band, 0..2
 * @return the onset mask
 */
uint16_t drawMotifCell( uint64_t seed, int band );

/** @brief Everything melodic that is decided once per track. */
struct MelodyPlan
{
    bool m_present[MelodyParts] = {};   ///< which parts the track uses at all (MelodyPart order)
    /// The knobs behind `present`, kept so that a section can ask how *much* a part should play
    /// rather than only whether it exists at all (21.09.2026; makeMelodyPlan, Form.cpp drawLead).
    float m_amount[MelodyParts] = {};
    /**
     * @name How the pad states its chord (22.09.2026, round "Figuren")
     *
     * The user, on the pad: "sie war nicht sehr abwechslungsreich sondern klang immer gleich und hat
     * immer dasselbe gespielt". Until 22.09.2026 that was literally true of its rhythm: one held
     * chord per chord block, struck on the bar line, for the whole track -- every track. The only
     * movement it ever had was the trance gate, and that was one pattern for 256 bars.
     *
     * A figure is a way of *stating* the chord, not a different chord: the onsets inside a chord
     * block and how long each one holds. They are the four ways a psytrance pad is actually played --
     * held under everything, re-struck each bar so the attack is heard, stabbed on the offbeats
     * between the kick and the bass, or swelling into the next block. The track draws one; the
     * sections that exist to be a carpet (intro, breakdown, outro) hold whatever it drew, because
     * that is what those sections are for.
     * @{ */
    int m_padFigure = 0;         ///< PadFigure: how the pad states the chord in a drop
    int m_padFigureGroove = 0;   ///< PadFigure: and in a groove, never the same one
    int m_padGateAlt = 0;        ///< a second gate pattern, for the sections that do not use padGatePattern
    /** @} */
    /**
     * @name Harmony (rebuilt 22.09.2026, round "Harmonik")
     *
     * The user's brief: psytrance pads do not play cadences over a moving bass, they set *modal
     * tension over a bass that stays on the tonic* (the Bordun principle). Heard on a whole piece, the
     * tonic under a chord that does not hold it was a wrong note, not a tension: since 28.12.2026 bass
     * and drone go to the pad's root where the pad plays (compose.bass_follows_chords, on by default),
     * and stay on the tonic in the drops without one. The core of a track is a **pendulum** of two chords --
     * i <-> bII (Phrygian family), i <-> bVII, i <-> iv, i <-> bVI, i <-> v -- expressed over the
     * four slots the lines' material is built on, changing every 4, 8 or 16 bars; and each chord has a
     * **type** from Harmony.h that the style likes and the mode allows. The main breakdown, the one
     * before the last drop, has harmony of its own: the aeolian three (i - bVI - bVII) where the mode
     * has both, else the tonic held for the whole of it. Any other breakdown holds the tonic.
     * @{ */
    int  m_chordBars = 8;         ///< bars per chord in the cores (4, 8 or 16)
    int  m_chordDegree[4] = {};   ///< scale degree of each core chord (the pendulum over four slots)
    int  m_chordType[4] = {};     ///< ChordType of each core chord (every voice takes its tones, harmonyAt)
    int  m_breakDegree[4] = {};   ///< the main breakdown's chords
    int  m_breakType[4] = {};     ///< and their types
    int  m_breakChordBars = 8;    ///< bars per chord in the main breakdown
    bool m_breakHolds = true;     ///< the main breakdown holds one chord (BreakHoldChance)
    /** @name Harmony's fuzziness (23.09.2026, round "Harmonie")
     *  The user: "das absolute Verbot klassischer Harmonien scheint mir etwas zuuuu streng ausgelegt [...]
     *  Auch Harmonie-Wechsel innerhalb eines Stueckes koennten wir erlauben". Beside the pendulum a track
     *  may play a *loop* -- the minor loops the literature grants Progressive and Full-On (i - bVI - bVII,
     *  i - bVII - bVI - bVII, i - iv - i - v, i - bIII - bVII - iv) in classical types (triads, sevenths) --
     *  and behind the main breakdown a second progression. (The Bordun under it, bass and lines on the tonic of
     *  round "Harmonik", went on 28. and 29.12.2026: all voices play the chord.)
     *  @{ */
    int  m_progression = 0;        ///< 0 pendulum, 1 loop (Loops in Melody.cpp)
    int  m_loop = -1;              ///< which loop, or -1
    bool m_secondHalf = false;     ///< the bars behind the main breakdown take chordDegree2 / chordType2
    int  m_progression2 = 0;       ///< the second half's family
    int  m_loop2 = -1;             ///< and its loop
    int  m_chordDegree2[4] = {};   ///< the second half's core chords
    int  m_chordType2[4] = {};     ///< and their types
    /** @} */
    /** @} */
    int m_root[MelodyParts] = {
        50, 64, 76, 57, 57, 55, 38
    };   ///< MIDI root of each part (the pad's, the stab's and the drone's are unused)
    int                     m_acidSteps = 16;    ///< acid pattern length (16 or 32)
    std::vector<MelodyNote> m_acid[AcidCells];   ///< acid cells: set 0/1 x A, A', A'' (acidCell); [0] is A
    std::vector<MelodyNote> m_lead[2];           ///< two eight-bar lead phrases (128 steps)
    /**
     * @brief The lead's second theme (01.01.2027): two phrases of their own for a drop between the first and the last.
     *
     * In the analyses of Goa the last third of a track brings at least one new or varied melody, and the climax plays
     * the main theme again, note for note (docs/research/Arrangement-und-Akkorde-2027-01-01.md). Where a form has such a
     * drop (Section::m_secondTheme) the lead plays these; empty where it has none.
     */
    std::vector<MelodyNote> m_lead2[2];
    std::vector<MelodyNote> m_counter2[2];   ///< the counter-lead's answers to the second theme
    std::vector<MelodyNote> m_arp[ArpCells];     ///< one bar per chord, per set and variant (arpCell); [0..3] are A
    int                     m_arpTones = 0;      ///< the arp's tone material: 0 sus2, 1 sus4, 2 add9
    uint16_t                m_arpHigh = 0;       ///< bit per sixteenth: the step belongs to the high stream
    int                     m_arpStyle = 0;      ///< ArpStyle: corpus, up, down, up-down, Euclid, polymeter
    bool                    m_arpOctaveJump = false;   ///< every other two bars an octave up
    int                     m_leadLo = 127;            ///< the lead's lowest pitch (the masking rule)
    int                     m_leadHi = 0;              ///< ... its highest
    int                     m_arpLo = 127;             ///< the arp's lowest pitch
    int                     m_arpHi = 0;               ///< ... its highest
    int                     m_acidSquelch = -1;        ///< override of acid.squelch, -1 = the knob
    int                     m_leadOsc =
        -1;   ///< override of lead.osc, -1 = the knob (superseded by the voice recipes, kept for the report)
    int m_delay[MelodyParts][2] = {
        { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }, { -1, -1 }
    };                                    ///< overrides of the delay times
    std::vector<int> m_padVoicing[4];     ///< MIDI notes of each core chord's pad voicing
    std::vector<int> m_breakVoicing[4];   ///< and of the main breakdown's chords (22.09.2026)
    std::vector<int>
          m_padVoicing2[4];       ///< and of the second half's chords (23.09.2026; empty when secondHalf is false)
    int   m_padGatePattern = 0;   ///< the track's gate pattern
    float m_recipe[MelodyParts] = {};   ///< one sound direction per part, -1..1 (brightness)
    /** @name The new voices (19.09.2026, round "voices"; MelodyLead.cpp, makeCounter, makeStab, makeDrone)
     *  @{ */
    std::vector<MelodyNote> m_counter[2];   ///< the counter-lead's two eight-bar phrases, one per lead phrase
    uint16_t m_stabMask[2] = { 0, 0 };      ///< the stab's onsets over two bars, a bit per sixteenth (never a beat)
    uint8_t  m_stabBars = 0;                ///< bit per bar of a four-bar phrase: which bars the stab plays
    int      m_stabTones = 0;               ///< the stab chord's layout: 0 with the octave, 1 open, 2 close (stabChord)
    bool     m_droneOctave = false;         ///< the drone adds the octave above its root where the pad is silent
    int      m_droneEvolveBars = 16;        ///< period of the drone's slow timbral evolution, 8, 16 or 32 bars
    /** @} */
    float        m_colour = 0.0f;     ///< the arc's colour (0..1): scales the target colour share
    int          m_scale = 0;         ///< the track's own mode; the arrays above are its material
    int          m_key = 6;           ///< the track's key (pitch class of the tonic)
    ModeMaterial m_mode[NumScales];   ///< material of every *borrowed* mode the form uses
    /** @name The lead's design (22.09.2026, round "Lead"; MelodyLead.cpp, makeLead)
     *  One cell, one archetype and one operator per bar, per phrase -- what the renderer's `--tracks`
     *  prints and what the self test reads the phrase against.
     *  @{ */
    int      m_leadArchetype[2] = { 0, 0 };   ///< LeadArchetype of each phrase
    int8_t   m_leadOps[2][8] = {};            ///< CellOp of each bar of each phrase
    int8_t   m_leadShift[2][8] = {};          ///< the transposition each bar really got, in scale steps
    uint16_t m_leadCell[2] = { 0, 0 };        ///< the cell's onset mask, a bit per sixteenth
    int      m_leadDensityBand = 1;           ///< 0 sparse (8..10 onsets), 1 medium (10..12), 2 dense (12..16)
    bool     m_leadCellFromCorpus[2] = { false, false };   ///< the cell's rhythm came from the corpus templates
    bool     m_leadQuotesSet[2] = { false, false };        ///< the phrase plays the set's motif (SetMotif; 23.09.2026)
    /** @} */
    /** @name Register and counter mode (23.09.2026, round "Counter")
     *  @{ */
    int m_leadWindowLo =
        LeadLowest;          ///< MIDI note of the lead window's bottom (one octave wide; the counter's an octave above)
    int m_counterMode = 1;   ///< CounterMode of the track (Form.h)
    int m_leadJumpStep = -1;   ///< the sixteenth of the bar whose lead note plays an octave up (24.12.2026; -1: none)
    /** @} */
    /** @name One harmony, and a lead that breathes (29.12.2026; MelodyFit.cpp)
     *  @{ */
    bool m_tonal = true;      ///< Goa, Full-On, Progressive: full chords, and the arp carries their changes without a pad
    int  m_breathEvery = 4;   ///< the lead rests at the end of every second, fourth or eighth bar
    int  m_breathStep = 10;   ///< the sixteenth it comes to rest on at the latest in such a bar
    int  m_breathEnd = 6;     ///< ... and in the phrase's last bar, whose note is held
    int  m_pickup = 0;        ///< sixteenths of pickup into the next phrase, 0 for none
    /** @} */
    bool m_arpPolymeter = false;   ///< the arp runs a 3/16 cell against the 4/4 bar
    int  m_arpPulses = 0;          ///< Euclidean arps: onsets per bar (E(pulses, 16))
    int  m_arpRotation = 0;        ///< and the rotation Bjorklund's pattern is turned by
};

/**
 * @brief The systematic transformations a lead motif's last repetition may take (PLAN 6.5).
 *
 * Partial redrawing keeps a motif recognisable but never *develops* it. These three are the
 * operators the plan names, in Schoenberg's sense of developing variation (Frisch, "Brahms and the
 * Principle of Developing Variation", University of California Press 1984).
 */
enum class MotifOperatorE : int
{
    NONE = 0,      ///< A'' as it always was: the motif with its last notes redrawn to a chord tone
    PHASE_SHIFT,   ///< the whole two-bar motif displaced by one sixteenth (syncopation)
    EXPAND,        ///< the up/down contour kept sign for sign while the intervals widen
    OCTAVE_JUMP,   ///< single offbeat sixteenths thrown an octave up -- the Goa lead idiom
    COUNT
};
constexpr int NumMotifOperators = static_cast<int>( MotifOperatorE::COUNT );   ///< number of operators

/**
 * @brief The sign of each successive interval of a line: -1, 0 or +1, one entry less than notes.
 * @param[in] notes  the line
 * @return the signs
 */
std::vector<int> melodyContour( const std::vector<MelodyNote> &notes );

/**
 * @brief Widens every interval of a line while keeping its contour sign for sign (MotifOperator::Expand).
 *
 * Exposed so that the self test can measure the operator itself rather than only its effect: given a
 * parent line and the constraint set of each position, the result must have the same contour, sign
 * for sign, and no interval narrower than the parent's.
 *
 * @param[in] parent  the line to expand, as intervals to the part's root
 * @param[in] allowed one entry per position, @c allowed[i][symbol] != 0 where the symbol may stand
 * @param[in] lo,hi   the ambitus, in the same intervals
 * @param[out] out     receives the expanded line
 * @return false when the expansion would leave the ambitus or could widen nothing at all
 */
bool expandContour( const std::vector<int> &parent, const std::vector<std::vector<uint8_t>> &allowed, int lo, int hi,
                    std::vector<int> &out );

/**
 * @brief The shared pitch model of a corpus role (built on first use).
 * @param[in] role  the role
 * @return its pitch model
 */
const PitchModel &corpusPitchModel( CorpusRoleIdE role );

/**
 * @brief Pitch classes (semitones above the key root) of the triad on @p degree of @p scale.
 * @param[in]  scale   the mode
 * @param[in]  degree  the degree
 * @param[out] out     the pitch classes
 */
void chordTones( int scale, int degree, int out[3] );

/**
 * @brief Index of the chord that sounds in bar @p barInTrack.
 * @param[in] m           the melody's plan
 * @param[in] barInTrack  the bar within the track
 * @return the chord's index
 */
inline int chordIndexAt( const MelodyPlan &m, int barInTrack )
{
    return ( barInTrack / m.m_chordBars ) % 4;
}

/**
 * @brief Makes the melodic plan of a track.
 * @param[in] p          knob values (compose.* amounts and variation)
 * @param[in] style      the style profile (part amounts, squelch chance, chord moves, colour)
 * @param[in] seed       the track's melody seed
 * @param[in] key,scale  the track's key and mode
 * @param[in] firstTrack the first track plays the knobs' sounds (no overrides)
 * @param[in] colour     0..1: scales the target share of colour tones in acid, lead and arp (0.6..1.0 of it)
 * @param[in] scaleMask  bit per mode: the modes the form's sections borrow (FormPlan::scaleMask). Every
 *                   bit other than @p scale gets its own recoloured material; 0 means the track
 *                   stays in one mode, which is exactly the behaviour before 16.09.2026.
 * @param[in] bassMask   the track's bass onsets over a bar, a bit per sixteenth (22.09.2026: the lead's
 *                   rhythm interlocks with it; 0 = no bass to interlock with)
 * @param[in] motif      the set's motif and which lead phrase of this track plays it (SetMotif; 23.09.2026);
 *                   the default plays none, which is every track's behaviour before that date
 * @return the track's melodic plan
 */
MelodyPlan makeMelodyPlan( const ParamStore &p, const StyleProfile &style, uint64_t seed, int key, int scale,
                           bool firstTrack, float colour, uint32_t scaleMask = 0, unsigned bassMask = 0,
                           const SetMotif &motif = SetMotif{} );

extern const char *const LeadArchetypeNames[NumLeadArchetypes];   ///< names of LeadArchetype (Form.h)
extern const char *const CellOpNames[NumCellOps];                 ///< names of CellOp (Form.h)
/**
 * @brief The lead's and the counter's windows of a track (23.09.2026): one octave each, the counter an octave up.
 * @param[in] m  the melody's plan
 * @return the lead's highest note
 */
inline int leadWindowHi( const MelodyPlan &m )
{
    return m.m_leadWindowLo + LeadWindow - 1;
}
/**
 * @brief The counter's window: its lowest note, an octave over the lead's.
 * @param[in] m  the melody's plan
 * @return the counter's lowest note
 */
inline int counterWindowLo( const MelodyPlan &m )
{
    return m.m_leadWindowLo + 12;
}
/**
 * @brief ... its highest.
 * @param[in] m  the melody's plan
 * @return the counter's highest note
 */
inline int counterWindowHi( const MelodyPlan &m )
{
    return m.m_leadWindowLo + 12 + LeadWindow - 1;
}
/**
 * @brief The cutoff arc of an archetype at a bar of the phrase, mean-free (ComposerControls.cpp, leadArcControls,
 *        writes depth x this).
 * @param[in] archetype    the archetype
 * @param[in] barInPhrase  the bar within the phrase
 * @return the arc, mean-free
 */
double leadArc( int archetype, int barInPhrase );

/**
 * @brief The voicing the pad plays in a bar, null where it is silent.
 * @param[in] m           the melody's plan
 * @param[in] bp          the bar's plan
 * @param[in] barInTrack  the bar within the track
 * @return the chord's MIDI notes, or null
 */
const std::vector<int> *padVoicingAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack );

/**
 * @brief Whether the pad holds the key's minor sixth or minor third in a bar (10.11.2026; MelodyContext::m_droneBare):
 *        the tones a semitone over the drone's fifth and over its third harmonic, read from the voicing the bar plays.
 * @param[in] m           the melody's plan
 * @param[in] bp          the bar's plan
 * @param[in] barInTrack  the bar within the track
 * @return true when a pad tone of the bar is one of the two
 */
bool padRubsDroneFifth( const MelodyPlan &m, const BarPlan &bp, int barInTrack );
/**
 * @brief Composes one bar of the melodic parts.
 * @param[in] p          knob values (swing)
 * @param[in] m          the track's plan
 * @param[in] bar        absolute bar
 * @param[in] barInTrack bar within the track
 * @param[in] scale      the track's scale (for the lead's and arp's chords)
 * @param[in] bp         what the instrumentation matrix says plays in this bar
 * @param[out] out        receives the notes
 * @param[in] ctx        the cell set and the pad foundation of this bar (Composer::melodyContext); the
 *                   default is the first cell set without a foundation, which is what every caller
 *                   that plays material outside the form (probes, the transition's pads) wants
 */
void composeMelodyBar( const ParamStore &p, const MelodyPlan &m, int bar, int barInTrack, int scale, const BarPlan &bp,
                       std::vector<NoteEvent> &out, const MelodyContext &ctx = {} );

/**
 * @brief Moves the notes of a pad voicing that stand a second from a low note of another voice up an octave.
 *
 * Under LowSecondsTop a second is a beating, not a colour (28.12.2026: bass and pad "do not fit"; 14 % of the time two notes
 * stood so, against 1 to 2 % in trance and psytrance kits). A note that would double another of the voicing's is left out.
 * @param[in] voicing  the pad's MIDI notes, ascending
 * @param[in] low      the low notes of the other voices (MelodyContext::m_low), 0 for none
 * @return the notes to play, ascending
 */
std::vector<int> liftLowSeconds( const std::vector<int> &voicing, const int ( &low )[4] );

/**
 * @brief The pad voicing of a bar without kick and bass: the root in F#1 .. F2, an octave under the voicing's
 *        root or that root itself, then the voicing, four voices at most (a chord change never steals).
 * @param[in] voicing  a root-position voicing of voiceChord (root, fifth, two upper voices)
 * @return the MIDI notes
 */
std::vector<int> foundationVoicing( const std::vector<int> &voicing );

/**
 * @brief The tones an arp cell may use over a chord: the anchor (the chord root in the low
 *        octave) and the sus2 / sus4 / add9 material an octave above it (Melody.h, rule 13).
 * @param[in]  scale   index into ScaleSteps
 * @param[in]  degree  the chord's scale degree
 * @param[in]  key     pitch class of the track's key
 * @param[in]  tones   0 sus2 (1 2 5), 1 sus4 (1 4 5), 2 add9 (1 3 5 9)
 * @param[out] anchor  receives the anchor as a MIDI note
 * @return the high stream's MIDI notes, ascending, all in [ArpLowest, ArpHighest]
 */
std::vector<int> arpHighTones( int scale, int degree, int key, int tones, int &anchor );

/**
 * @brief The low stream's second tone (24.12.2026): the chord's second, fourth or third by the arp's material, straight
 *        above the anchor and under the high stream; the third where the second is a colour tone.
 * @param[in] scale   index into ScaleSteps
 * @param[in] degree  the chord's scale degree
 * @param[in] key     pitch class of the track's key
 * @param[in] tones   0 sus2, 1 sus4, 2 add9, as arpHighTones
 * @param[in] anchor  the anchor arpHighTones gave
 * @return the MIDI note, or the anchor itself where the chord has none that fits
 */
int arpLowTone( int scale, int degree, int key, int tones, int anchor );

/**
 * @brief A bar plan that plays every part the track has (the level-match probe).
 * @param[in] m  the melody's plan
 * @return the bar plan
 */
BarPlan allPartsBar( const MelodyPlan &m );

/**
 * @brief Under this note two neighbours of a pad voicing stand a fourth apart at least (29.12.2026): F3.
 *
 * A third on C3 beats at 33 Hz between its fundamentals and lies inside one critical band; from F3 up it opens.
 */
constexpr int LowThirdsTop = 53;
/**
 * @brief Voices a chord of @p type on scale degree @p degree for the pad (rewritten 22.09.2026).
 *
 * Root position, open: the chord root lowest in D2 .. C#3, its fifth (the tritone for m(b5)) directly
 * above, and the type's colour tones above that at or over the octave -- root, fifth, and the colour
 * up high, which is the "Weite Lagen" of the brief and not the close triad in the low mids. Adjacent
 * upper voices stand at least a minor third -- under F3 a fourth, LowThirdsTop -- and at most an octave apart, nothing
 * above G4, at most five voices. Among the placements that satisfy that, the one that moves least from @p previous
 * (or from a centred reference without one): the same voice leading rule as before.
 * @param[in] scale     the track's mode
 * @param[in] key       the key's pitch class
 * @param[in] degree    the chord's scale degree
 * @param[in] type      the chord type (Harmony.h, ChordTypeE)
 * @param[in] previous  the voicing before, or null
 * @return the voicing's MIDI notes
 */
std::vector<int> voiceChord( int scale, int key, int degree, int type, const std::vector<int> *previous );

/** @brief The pad's chord in one bar: which, of which type, and where in its block the bar lies. */
struct PadChord
{
    int  m_degree = 0;          ///< scale degree
    int  m_type = 0;            ///< ChordType
    int  m_slot = 0;            ///< 0 .. 3: index into padVoicing / breakVoicing
    int  m_blockBars = 8;       ///< bars the chord holds
    int  m_barInBlock = 0;      ///< 0 = the bar the chord starts on
    bool m_inBreak = false;     ///< from the main breakdown's own harmony
    bool m_secondSet = false;   ///< from the second half's progression (23.09.2026): padVoicing2
};
/**
 * @brief The pad's chord for a bar (22.09.2026). The cores follow the pendulum on track-absolute
 *        blocks; a main breakdown its own progression from its first bar; any other breakdown holds
 *        the tonic.
 * @param[in] m           the melody's plan
 * @param[in] bp          the bar's plan
 * @param[in] barInTrack  the bar within the track
 * @return the pad's chord
 */
PadChord padChordAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack );
/**
 * @brief The same, from the form alone (for tests and tools without a BarPlan).
 * @param[in] m           the melody's plan
 * @param[in] f           the form
 * @param[in] barInTrack  the bar within the track
 * @return the pad's chord
 */
PadChord padChordAt( const MelodyPlan &m, const FormPlan &f, int barInTrack );

/** @brief What every melodic voice plays over in one bar (29.12.2026; harmonyAt). */
struct BarHarmony
{
    bool     m_moves = false;   ///< a voice states the track's chords here; false: the tonic's triad for all
    int      m_scale = 0;       ///< the bar's mode
    int      m_degree = 0;      ///< the scale degree of the root (0 where the pad holds the tonic for the bII)
    int      m_root = 0;        ///< the root in semitones over the key, 0..11
    unsigned m_tones = 1;       ///< bit per pitch class over the key: the tones of the chord
    PadChord m_chord;           ///< the progression's chord, whether or not it moves
    /**
     * @brief Whether a pitch class is a tone of the chord.
     * @param[in] pcFromKey  semitones over the key, any octave
     * @return true for a chord tone
     */
    bool has( int pcFromKey ) const { return ( ( m_tones >> ( ( pcFromKey % 12 + 12 ) % 12 ) ) & 1u ) != 0; }
};
/**
 * @brief Whether the harmony of a bar moves: a pad sounds, or in a tonal style the arp outside a buildup.
 *
 * Bass and drone go along in exactly these bars (compose.bass_follows_chords). Until 29.12.2026 they went with the pad
 * alone, and the arp changed its chords over a bass that stood still.
 * @param[in] m   the melody's plan
 * @param[in] bp  the bar's plan
 * @return true where the voices follow the progression
 */
bool harmonyMoves( const MelodyPlan &m, const BarPlan &bp );
/**
 * @brief The one harmony of a bar, for the pad, the arp, the stab, the lines, the bass and the drone alike.
 * @param[in] m           the melody's plan
 * @param[in] bp          the bar's plan
 * @param[in] barInTrack  the bar within the track
 * @return the harmony; the tonic triad where nothing states a chord
 */
BarHarmony harmonyAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack );
/**
 * @brief The chord type a degree gets in a mode: @p type where the mode has it, else the triad or a suspension.
 *
 * A type is drawn for the track's own mode; a borrowed one may lack its ninth or its fourth.
 * @param[in] scale   the mode
 * @param[in] degree  the chord's degree
 * @param[in] type    the drawn ChordType
 * @return the ChordType to play
 */
int chordTypeIn( int scale, int degree, int type );
/**
 * @brief The stab's chord (19.09.2026; since 29.12.2026 the bar's own, not a suspension beside it), root lowest.
 * @param[in] harmony  the bar's harmony
 * @param[in] key      pitch class of the track's key
 * @param[in] spread   0 with the octave on top, 1 open (the third as a tenth), 2 close (MelodyPlan::m_stabTones)
 * @return ascending MIDI notes, four at most, the root between G3 and F#4
 */
std::vector<int> stabChord( const BarHarmony &harmony, int key, int spread );

/**
 * @brief Total movement of the voices between two sorted voicings of equal size, in semitones.
 * @param[in] a  the first voicing
 * @param[in] b  the second voicing
 * @return the movement in semitones
 */
int voicingMovement( const std::vector<int> &a, const std::vector<int> &b );

/**
 * @brief Composes the effects that start in one bar.
 * @param[in]  f           the track's form (its effects sit at the section boundaries)
 * @param[in]  trackBeat   beat at which the track starts
 * @param[in]  barInTrack  bar within the track
 * @param[out] out         receives the effect notes (pitch SfxBaseNote + type) on the part that plays them -- Sfx,
 *                         Texture or Vocal (19.09.2026) -- with a voice's or the bed's variant in the lane
 * @param[in]  fieldSemis  the Field notes' distance from middle C (10.11.2026: a place that carries a tone is
 *                         transposed into the key; 0 otherwise)
 */
void composeSfxBar( const FormPlan &f, double trackBeat, int barInTrack, std::vector<NoteEvent> &out,
                    int fieldSemis = 0 );

/**
 * @brief Semitones the bass moves under @p chord when it follows the chords (0 on the tonic).
 *
 * The root the bass follows is the one the pad holds (padChordIntervals): on the bII, where the pad stays on
 * the tonic, the bass stays there too (25.09.2026). Until then the bass read the first chord set and could stand
 * under another chord than the pad behind the main breakdown. The mode is the track's own, not a borrowing
 * section's: modal interchange recolours the melody over an unchanged floor (the self test holds kick and bass
 * bit-identical with it on and off).
 * @param[in] chord     the bar's pad chord (padChordAt)
 * @param[in] scale     the track's mode
 * @param[in] bassRoot  the bass's root note on the tonic, MIDI
 * @return the shift in semitones
 */
int bassChordShift( const PadChord &chord, int scale, int bassRoot );
/**
 * @brief The same for a bar's harmony (harmonyAt), whose root the pad, the arp and the lines stand on.
 * @param[in] harmony   the bar's harmony
 * @param[in] bassRoot  the bass's root note on the tonic, MIDI
 * @return the shift in semitones
 */
int bassChordShift( const BarHarmony &harmony, int bassRoot );

}   // namespace phos
