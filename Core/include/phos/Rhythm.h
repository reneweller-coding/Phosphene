/**
 * @file Rhythm.h
 * @brief Percussion patterns: Euclidean rhythms, syncopation, roles, fills, layers.
 *
 * **Measured, not assumed.** Tools/ref_perc_profile.py folded the onset strength of twelve reference
 * tracks into the sixteenth grid (docs/PLAN.md, 6.6). In the hat band the strongest position in seven
 * of twelve tracks is the eighth offbeat (31 to 49 % of the onsets), and the two remaining sixteenths
 * carry 10 to 25 % each: a quieter sixteenth layer at roughly half the offbeat's strength. That is
 * what the hat roles play by default.
 *
 * **Euclidean rhythms.** k onsets spread as evenly as possible over n steps -- Bjorklund's algorithm,
 * which Toussaint showed generates a large family of traditional rhythms ("The Euclidean algorithm
 * generates traditional musical rhythms", BRIDGES 2005). Toms, congas, rims, zaps and blips take
 * their patterns from it, never on the kick's beats.
 *
 * **Syncopation.** The Longuet-Higgins and Lee measure ("The rhythmic interpretation of monophonic
 * music", Music Perception 1984): metrical weights 0 for the downbeat, -1 half bar, -2 quarter notes,
 * -3 eighths, -4 sixteenths; a note followed by a rest on a stronger position contributes the
 * difference. Sioros, Miron, Davies, Gouyon and Madison ("Syncopation creates the sensation of groove
 * in synthesized music examples", Frontiers in Psychology 2014) found groove rising with moderate
 * syncopation. So a Euclidean lane's rotation is chosen to put its syncopation at a target between the
 * least and most syncopated rotations, not at either end.
 *
 * **Phrases, fills, layers.** Optional hits are decided once per four-bar phrase and repeat inside it,
 * which keeps a groove a groove. The last bar of every eighth bar carries a fill; after a sixteen-bar
 * fill a crash may open the next phrase. Within a track the percussion enters layer by layer, one lane
 * per sixteen-bar block, and now and then a block breathes with a layer less.
 * @author Rene Weller
 */
#pragma once
#include "phos/Params.h"
#include "phos/Score.h"
#include <array>
#include <cstdint>
#include <vector>

namespace phos
{

constexpr int StepsPerBar = 16;   ///< the sixteenth grid of a 4/4 bar

/**
 * @brief Semitones the buildup's snare roll rises by from its first hit to the drop (16.09.2026).
 *
 * An octave, because that is the gesture's own name and the size a rising roll is written at; the
 * rise is linear in the position within the four roll bars, so the last hit before the pre-drop
 * break's silence stands about eleven semitones up. The lane's high pass follows the same shift
 * through @c perc.cut_track (Perc.h), which is the thinning half of the gesture.
 */
constexpr int RollSemitones = 12;

/**
 * @brief Bjorklund's Euclidean rhythm E(pulses, steps), rotated right by @p rotation steps.
 * @param[in] pulses    the onsets
 * @param[in] steps     the steps
 * @param[in] rotation  the rotation in steps
 * @return an onset flag per step
 */
std::vector<bool> euclid( int pulses, int steps, int rotation );

/**
 * @brief Longuet-Higgins and Lee metrical weight of a sixteenth step in a 4/4 bar.
 * @param[in] step  the sixteenth
 * @return the weight
 */
int lhlWeight( int step );

/**
 * @brief Longuet-Higgins and Lee syncopation of a cyclic one-bar pattern of 16 steps.
 * @param[in] steps  the sixteen onset flags
 * @return the syncopation
 */
int lhlSyncopation( const bool *steps );

/** @brief Kinds of fill in the last bar of a phrase. */
enum class FillTypeE : int
{
    NONE = 0,
    SNARE_ROLL,
    TOM_RUN,
    ZAP_BURST,
    CLAP_TRIPLET,
    HAT_DROP,
    COUNT
};

constexpr int PercFigureBars = 4;   ///< bars a lane's figure has at most

/** @brief Percussion decisions that hold for a whole track. */
struct PercPlan
{
    int  m_layerOrder[PercLanes] = {};   ///< lanes in the order they enter the groove
    int  m_layers = 0;                   ///< how many of them take part at most
    int  m_hatMode = 0;           ///< 0 closed offbeat, 1 open offbeat + closed sixteenths, 2 closed offbeat + shaker
    bool m_clapBackbeat = true;   ///< clap on 2 and 4
    int  m_pulses[PercLanes] = {};     ///< Euclidean onsets per bar for the Euclidean roles
    int  m_rotation[PercLanes] = {};   ///< and their rotation
    /**
     * @name The lane's own figure (28.12.2026, round "groove"), bit 0 a bar's first step
     *
     * Until then every lane said one bar over and over, with one step turned in every fourth. In a hundred percussion lanes of
     * fifty psytrance kits a third repeat after a bar, a quarter after two, a third after four and seven after three. Of a
     * Euclidean lane the figure holds every stroke, of the closed hat and the shaker the steps beside the off-beat.
     * @{ */
    int      m_span[PercLanes] = {};   ///< bars until the figure comes round, 1..PercFigureBars, 0 = no figure
    uint16_t m_figure[PercLanes][PercFigureBars] = {};   ///< the strokes
    uint16_t m_ghost[PercLanes][PercFigureBars] = {};    ///< the ghost notes: very soft strokes beside the figure's own
    uint16_t m_accent[PercLanes][PercFigureBars] = {};   ///< which of the strokes are struck hard
    uint16_t m_soft[PercLanes][PercFigureBars] = {};   ///< and which softly; for the hats also off-beats that step back
    /** @} */
    int   m_partner = -1;    ///< the lane that answers the congas and comes and goes with them (28.12.2026), -1 = none
    int   m_openStep = 0;    ///< the off-beat on which the closed hat opens once a phrase (28.12.2026), 0 = none
    int   m_openEvery = 2;   ///< the phrase: 2 or 4 bars
    float m_lag = 0.0f;   ///< how late the odd sixteenths of hats, shaker and hand percussion come, in ms (28.12.2026)
    uint16_t m_clapPickup = 0;                    ///< soft claps in the last bar of every eight
    float    m_macro[3] = {};                     ///< sound recipe: brightness, tightness, grit (-1..1)
    int      m_engineOverride[PercLanes] = {};    ///< -1 = the knob
    int      m_modeSetOverride[PercLanes] = {};   ///< -1 = the knob
    /**
     * @brief How many lanes at the head of layerOrder are hats (the closed hat, and the open hat or the
     *        shaker its hat mode leans on) -- 19.09.2026, round "arrangement".
     *
     * Behind them the order is fixed by the user's rule: "every 8 bars one percussion layer joins (clap
     * on 2 and 4, then congas, then ride)", then the rest by weight. The groove adds one layer per group
     * on top of the hats (Form.cpp).
     */
    int m_hatLayers = 1;
};

/**
 * @brief Makes the percussion plan of a track.
 * @param[in] p           knob values (compose.* and the lanes' role, active and density)
 * @param[in] seed        seed of this track's percussion decisions
 * @param[in] firstTrack  the first track keeps the kit's sound exactly (no recipe, no overrides)
 * @param[in] laneSeeds   one seed per lane for its Euclidean pattern, or null to derive them from @p seed; a pattern
 *                        lane is a lockable unit (PLAN 6.8), so its pattern hangs off its own seed
 * @param[in] style       the track's style (StyleIdE), or -1 for the one the knobs select
 * @return the percussion plan
 */
PercPlan makePercPlan( const ParamStore &p, uint64_t seed, bool firstTrack, const uint64_t *laneSeeds = nullptr,
                       int style = -1 );

/**
 * @brief What the form asks of the percussion in one bar (Form.h, the instrumentation matrix).
 *
 * Since Phase 5 the number of layers, the fills and the buildup's snare roll come from the section,
 * not from the bar number: percussion layers grow through an intro, return one per four bars in a
 * buildup and leave again through an outro.
 */
struct PercBarSpec
{
    int   m_layers = 4;          ///< how many layers of the plan play
    bool  m_fills = true;        ///< fills allowed in this bar
    bool  m_hatsDense = false;   ///< the closed hat plays every sixteenth (buildup)
    int   m_rollBar = -1;        ///< 0..rollBars-1: which bar of the buildup's snare roll this is
    bool  m_pdb = false;         ///< the pre-drop break: the roll ends on beat 3, beat 4 stays empty
    bool  m_crash = false;       ///< open the bar with a crash (a drop's downbeat)
    float m_cutBeats = 0.0f;     ///< beats of silence at the start of the bar (the cut)
    /** @name 19.09.2026, round "arrangement" (Form.h, BarPlan has the same fields)
     *  @{ */
    int   m_rollBars = 4;         ///< length of the roll: its quarters play 1/4, 1/8, 1/16 and 1/32 notes
    bool  m_quietHats = false;    ///< a quiet closed hat on every sixteenth but the downbeat (the intro's first half)
    bool  m_shaker = false;       ///< the shaker plays whether or not it is a layer
    bool  m_offbeatHat = false;   ///< the closed hat plays its eighth offbeat whether or not it is a layer
    bool  m_hatsAlone = false;    ///< no kick anywhere: the closed hat plays its own figure and marks the beat (02.01.2027)
    bool  m_alone = false;        ///< no kick anywhere: the congas strike beats one and three themselves (02.01.2027)
    float m_hatLevel = 1.0f;      ///< velocity factor of what quietHats, hatsAlone, shaker and offbeatHat add
    bool  m_openHats = false;     ///< the open hat on every offbeat (drop 2)
    bool  m_ride = false;         ///< the ride plays whether or not it is a layer (drop 2)
    bool  m_handBed = false;      ///< the hand drums play softly where the layers leave them out (28.12.2026, a drop)
    int m_cycleBar = -1;   ///< bar within the section's 32-bar cycle, -1 = unknown (the fill falls back on barInTrack)
    /** @} */
};

/**
 * @brief Composes one bar of percussion.
 * @param[in]  p           knob values
 * @param[in]  plan        the track's percussion plan
 * @param[in]  trackSeed   seed of the track
 * @param[in]  bar         absolute bar index
 * @param[in]  barInTrack  bar index within the track
 * @param[in]  bpm         the track's tempo (for per-lane shifts in milliseconds)
 * @param[in]  keyRoot     the track's key, for tom runs in the mode
 * @param[in]  scale       the track's key, for tom runs in the mode
 * @param[in]  spec        what the form asks for in this bar
 * @param[out] out         receives the notes (Part::Perc, lane, GM pitch plus any shift)
 */
void composePercBar( const ParamStore &p, const PercPlan &plan, uint64_t trackSeed, int bar, int barInTrack, double bpm,
                     int keyRoot, int scale, const PercBarSpec &spec, std::vector<NoteEvent> &out );

/**
 * @brief The fill a phrase ends with (exposed for tests).
 *
 * The phrase is the section's 32-bar cycle when @p cycleBar is known (19.09.2026): a fill closes every
 * eighth bar of it, the eighth bar itself always with a snare fill or a tom run (the user's micro rule,
 * "bar 8 a snare fill or tom run"), the sixteenth and the thirty-second with the snare roll. With
 * @p cycleBar -1 the bar of the track decides, as before.
 * @param[in] p           the knobs
 * @param[in] trackSeed   the track's seed
 * @param[in] barInTrack  the bar within the track
 * @param[in] cycleBar    the bar within the section's cycle, -1 when unknown
 * @return the fill
 */
FillTypeE chooseFill( const ParamStore &p, uint64_t trackSeed, int barInTrack, int cycleBar = -1 );

/**
 * @brief Normalised offsets of the percussion recipe for one lane, indexed by perc::.
 * @param[in]     macro   brightness, tightness, grit
 * @param[in]     amount  Sound Variation
 * @param[in,out] out     perc::Count entries
 */
void percRecipeOffsets( const float *macro, float amount, float *out );

}   // namespace phos
