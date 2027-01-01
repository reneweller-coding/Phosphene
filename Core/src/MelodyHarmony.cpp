/**
 * @file MelodyHarmony.cpp
 * @brief The harmony of a track: its progression, the pad's chords and voicings, the stab's chords.
 * @author Rene Weller
 */
#include "phos/Melody.h"
#include "phos/Preferences.h"
#include "phos/Corpus.h"
#include "phos/Model.h"
#include "phos/Dsp.h"
#include "phos/Harmony.h"
#include "phos/Rhythm.h"
#include "phos/Sfx.h"
#include "phos/Util.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include "MelodyInternal.h"

#include "Salts.h"
using namespace phos::salts::melody;   // the melody's seed salts (Salts.h)

namespace phos
{

using namespace mel;

namespace mel
{

/**
 * @brief A pendulum: the two degrees a track's core alternates between, and each style's taste for it.
 *
 * The user's brief (22.09.2026): "Wenn Akkorde wechseln, nutzen Produzenten fast immer sogenannte
 * Pendel-Harmonien" -- i <-> bII (the Phrygian pendulum, "die Koenigsklasse"), i <-> bVII (subtonic,
 * driving), i <-> iv (the shamanic fourth), and for the more melodic styles i <-> bVI and i <-> v.
 * A pendulum exists only where the mode has its second degree at the interval the name says:
 * bII wants a semitone, bVII a whole tone under the octave, bVI a minor sixth.
 */
struct Pendulum
{
    int    m_b;                   ///< the other degree (0-based)
    int    m_semis;               ///< its interval above the root
    double m_weight[NumStyles];   ///< each style's taste for it
};
/** @brief The pendulums and the styles' tastes for them. */
const Pendulum Pendulums[] = {
    //  b  semis   Goa   FullOn  Prog   Dark   HiTech
    { 1, 1, { 0.50, 0.20, 0.00, 0.50, 0.50 } },    // i <-> bII
    { 6, 10, { 0.30, 0.40, 0.35, 0.15, 0.30 } },   // i <-> bVII
    { 3, 5, { 0.20, 0.25, 0.35, 0.30, 0.20 } },    // i <-> iv
    { 5, 8, { 0.00, 0.10, 0.30, 0.20, 0.00 } },    // i <-> bVI
    { 4, 7, { 0.00, 0.15, 0.00, 0.00, 0.00 } },    // i <-> v
};
constexpr int NumPendulums =
    static_cast<int>( sizeof( Pendulums ) / sizeof( Pendulums[0] ) );   ///< how many pendulums there are

/**
 * @brief Each style's taste for the chord types of Harmony.h, in ChordType order:
 *        triad, sus2, sus4, m7, m9, maj7, quartal.
 *
 * The mode decides which of them exist (chordTypeFits), the pad's rule against rubs which of those it may
 * hold (padAvoidsRubs); this only says what the style reaches for among what is left. The b9 chords that
 * Goa, Dark and Hi-Tech leaned on and the dark styles' m(b5) cluster are gone (Harmony.h, 25.09.2026).
 * The major seventh stays a rare colour, at most 8 %.
 *
 * 29.12.2026: triads and sevenths lead in Goa, Full-On and Progressive. Their weight had gone to the suspensions and
 * the fourths, and with the third left out over the bass 75 % of what sounded as a chord was a bare fifth or a
 * suspension, 11 % a triad; in 193 trance files 46 % are triads and 4 % suspensions. The user hears it as voices that
 * do not belong together: nothing said which chord it was. Dark Forest and Hi-Tech stay open, and the lines with them.
 */
const double TypeWeight[NumStyles][NumChordTypes] = {
    //  triad sus2  sus4  m7    m9    maj7  quartal
    { 0.58, 0.07, 0.10, 0.12, 0.00, 0.08, 0.05 },   // Goa
    { 0.58, 0.07, 0.07, 0.18, 0.05, 0.05, 0.00 },   // Full-On
    { 0.32, 0.07, 0.06, 0.30, 0.17, 0.08, 0.00 },   // Progressive
    { 0.35, 0.18, 0.17, 0.10, 0.00, 0.05, 0.15 },   // Dark Forest
    { 0.30, 0.22, 0.15, 0.08, 0.00, 0.05, 0.20 },   // Hi-Tech
};

/** @brief How long a chord holds in the cores: 4, 8 or 16 bars, by style ("oft nur alle 4, 8 oder 16 Takte"). */
const double BarsWeight[NumStyles][3] = {
    { 0.20, 0.50, 0.30 },   // Goa
    { 0.40, 0.50, 0.10 },   // Full-On
    { 0.00, 0.40, 0.60 },   // Progressive
    { 0.00, 0.50, 0.50 },   // Dark Forest
    { 0.50, 0.50, 0.00 },   // Hi-Tech
};

/**
 * @brief The classical taste: triads and sevenths first, the suspensions after them -- what a loop progression
 *        is voiced with, so that a bVI or a bVII carries its third and the loop sounds like the progression it is.
 *
 * A loop is the answer to "sonst klingt immer alles schraeg": no suspension it could do without (29.12.2026: 8 % in
 * all, against 20 before), and the major seventh rare.
 */
const double ClassicalWeight[NumChordTypes] = {
    //  triad sus2  sus4  m7    m9    maj7  quartal
    0.66, 0.04, 0.04, 0.18, 0.04, 0.04, 0.00,
};

/**
 * @brief Draws a chord type for @p degree in @p scale from the style's taste, among the types that fit the mode
 *        and rub against nothing (padAvoidsRubs). On the bII nothing does, and the triad stands for the chord
 *        the pad replaces (padChordIntervals).
 * @param[in,out] r          the random stream
 * @param[in]     scale      the mode
 * @param[in]     degree     the chord's degree
 * @param[in]     styleIdx   the style
 * @param[in]     classical  true for the classical types
 * @return the chord type
 */
int drawChordType( Rng &r, int scale, int degree, int styleIdx, bool classical = false )
{
    double w[NumChordTypes] = {};
    double sum = 0.0;
    for ( int t = 0; t < NumChordTypes; ++t )
    {
        const ChordTypeE ct = static_cast<ChordTypeE>( t );
        const bool       fits = chordTypeFits( scale, degree, ct ) && padAvoidsRubs( scale, degree, ct );
        w[t] = fits ? ( classical ? ClassicalWeight[t] : TypeWeight[styleIdx][t] ) : 0.0;
        sum += w[t];
    }
    if ( sum <= 0.0 )
    {
        // Nothing the style likes fits: the first type that fits at all, and the triad only when
        // even that is wanting -- a chord must never hand the pad a note outside its mode, nor a b9.
        for ( int t = 0; t < NumChordTypes; ++t )
        {
            const ChordTypeE ct = static_cast<ChordTypeE>( t );
            if ( chordTypeFits( scale, degree, ct ) && padAvoidsRubs( scale, degree, ct ) ) return t;
        }
        return static_cast<int>( ChordTypeE::TRIAD );
    }
    return drawIndex( r, w, NumChordTypes );
}

/**
 * @brief The minor loops a track may play instead of the pendulum (23.09.2026, round "Harmonie").
 *
 * The user found the ban on classical harmony too strict ("sonst klingt immer alles irgendwie schraeg").
 * The literature keeps psytrance modal at heart but grants the progressive and full-on branches short
 * minor loops (KVR, "Goa/Psytrance and music theory"; Outerverse, "Scales & modes in psytrance"): the
 * aeolian three, its turn, the plagal-dominant swing, and the descending four. Each names its degrees
 * over the four slots and what pitch class each degree has to be for the loop to exist in a mode.
 */
struct Loop
{
    int         m_deg[4];     ///< the degrees over the four slots
    int         m_semis[4];   ///< the pitch class each has to be
    const char *m_name;       ///< its name ("i-bVI-bVII-i")
};
/** @brief The minor loops. */
const Loop Loops[] = {
    { { 0, 5, 6, 0 }, { 0, 8, 10, 0 }, "i-bVI-bVII-i" },
    { { 0, 6, 5, 6 }, { 0, 10, 8, 10 }, "i-bVII-bVI-bVII" },
    { { 0, 3, 0, 4 }, { 0, 5, 0, 7 }, "i-iv-i-v" },
    { { 0, 2, 6, 3 }, { 0, 3, 10, 5 }, "i-bIII-bVII-iv" },
    // 01.01.2027 (docs/research/Arrangement-und-Akkorde-2027-01-01.md): the fourth-heavy turn of the Hijaz modes, the
    // pop-minor four, harmonic minor's and Dorian's own. Until then harmonic minor and Phrygian dominant had none.
    { { 0, 3, 6, 3 }, { 0, 5, 10, 5 }, "i-iv-bvii-iv" },
    { { 0, 5, 2, 6 }, { 0, 8, 3, 10 }, "i-bVI-bIII-bVII" },
    { { 0, 4, 5, 6 }, { 0, 7, 8, 10 }, "i-v-bVI-bVII" },
    { { 0, 5, 3, 0 }, { 0, 8, 5, 0 }, "i-bVI-iv-i" },
    { { 0, 6, 3, 0 }, { 0, 10, 5, 0 }, "i-bVII-IV-i" },
};
constexpr int NumLoops = static_cast<int>( sizeof( Loops ) / sizeof( Loops[0] ) );   ///< how many loops there are
/** @brief How often a style plays a loop instead of a pendulum, and how often the second half changes. */
const float LoopChance[NumStyles] = { 0.20f, 0.35f, 0.45f, 0.15f, 0.10f };   // Goa, Full-On, Progressive, Dark, Hi-Tech
/// How often the second half takes a progression and a bass line of its own, per style. 01.01.2027: full-on's part B
/// with new bass notes is the rule in the literature, and a forest track goes on from another root after its stop (until
/// then 0.30, 0.30, 0.40, 0.25 and 0.20). The loops that wait for the second half come on top (HoldBackChance), and most
/// tracks still keep what they have (round "Harmonie", 23.09.2026).
const float SecondHalfChance[NumStyles] = { 0.33f, 0.50f, 0.28f, 0.42f, 0.28f };
/// How often a pendulum stays at home for three blocks and swings out in the fourth, instead of every other one. 01.01.2027:
/// the bass goes with the pad, and so it stood on the tonic for 52 to 58 % of the bars in Goa, Full-On and Progressive
/// (medians over 24 tracks); on the records of Astrix, 1200 Micrograms and Astral Projection it does for 85 to 91 %.
const float HomeChance[NumStyles] = { 0.90f, 0.85f, 0.75f, 0.85f, 0.85f };
/// How often a loop waits for the second half, and the first only hints at it: its first other chord in the last of four
/// blocks. 01.01.2027: one chord in the drop and new bass notes in part B is how the producers' guides put it.
const float HoldBackChance[NumStyles] = { 0.80f, 0.80f, 0.70f, 0.80f, 0.80f };

/**
 * @brief The main breakdown's progressions (01.01.2027), with each style's taste for them.
 *
 * Until then every breakdown of every style played i - bVI - bVII - i where the mode has both, and one held chord
 * elsewhere -- so harmonic minor, both Hijaz modes and Dorian had no harmony there at all, in the one place the
 * literature puts a track's chords. Aeolian takes the minor fours of the melodic branches; the Phrygian modes their
 * bII (the pad plays what stands for it, padChordIntervals: no b9 in the pads, 25.09.2026) and the fourth-heavy turn ("I - bII - iv", "I - iv - bvii - iv", "bII - I"); harmonic minor its iv and bVI;
 * Dorian its major IV. A progression exists in a mode where every degree has the pitch class it names and a perfect
 * fifth (loopFits).
 */
struct BreakLoop
{
    Loop   m_loop;                ///< the four chords
    double m_weight[NumStyles];   ///< Goa, Full-On, Progressive, Dark Forest, Hi-Tech
};
/** @brief The main breakdown's progressions. */
const BreakLoop BreakLoops[] = {
    { { { 0, 5, 6, 0 }, { 0, 8, 10, 0 }, "i-bVI-bVII-i" }, { 0.5, 1.0, 0.7, 0.3, 0.4 } },
    { { { 0, 5, 2, 6 }, { 0, 8, 3, 10 }, "i-bVI-bIII-bVII" }, { 0.3, 1.0, 0.8, 0.2, 0.3 } },
    { { { 0, 6, 5, 6 }, { 0, 10, 8, 10 }, "i-bVII-bVI-bVII" }, { 0.3, 0.8, 0.7, 0.2, 0.3 } },
    { { { 0, 4, 5, 6 }, { 0, 7, 8, 10 }, "i-v-bVI-bVII" }, { 0.1, 0.7, 0.7, 0.1, 0.1 } },
    { { { 5, 6, 0, 0 }, { 8, 10, 0, 0 }, "bVI-bVII-i-i" }, { 0.4, 0.7, 0.8, 0.2, 0.3 } },
    { { { 0, 1, 0, 6 }, { 0, 1, 0, 10 }, "i-bII-i-bvii" }, { 1.2, 0.6, 0.2, 1.2, 1.2 } },
    { { { 0, 5, 1, 0 }, { 0, 8, 1, 0 }, "i-bVI-bII-i" }, { 1.0, 0.7, 0.2, 1.0, 1.0 } },
    { { { 0, 1, 3, 0 }, { 0, 1, 5, 0 }, "i-bII-iv-i" }, { 1.2, 0.7, 0.2, 0.9, 0.8 } },
    { { { 1, 0, 1, 0 }, { 1, 0, 1, 0 }, "bII-i-bII-i" }, { 0.7, 0.2, 0.1, 0.9, 0.9 } },
    { { { 0, 3, 6, 3 }, { 0, 5, 10, 5 }, "i-iv-bvii-iv" }, { 0.8, 0.5, 0.4, 0.5, 0.4 } },
    { { { 0, 5, 3, 0 }, { 0, 8, 5, 0 }, "i-bVI-iv-i" }, { 0.6, 0.6, 0.5, 0.6, 0.5 } },
    { { { 0, 3, 5, 3 }, { 0, 5, 8, 5 }, "i-iv-bVI-iv" }, { 0.4, 0.4, 0.4, 0.5, 0.4 } },
    { { { 0, 3, 0, 6 }, { 0, 5, 0, 10 }, "i-iv-i-bVII" }, { 0.3, 0.3, 0.6, 0.3, 0.3 } },
    { { { 0, 6, 3, 0 }, { 0, 10, 5, 0 }, "i-bVII-iv-i" }, { 0.3, 0.4, 0.7, 0.2, 0.2 } },
};
constexpr int NumBreakLoops = static_cast<int>( sizeof( BreakLoops ) / sizeof( BreakLoops[0] ) );   ///< how many
/// How often the main breakdown holds one chord all the same: the dark styles' way, and now and then Progressive's.
const float BreakHoldChance[NumStyles] = { 0.10f, 0.05f, 0.20f, 0.35f, 0.30f };
/// How often its chords change every four bars instead of every eight.
const float BreakFourChance[NumStyles] = { 0.45f, 0.35f, 0.15f, 0.30f, 0.50f };

/**
 * @brief Whether every degree of @p loop exists in @p scale with the loop's pitch class and a perfect fifth over it.
 * @param[in] scale  the mode
 * @param[in] loop   the loop
 * @return true when every degree fits
 */
bool loopFits( int scale, const Loop &loop )
{
    for ( int c = 0; c < 4; ++c )
    {
        const int d = loop.m_deg[c];
        if ( scaleDegree( scale, d ) % 12 != loop.m_semis[c] ) return false;
        if ( scaleDegree( scale, d + 4 ) - scaleDegree( scale, d ) != 7 ) return false;
    }
    return true;
}

/**
 * @brief Draws one progression -- a pendulum or a loop -- into @p deg / @p type; returns 1 for a loop, 0 for
 *        a pendulum. The loop's coin and its choice come from @p lr, the pendulum from @p r as before, so a
 *        track that draws the pendulum plays exactly what it played before loops existed.
 * @param[in,out] r      the pendulum's random stream
 * @param[in,out] lr     the loop's random stream
 * @param[in]     scale  the mode
 * @param[in]     si     the style
 * @param[out]    deg    the degrees
 * @param[out]    type   the chord types
 * @param[out]    which  the progression drawn
 * @return 1 for a loop, 0 for a pendulum
 */
int drawProgression( Rng &r, Rng &lr, int scale, int si, int *deg, int *type, int &which )
{
    which = -1;
    double lw[NumLoops] = {};
    double lsum = 0.0;
    for ( int i = 0; i < NumLoops; ++i )
    {
        lw[i] = loopFits( scale, Loops[i] ) ? 1.0 : 0.0;
        lsum += lw[i];
    }
    // The loop's chance against the pendulum's, reweighted by the listener's preferences (Preferences.h); without
    // them the chance itself, so that not a bit of the draw moves.
    float loopChance = LoopChance[si];
    {
        const double fl = preferenceFactor( "harmony", "loop" ), fp = preferenceFactor( "harmony", "pendulum" );
        if ( fl != 1.0 || fp != 1.0 )
            loopChance = static_cast<float>( loopChance * fl / ( loopChance * fl + ( 1.0 - loopChance ) * fp ) );
    }
    const bool loop = lr.uniform() < loopChance && lsum > 0.0;
    const int  pick = drawIndex( lr, lw, NumLoops );   // drawn whatever the coin: the pendulum path keeps its stream
    if ( loop )
    {
        which = pick;
        for ( int c = 0; c < 4; ++c )
        {
            deg[c] = Loops[pick].m_deg[c];
            type[c] = drawChordType( lr, scale, deg[c], si, true );
        }
        // The tonic's two slots take one type, as the pendulum's do.
        type[3] = Loops[pick].m_deg[3] == 0 ? type[0] : type[3];
        type[2] = Loops[pick].m_deg[2] == 0 ? type[0] : type[2];
        return 1;
    }
    double pw[NumPendulums] = {};
    double psum = 0.0;
    for ( int i = 0; i < NumPendulums; ++i )
    {
        const Pendulum &pd = Pendulums[i];
        if ( scaleDegree( scale, pd.m_b ) % 12 != pd.m_semis ) continue;
        if ( scaleDegree( scale, pd.m_b + 4 ) - scaleDegree( scale, pd.m_b ) != 7 ) continue;
        pw[i] = pd.m_weight[si];
        psum += pw[i];
    }
    const int other = psum > 0.0 ? Pendulums[drawIndex( r, pw, NumPendulums )].m_b : 3;   // iv exists in every mode
    deg[0] = 0;
    deg[1] = other;
    deg[2] = 0;
    deg[3] = other;
    const int typeI = drawChordType( r, scale, 0, si ), typeOther = drawChordType( r, scale, other, si );
    type[0] = typeI;
    type[1] = typeOther;
    type[2] = typeI;
    type[3] = typeOther;
    return 0;
}

/**
 * @brief Draws the track's harmony: its progression (pendulum or loop), the chord length, a second half and the
 *        breakdown's chords.
 * @param[in,out] m            the melody's plan
 * @param[in]     scale        the mode
 * @param[in]     seed         the seed
 * @param[in]     temperature  the draw's temperature
 * @param[in]     style        the style profile
 */
void makeChords( MelodyPlan &m, int scale, uint64_t seed, double temperature, const StyleProfile &style )
{
    (void)temperature;   // the corpus successions this used to temper are no longer the rule (22.09.2026)
    Rng r;
    r.seed( seed ^ SaltChords );
    const int si = std::clamp( static_cast<int>( style.m_id ), 0, NumStyles - 1 );
    Rng       lr;   // the loops' and the second half's own stream (23.09.2026): nothing older moves because of them
    lr.seed( mixSeed( seed ^ SaltChords, 0x4C4F4F50ull ) );

    // The pendulum: among those the mode has, by the style's taste. The corpus successions
    // (chordTransition) decided this until 22.09.2026 and gave four degrees every 2 or 4 bars --
    // cadences, in effect, which is what the brief says a psytrance pad does not play. Rules over
    // corpus (the user's standing rule of 18.09.2026): the corpus fills in what the rules leave open,
    // and here they leave nothing open.
    // (The pendulum's chord has to stand on a perfect fifth: v in Phrygian is C# over F#, and its scale
    // fifth is G, a tritone -- no type of Harmony.h fits such a root and the pad would be handed a note
    // outside the mode; measured on seed 7, track 3. drawProgression keeps that rule for loops as well.)
    m.m_progression = drawProgression( r, lr, scale, si, m.m_chordDegree, m.m_chordType, m.m_loop );
    const int        typeI = m.m_chordType[0];
    static const int Bars[3] = { 4, 8, 16 };
    m.m_chordBars = Bars[drawIndex( r, BarsWeight[si], 3 )];
    // The second half (23.09.2026): behind the main breakdown a progression of its own, in the style's
    // share of tracks -- another pendulum or a loop, never the first one again. The lines and the bass
    // stay on the tonic (the Bordun), so this is the pad's and the stab's colour changing, not a key.
    m.m_secondHalf = lr.uniform() < SecondHalfChance[si];
    if ( m.m_secondHalf )
    {
        for ( int attempt = 0; attempt < 4; ++attempt )
        {
            m.m_progression2 = drawProgression( lr, lr, scale, si, m.m_chordDegree2, m.m_chordType2, m.m_loop2 );
            bool same = m.m_progression2 == m.m_progression;
            for ( int c = 0; c < 4 && same; ++c ) same = m.m_chordDegree2[c] == m.m_chordDegree[c];
            if ( !same ) break;
            if ( attempt == 3 ) m.m_secondHalf = false;
        }
    }
    // A pendulum that stays at home (HomeChance), each half by a coin of its own and from a stream of its own.
    Rng hr;
    hr.seed( mixSeed( seed ^ SaltChords, 0x484F4D45ull ) );   // "HOME"
    const bool home = hr.uniform() < HomeChance[si], home2 = hr.uniform() < HomeChance[si];
    if ( m.m_progression == 1 && hr.uniform() < HoldBackChance[si] )
    {
        std::copy( std::begin( m.m_chordDegree ), std::end( m.m_chordDegree ), m.m_chordDegree2 );
        std::copy( std::begin( m.m_chordType ), std::end( m.m_chordType ), m.m_chordType2 );
        m.m_progression2 = 1;
        m.m_loop2 = m.m_loop;
        m.m_secondHalf = true;
        m.m_progression = 0;
        m.m_loop = -1;
        // (every loop leaves the tonic in its second slot)
        m.m_chordDegree[3] = m.m_chordDegree[1];
        m.m_chordType[3] = m.m_chordType[1];
        for ( int c = 1; c < 3; ++c )
        {
            m.m_chordDegree[c] = m.m_chordDegree[0];
            m.m_chordType[c] = m.m_chordType[0];
        }
    }
    if ( m.m_progression == 0 && home )
    {
        m.m_chordDegree[1] = m.m_chordDegree[0];
        m.m_chordType[1] = m.m_chordType[0];
    }
    if ( m.m_secondHalf && m.m_progression2 == 0 && home2 )
    {
        m.m_chordDegree2[1] = m.m_chordDegree2[0];
        m.m_chordType2[1] = m.m_chordType2[0];
    }

    // The main breakdown: a progression of its own (BreakLoops; until 01.01.2027 the aeolian three or nothing), else one
    // chord held through it, the most emotional type the mode allows (m9, m7, else the tonic's own). Its own stream.
    Rng br;
    br.seed( mixSeed( seed ^ SaltChords, 0x425245414Bull ) );   // "BREAK"
    double bw[NumBreakLoops] = {};
    for ( int i = 0; i < NumBreakLoops; ++i )
        bw[i] = loopFits( scale, BreakLoops[i].m_loop ) ? BreakLoops[i].m_weight[si] : 0.0;
    m.m_breakHolds = br.uniform() < BreakHoldChance[si];
    m.m_breakChordBars = br.uniform() < BreakFourChance[si] ? 4 : 8;
    const Loop &breakLoop = BreakLoops[drawIndex( br, bw, NumBreakLoops )].m_loop;
    if ( !m.m_breakHolds )
    {
        int seen[7] = { -1, -1, -1, -1, -1, -1, -1 };   // a degree that comes back keeps its type
        for ( int c = 0; c < 4; ++c )
        {
            const int deg = breakLoop.m_deg[c];
            if ( seen[deg] < 0 )
                seen[deg] = drawChordType( br, scale, deg, si );
            m.m_breakDegree[c] = deg;
            m.m_breakType[c] = seen[deg];
        }
    }
    else
    {
        m.m_breakChordBars = 16;
        int t = typeI;
        if ( chordTypeFits( scale, 0, ChordTypeE::MIN9 ) )
            t = static_cast<int>( ChordTypeE::MIN9 );
        else if ( chordTypeFits( scale, 0, ChordTypeE::MIN7 ) )
            t = static_cast<int>( ChordTypeE::MIN7 );
        for ( int c = 0; c < 4; ++c )
        {
            m.m_breakDegree[c] = 0;
            m.m_breakType[c] = t;
        }
    }
}

}   // namespace mel

PadChord padChordAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack )
{
    // The type as the bar's mode has it (29.12.2026): it was drawn for the track's own.
    const int mode = bp.m_scale >= 0 && bp.m_scale < NumScales && m.m_mode[bp.m_scale].m_built ? bp.m_scale : m.m_scale;
    PadChord  c;
    if ( bp.m_type == SectionTypeE::BREAK )
    {
        c.m_inBreak = true;
        // (01.01.2027: a progression of eight-bar chords in a short breakdown would not come round, so under 24 bars they
        // take four; what is left behind the last whole round waits on the first chord.)
        const int each = bp.m_sectionBars < 24 ? std::min( 4, m.m_breakChordBars ) : m.m_breakChordBars;
        const int rounds = bp.m_sectionBars / ( 4 * each ) * 4 * each;
        if ( bp.m_mainBreak && !m.m_breakHolds && ( rounds == 0 || bp.m_barInSection < rounds ) )
        {
            c.m_blockBars = each;
            c.m_slot = ( bp.m_barInSection / each ) % 4;
            c.m_barInBlock = bp.m_barInSection % each;
        }
        else if ( bp.m_mainBreak && !m.m_breakHolds )
        {
            c.m_blockBars = bp.m_sectionBars - rounds;
            c.m_slot = 0;
            c.m_barInBlock = bp.m_barInSection - rounds;
        }
        else
        {
            // Held for the whole section: one chord from its first bar to its last.
            c.m_blockBars = std::max( 1, bp.m_sectionBars );
            c.m_slot = 0;
            c.m_barInBlock = bp.m_barInSection;
        }
        c.m_degree = m.m_breakDegree[c.m_slot];
        c.m_type = chordTypeIn( mode, c.m_degree, m.m_breakType[c.m_slot] );
        return c;
    }
    c.m_blockBars = m.m_chordBars;
    c.m_slot = chordIndexAt( m, barInTrack );
    c.m_barInBlock = barInTrack % m.m_chordBars;
    c.m_secondSet = m.m_secondHalf && bp.m_afterMainBreak;
    c.m_degree = c.m_secondSet ? m.m_chordDegree2[c.m_slot] : m.m_chordDegree[c.m_slot];
    c.m_type = chordTypeIn( mode, c.m_degree, c.m_secondSet ? m.m_chordType2[c.m_slot] : m.m_chordType[c.m_slot] );
    return c;
}

PadChord padChordAt( const MelodyPlan &m, const FormPlan &f, int barInTrack )
{
    // The same answer from the form alone, for tests and tools that have no BarPlan in hand: the fields
    // padChordAt reads are the section's type and mode, where in it the bar lies, how long it is, and
    // whether it is the main breakdown.
    BarPlan        bp;
    const int      si = sectionOfBar( f, barInTrack );
    const Section &s = f.m_section[std::clamp( si, 0, std::max( 0, f.m_count - 1 ) )];
    bp.m_type = s.m_type;
    bp.m_barInSection = barInTrack - s.m_startBar;
    bp.m_sectionBars = s.m_bars;
    bp.m_scale = static_cast<int8_t>( s.m_scale );
    bp.m_mainBreak = s.m_main && s.m_type == SectionTypeE::BREAK;
    bp.m_afterMainBreak = s.m_second;
    return padChordAt( m, bp, barInTrack );
}

void chordTones( int scale, int degree, int out[3] )
{
    for ( int i = 0; i < 3; ++i ) out[i] = scaleDegree( scale, degree + 2 * i ) % 12;
}

/**
 * @brief The pad voicing of a chord: root position, the fifth above the root, two upper voices.
 *
 * Rule 19 (18.09.2026): the chord's root is the lowest pad note, between D2 and C#3 (26.12.2026; an octave
 * higher before) with the fifth directly above it, so
 * the low register is full rather than a single note. The two upper voices are chosen from every pair
 * of chord tones above the fifth that completes the triad (the third must be one of them), with no
 * gap wider than an octave, by the smallest total movement from the voicing before -- the voice
 * leading of PLAN 5.7, exact rather than greedy. The bass voice itself moves as the roots do: that is
 * what root position means, and it is what the user asked for ("Auf jeden Fall den Pad-Grundton!").
 * Before 22.09.2026 the pad started at G3 and took any inversion, and the seed the user heard had
 * the root at the bottom of 24 of 96 chords in its first track. The chord is the one the pad may hold
 * (padChordIntervals): no b9, and on the bII the tonic with its minor sixth.
 */
std::vector<int> voiceChord( int scale, int key, int degree, int type, const std::vector<int> *previous )
{
    int       iv[4];
    int       rootSemis = 0;
    const int n = padChordIntervals( static_cast<ChordTypeE>( std::clamp( type, 0, NumChordTypes - 1 ) ), scale, degree,
                                     rootSemis, iv );
    const int rootPc = ( ( key + rootSemis ) % 12 + 12 ) % 12;
    const int root = PadLowest + ( ( rootPc - PadLowest ) % 12 + 12 ) % 12;   // D2 .. C#3
    const int fifth = root + iv[0];
    // The reference without a voicing before: every colour tone at its base position.
    std::vector<int> reference = { root, fifth };
    for ( int i = 1; i < n; ++i ) reference.push_back( root + iv[i] );
    const std::vector<int> &target = ( previous != nullptr && previous->size() >= 2 ) ? *previous : reference;
    // Every upper voice at its lowest octave over the fifth or one or two octaves up; the placement that
    // moves least from the target among those with adjacent voices a minor third (a fourth under F3) to an octave apart and
    // nothing over G4. If no placement of all the colour tones fits (a high root under a wide chord), the
    // top one is dropped and the search runs again -- the chord keeps its character before its size.
    // (The lowest octave, not the table's: the quartal chord's seventh is listed at 22 and may stand at 10,
    // right over the fifth, which the rule allows and the self test's brute force found.)
    int low[4] = {};
    for ( int i = 1; i < n; ++i )
    {
        low[i] = iv[i];
        while ( low[i] - 12 > iv[0] ) low[i] -= 12;
    }
    for ( int use = n; use >= 1; --use )
    {
        std::vector<int> best;
        int              bestCost = 1 << 30;
        const int        upper = use - 1;
        int              combos = 1;
        for ( int i = 0; i < upper; ++i ) combos *= 3;
        for ( int code = 0; code < combos; ++code )
        {
            std::vector<int> v = { root, fifth };
            int              c = code;
            for ( int i = 1; i < use; ++i )
            {
                v.push_back( root + low[i] + 12 * ( c % 3 ) );
                c /= 3;
            }
            std::sort( v.begin() + 2, v.end() );
            bool ok = v.back() <= PadHighest;
            for ( size_t k = 1; k < v.size() && ok; ++k )
            {
                const int gap = v[k] - v[k - 1];
                ok = gap >= ( v[k - 1] < LowThirdsTop ? 5 : 3 ) && gap <= 12;
            }
            if ( !ok ) continue;
            int          cost = 0;
            const size_t mn = std::min( v.size(), target.size() );
            for ( size_t k = 0; k < mn; ++k ) cost += std::abs( v[k] - target[k] );
            if ( cost < bestCost )
            {
                bestCost = cost;
                best = v;
            }
        }
        if ( !best.empty() ) return best;
    }
    return { root, fifth };
}

std::vector<int> liftLowSeconds( const std::vector<int> &voicing, const int ( &low )[4] )
{
    std::vector<int> out;
    for ( int pitch : voicing )
    {
        const bool beats = std::any_of( std::begin( low ), std::end( low ),
                                        [&]( int other )
                                        {
                                            return other > 0 && std::max( pitch, other ) < LowSecondsTop &&
                                                   pitch != other && std::abs( pitch - other ) <= 2;
                                        } );
        if ( beats ) pitch += 12;
        if ( std::find( out.begin(), out.end(), pitch ) == out.end() ) out.push_back( pitch );
    }
    std::sort( out.begin(), out.end() );
    return out;
}

std::vector<int> foundationVoicing( const std::vector<int> &voicing )
{
    if ( voicing.size() < 2 ) return voicing;
    // The sub in F#1 (46 Hz) .. F2 (22.09.2026, the brief: "immer eine Bassnote in Oktave 1 oder 2 mitfuehren ...
    // bis 50 Hz hinab"): an octave under the chord root where that stays at F#1 or above. A root of D2 .. F2 lies in
    // that octave itself since the pads went down (26.12.2026) and carries the foundation. The pad's high pass opens
    // to 40 Hz for it.
    const int sub = voicing[0] - 12;
    if ( sub < PadFoundationLowest )
        return std::vector<int>(
            voicing.begin(), voicing.begin() + static_cast<std::ptrdiff_t>( std::min<size_t>( 4, voicing.size() ) ) );
    // Root, fifth and the first colour tone over the sub: at most four voices, as before.
    std::vector<int> out = { sub, voicing[0], voicing[1] };
    if ( voicing.size() > 2 ) out.push_back( voicing[2] );
    return out;
}

int voicingMovement( const std::vector<int> &a, const std::vector<int> &b )
{
    int s = 0;
    for ( size_t i = 0; i < a.size() && i < b.size(); ++i ) s += std::abs( a[i] - b[i] );
    return s;
}

int bassChordShift( const PadChord &chord, int scale, int bassRoot )
{
    int iv[4], shift = 0;
    padChordIntervals( static_cast<ChordTypeE>( std::clamp( chord.m_type, 0, NumChordTypes - 1 ) ), scale,
                       chord.m_degree, shift, iv );
    if ( shift > 6 && bassRoot + shift - 12 >= 28 ) shift -= 12;   // the nearer octave, never under E1
    return shift;
}

}   // namespace phos
