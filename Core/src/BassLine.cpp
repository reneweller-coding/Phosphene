/**
 * @file
 * @brief Draws the track's two-bar bass line (phos/BassLine.h).
 * @author Rene Weller
 */
#include "phos/BassLine.h"

#include "phos/Harmony.h"
#include "phos/Dsp.h"
#include <algorithm>

namespace phos
{

namespace
{

/**
 * The five styles. The families: over the packs' basses `.xxx` is the main figure of 59 to 96 %, the gallop, the offbeat and
 * the skip of a tenth each, triplets of 4 % (counted 25.12.2026); Progressive and Goa are the two with a slower or a swaying
 * figure, Dark Forest and Hi-Tech keep rolling. The chance of a line and the tones' weights: the packs' degrees are the
 * tonic 68, the third 8, the fourth 6, the seventh 5, the fifth 3, the second and the sixth 2 each; which style takes more of
 * them than another is a judgement, not a measurement -- the dark ones hold their root longest.
 */
const BassStyle Styles[NumStyles] = {
    // rolling, gallop, skip, offbeat, triplet; a line; elsewhere; third, fourth, fifth, sixth, seventh below, second
    { { 0.46, 0.20, 0.08, 0.06, 0.20 }, 0.80f, 0.30f, { 6.0, 4.0, 4.0, 3.0, 5.0, 1.0 } },   // Goa
    { { 0.58, 0.18, 0.10, 0.06, 0.08 }, 0.75f, 0.22f, { 8.0, 5.0, 4.0, 1.5, 5.0, 1.5 } },   // Full-On
    { { 0.28, 0.26, 0.16, 0.20, 0.10 }, 0.70f, 0.35f, { 8.0, 5.0, 5.0, 2.0, 6.0, 3.0 } },   // Progressive
    { { 0.66, 0.12, 0.08, 0.03, 0.11 }, 0.45f, 0.10f, { 8.0, 3.0, 2.0, 4.0, 4.0, 1.0 } },   // Dark Forest
    { { 0.60, 0.10, 0.10, 0.02, 0.18 }, 0.55f, 0.12f, { 8.0, 4.0, 3.0, 2.0, 5.0, 1.0 } },   // Hi-Tech
};

constexpr LineRoleE T = LineRoleE::TONIC;    ///< short for the table below
constexpr LineRoleE O = LineRoleE::OCTAVE;   ///< short for the table below
constexpr LineRoleE F = LineRoleE::FIRST;    ///< short for the table below
constexpr LineRoleE S = LineRoleE::SECOND;   ///< short for the table below

constexpr int   Cells = 10;                  ///< how many figures of a beat there are
/** @brief The figures: which tone of the line each of a beat's slots plays. */
const LineRoleE Cell[Cells][LineSlots] = {   // with their shares in the packs, percent of all beats
    { T, F, T }, { T, T, T }, { T, T, F },   // 20, 12.5, 11
    { T, F, F }, { T, O, T }, { T, O, O },   // 8.5, 7, 3
    { T, T, O }, { F, T, F }, { F, T, T },   // 3, 2, 2
    { F, F, F }
};                                                                  // 2
const double Calm[Cells] = { 20, 28, 9, 4, 8, 1, 2, 0, 1, 0 };      ///< the odd beats: they carry the pulse
const double Lively[Cells] = { 20, 3, 14, 12, 7, 3, 4, 3, 2, 2 };   ///< the even ones: they lead on

/**
 * @brief An index by weight.
 * @param[in,out] r  the stream
 * @param[in]     w  the weights
 * @param[in]     n  how many
 * @return the index
 */
int draw( Rng &r, const double *w, int n )
{
    double sum = 0.0;
    for ( int i = 0; i < n; ++i ) sum += w[i];
    double x = r.uniform() * sum;
    for ( int i = 0; i < n; ++i )
    {
        if ( x < w[i] ) return i;
        x -= w[i];
    }
    return n - 1;
}

}   // namespace

const BassStyle &bassStyle( StyleIdE id )
{
    return Styles[std::clamp( static_cast<int>( id ), 0, NumStyles - 1 )];
}

bool BassLine::on( const BassStyle &style, float variation ) const
{
    return m_draw < style.m_line * std::min( 1.25f, 2.5f * variation );
}

int BassLine::semitones( int bar, int beat, int slot, bool climax ) const
{
    const LineRoleE *cell = m_role[bar & 1][beat & 3];
    LineRoleE        role = cell[std::clamp( slot, 0, LineSlots - 1 )];
    if ( climax && slot == 1 && ( beat & 1 ) == 1 &&
         std::all_of( cell, cell + LineSlots, []( LineRoleE q ) { return q == T; } ) )
        role = O;
    const int root = ( bar & 1 ) == 1 ? m_root[beat & 3] : 0;
    if ( role == T ) return root;
    if ( role == O ) return root + 12;
    // On another root the other tones give way to the track's tonic, which keeps the key; on the seventh, a whole tone
    // under it, to the fourth.
    if ( root != 0 ) return root == -2 ? 5 : ( root < 0 ? 0 : 12 );
    return m_tone[role == F ? 0 : 1];
}

BassLine drawBassLine( uint64_t seed, const BassStyle &style, int scale )
{
    BassLine line;
    Rng      r;
    r.seed( seed );
    line.m_draw = static_cast<float>( r.uniform() );

    // The two other tones: out of the scale, never one that rubs on the tonic (Harmony.h).
    static const int Degree[LineTones] = { 2, 3, 4, 5, 6, 1 };
    int              semis[LineTones];
    double           w[LineTones];
    for ( int i = 0; i < LineTones; ++i )
    {
        semis[i] = scaleDegree( scale, Degree[i] ) - ( Degree[i] == 6 ? 12 : 0 );
        const int pc = ( semis[i] + 12 ) % 12;
        w[i] = rubsTonic( pc ) || pc == 6 ? 0.0 : style.m_tone[i];
    }
    for ( int k = 0; k < 2; ++k )
    {
        const int i = draw( r, w, LineTones );
        line.m_tone[k] = static_cast<int8_t>( semis[i] );
        w[i] = 0.0;
    }

    // The first bar: a calm beat and a lively one in turn, or the lively one only at the end, or a third at the end.
    static const double Order[3] = { 0.45, 0.3, 0.25 };
    const int calm = draw( r, Calm, Cells ), lively = draw( r, Lively, Cells ), last = draw( r, Lively, Cells );
    const int order = draw( r, Order, 3 );
    const int beats[LineBeats] = { calm, order == 1 ? calm : lively, calm, order == 2 ? last : lively };
    for ( int b = 0; b < LineBeats; ++b )
        for ( int s = 0; s < LineSlots; ++s ) line.m_role[0][b][s] = line.m_role[1][b][s] = Cell[beats[b]][s];

    // The second: the other tone throughout, over its second half, or a run at its end.
    static const double Answer[3] = { 0.45, 0.3, 0.25 };
    const int           answer = draw( r, Answer, 3 );
    for ( int b = answer == 1 ? 2 : 0; answer != 2 && b < LineBeats; ++b )
        for ( LineRoleE &q : line.m_role[1][b] )
            if ( q == F ) q = S;
    if ( answer == 2 )
    {
        const bool up = r.uniform() < 0.5;
        line.m_role[1][LineBeats - 1][0] = T;
        line.m_role[1][LineBeats - 1][1] = up ? F : S;
        line.m_role[1][LineBeats - 1][2] = up ? S : F;
    }

    // Another root under the second bar or its second half (in the packs in three of ten loops, on the even bars): the
    // fourth, the third, the seventh below or the fifth. Not the sixth: the drone's fifth would lie a semitone under it.
    static const int    RootDegree[4] = { 3, 2, 6, 4 };
    static const double RootWeight[4] = { 0.4, 0.22, 0.2, 0.18 };
    const bool          elsewhere = r.uniform() < style.m_elsewhere;
    const int           rootDegree = RootDegree[draw( r, RootWeight, 4 )];
    const bool          half = r.uniform() < 0.5;
    int                 root = scaleDegree( scale, rootDegree ) - ( rootDegree == 6 ? 12 : 0 );
    if ( rubsTonic( ( root + 12 ) % 12 ) ) root = scaleDegree( scale, 3 );
    for ( int b = half ? 2 : 0; elsewhere && b < LineBeats; ++b ) line.m_root[b] = static_cast<int8_t>( root );
    return line;
}

}   // namespace phos
