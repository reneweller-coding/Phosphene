/**
 * @file MelodyFit.cpp
 * @brief One harmony for every voice of a bar, and the realisation of the written lines over it (29.12.2026).
 *
 * Until 29.12.2026 every melodic part had its own idea of the bar's chord: the pad played padChordAt's chord, the arp
 * the first progression's slot whatever the section, the stab suspensions of its own, lead, counter and acid the tonic
 * chord, while bass and drone went with the pad (28.12.2026). Counted over 16 sets, 32 % of the lead's and 34 % of the
 * counter's notes stood outside the chord that sounded, and most of them did not step on into it; by ear the voices
 * did not fit together. Now harmonyAt answers for all of them, and the plan's cells -- drawn against the tonic, and
 * kept that way, because the tonic is where a motif is learned -- are played over the bar's chord by fitLine: the same
 * rhythm, the same contour, chord tones where a note is long or stressed, and short passing notes only where they step
 * into one.
 * @author Rene Weller
 */
#include "MelodyInternal.h"

#include "Salts.h"
using namespace phos::salts::melody;   // the melody's seed salts (Salts.h)

namespace phos
{

using namespace mel;

int chordTypeIn( int scale, int degree, int type )
{
    auto holds = [&]( ChordTypeE t ) { return chordTypeFits( scale, degree, t ) && padAvoidsRubs( scale, degree, t ); };
    if ( holds( static_cast<ChordTypeE>( std::clamp( type, 0, NumChordTypes - 1 ) ) ) ) return type;
    for ( const ChordTypeE t : { ChordTypeE::TRIAD, ChordTypeE::SUS4, ChordTypeE::SUS2 } )
        if ( holds( t ) ) return static_cast<int>( t );
    return type;
}

bool harmonyMoves( const MelodyPlan &m, const BarPlan &bp )
{
    auto plays = [&]( MelodyPartE part )
    { return m.m_present[mpIndex( part )] && ( bp.m_parts & partBit( part ) ) != 0; };
    if ( plays( MelodyPartE::PAD ) ) return true;
    // Without a pad the arp carries the changes in the tonal styles; a buildup stays on the tonic and waits.
    return m.m_tonal && plays( MelodyPartE::ARP ) && bp.m_type != SectionTypeE::BUILD;
}

BarHarmony harmonyAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack )
{
    BarHarmony h;
    h.m_scale = bp.m_scale >= 0 && bp.m_scale < NumScales && m.m_mode[bp.m_scale].m_built ? bp.m_scale : m.m_scale;
    h.m_chord = padChordAt( m, bp, barInTrack );
    h.m_moves = harmonyMoves( m, bp );
    // Where nothing states a chord there is only the tonic's own triad.
    const int degree = h.m_moves ? h.m_chord.m_degree : 0;
    const int type = h.m_moves ? h.m_chord.m_type : static_cast<int>( ChordTypeE::TRIAD );
    int       iv[4];
    const int n = padChordIntervals( static_cast<ChordTypeE>( std::clamp( type, 0, NumChordTypes - 1 ) ), h.m_scale,
                                     degree, h.m_root, iv );
    h.m_degree = h.m_root == scaleDegree( h.m_scale, degree ) % 12 ? degree : 0;   // the bII stands on the tonic
    h.m_tones = 1u << h.m_root;
    for ( int i = 0; i < n; ++i ) h.m_tones |= 1u << ( ( h.m_root + iv[i] ) % 12 );
    return h;
}

int bassChordShift( const BarHarmony &harmony, int bassRoot )
{
    int shift = harmony.m_root;
    if ( shift > 6 && bassRoot + shift - 12 >= 28 ) shift -= 12;   // the nearer octave, never under E1
    return shift;
}

std::vector<int> stabChord( const BarHarmony &harmony, int key, int spread )
{
    const int        rootPc = ( ( key + harmony.m_root ) % 12 + 12 ) % 12;
    const int        root = ArpLowest + ( ( rootPc - ArpLowest ) % 12 + 12 ) % 12;   // G3 .. F#4
    std::vector<int> above;
    for ( int d = 1; d < 12; ++d )
        if ( harmony.has( harmony.m_root + d ) ) above.push_back( d );
    std::vector<int> out = { root };
    for ( const int d : above )
        if ( out.size() < 4 ) out.push_back( root + d + ( spread == 1 && d < 6 ? 12 : 0 ) );   // the third as a tenth
    if ( spread != 2 && out.size() < 4 ) out.push_back( root + 12 );
    std::sort( out.begin(), out.end() );
    return out;
}

namespace mel
{

void fitLine( std::vector<FitNote> &notes, const BarHarmony &harmony, int key, int lo, int hi, FitE kind, int after )
{
    constexpr int    Reach = 7;            // semitones a note may be moved
    constexpr double Never = 40.0;         // a non-chord tone where only the chord may stand, or one that hangs
    constexpr double Infinite = 1e18;      // no path
    const size_t     n = notes.size();
    if ( n == 0 ) return;
    const bool run = kind == FitE::RUN;
    auto       pcOf = [&]( int pitch ) { return ( ( pitch - key ) % 12 + 12 ) % 12; };
    auto       chord = [&]( int pitch ) { return harmony.has( pcOf( pitch ) ); };
    // A melody keeps its span: high notes rather go up to the next chord tone and low ones down than towards each other.
    double middle = 0.0;
    for ( const FitNote &f : notes ) middle += f.m_written / static_cast<double>( n );
    // The candidates of every note and what each costs by itself.
    std::vector<std::vector<std::pair<int, double>>> cand( n );
    for ( size_t i = 0; i < n; ++i )
    {
        const FitNote &f = notes[i];
        const bool     heavy = f.m_step % ( kind == FitE::ARP ? 4 : 8 ) == 0 || f.m_len >= 3 || f.m_rest;
        for ( int p = std::max( lo, f.m_written - Reach ); p <= std::min( hi, f.m_written + Reach ); ++p )
        {
            const int pc = pcOf( p );
            if ( !inScale( harmony.m_scale, pc ) && !chord( p ) ) continue;
            const bool inward = ( p - f.m_written ) * ( f.m_written - middle ) < 0.0;
            double     cost = ( kind == FitE::LINE ? ( inward ? 0.6 : 0.35 ) : 0.45 ) * std::abs( p - f.m_written );
            if ( !chord( p ) )
            {
                if ( heavy ) cost += Never;
                if ( f.m_step % 4 == 0 ) cost += 1.0;
                if ( f.m_len == 2 && !run ) cost += 0.6;
                if ( p != f.m_written ) cost += isColourTone( harmony.m_scale, pc ) ? 3.5 : 1.5;
            }
            if ( f.m_rest && pc != harmony.m_root && pc != ( harmony.m_root + 7 ) % 12 ) cost += 6.0;
            cand[i].emplace_back( p, cost );
        }
        if ( cand[i].empty() ) cand[i].emplace_back( std::clamp( f.m_written, lo, hi ), 0.0 );
    }
    // A passing note is one that steps into the chord within the next two notes and a beat.
    auto resolves = [&]( size_t i, int p, size_t j, int q )
    {
        const int d = std::abs( q - p );
        return notes[j].m_step - notes[i].m_step <= 4 && d >= 1 && d <= 2 && chord( q );
    };
    auto hangs = [&]( size_t i )
    {
        const bool weak = notes[i].m_step % 4 != 0 && notes[i].m_len < 2;
        return kind == FitE::LINE ? Never : ( !weak ? 6.0 : ( run ? 1.0 : 0.5 ) );
    };
    auto interval = [&]( size_t i, int p, int q )
    {
        const int was = notes[i + 1].m_written - notes[i].m_written, is = q - p;
        double    cost = 0.25 * std::abs( is - was );
        if ( was * is < 0 )
            cost += 1.6;
        else if ( ( was == 0 ) != ( is == 0 ) )
            cost += was == 0 ? 0.9 : 1.1;
        return cost;
    };
    // The cheapest path over pairs of neighbours: the state is (the note before, this note).
    const size_t                     none = 1;
    std::vector<std::vector<double>> best( n );
    std::vector<std::vector<int>>    from( n );
    best[0].resize( cand[0].size() * none );
    for ( size_t b = 0; b < cand[0].size(); ++b ) best[0][b] = cand[0][b].second;
    for ( size_t i = 1; i < n; ++i )
    {
        const size_t A = i >= 2 ? cand[i - 2].size() : none, B = cand[i - 1].size(), C = cand[i].size();
        best[i].assign( B * C, Infinite );
        from[i].assign( B * C, 0 );
        for ( size_t a = 0; a < A; ++a )
            for ( size_t b = 0; b < B; ++b )
            {
                const double so = best[i - 1][a * B + b];
                if ( so >= Infinite ) continue;
                const int p1 = cand[i - 1][b].first;
                for ( size_t c = 0; c < C; ++c )
                {
                    const int p2 = cand[i][c].first;
                    double    cost = so + cand[i][c].second + interval( i - 1, p1, p2 );
                    if ( i >= 2 )
                    {
                        const int p0 = cand[i - 2][a].first;
                        if ( !chord( p0 ) && !resolves( i - 2, p0, i - 1, p1 ) && !resolves( i - 2, p0, i, p2 ) )
                            cost += hangs( i - 2 );
                        const bool sameWritten = notes[i].m_written == notes[i - 2].m_written;
                        // Three times the same note is no line, and an acid's cell never has it.
                        if ( p0 == p2 && p1 == p0 )
                            cost += sameWritten && notes[i - 1].m_written == notes[i].m_written ? 0.0 : ( run ? 8.0 : 2.0 );
                        else if ( p0 == p2 && !sameWritten )
                            cost += 0.35;
                    }
                    if ( cost < best[i][b * C + c] )
                    {
                        best[i][b * C + c] = cost;
                        from[i][b * C + c] = static_cast<int>( a );
                    }
                }
            }
    }
    // The last two notes may lean on the first of the next bar.
    const size_t last = n - 1, C = cand[last].size();
    auto         leads = [&]( int p )
    { return after >= 0 && chord( after ) && std::abs( after - p ) >= 1 && std::abs( after - p ) <= 2; };
    size_t       at = 0;
    double       least = Infinite;
    for ( size_t s = 0; s < best[last].size(); ++s )
    {
        double    cost = best[last][s];
        const int p2 = cand[last][s % C].first;
        if ( !chord( p2 ) && !leads( p2 ) ) cost += hangs( last );
        // No three alike over the bar line either.
        if ( run && p2 == after && notes[last].m_written != after ) cost += 3.0;
        if ( run && p2 == after && n >= 2 && cand[last - 1][s / C].first == after ) cost += 8.0;
        if ( n >= 2 )
        {
            const int p1 = cand[last - 1][s / C].first;
            if ( !chord( p1 ) && !resolves( last - 1, p1, last, p2 ) ) cost += hangs( last - 1 );
        }
        if ( cost < least )
        {
            least = cost;
            at = s;
        }
    }
    for ( size_t i = last;; --i )
    {
        const size_t size = cand[i].size();
        notes[i].m_pitch = cand[i][at % size].first;
        if ( i == 0 ) break;
        at = static_cast<size_t>( from[i][at] ) * cand[i - 1].size() + at / size;
    }
}

void landLine( std::vector<FitNote> &notes, int latest, int hold, int end )
{
    size_t keep = 0;
    while ( keep < notes.size() && notes[keep].m_step <= latest ) ++keep;
    if ( keep == 0 ) return;
    notes.resize( keep );
    FitNote &f = notes.back();
    f.m_len = std::max( 1, std::min( std::max( f.m_len, hold ), end - f.m_step ) );
    f.m_rest = true;
}

int breathStep( const MelodyPlan &m, int barInTrack )
{
    const int b = barInTrack % 8;
    if ( b == 7 ) return m.m_breathEnd;
    return b % m.m_breathEvery == m.m_breathEvery - 1 ? m.m_breathStep : -1;
}

void makeBreath( MelodyPlan &m, uint64_t seed )
{
    Rng r;
    r.seed( seed ^ SaltBreath );
    // Counted over 193 trance files a melody rests every second bar in the middle, and a quarter of them only every
    // eighth: half of the tracks breathe every second bar, a third every fourth, the rest at the phrase's end alone.
    const double u = r.uniform();
    m.m_breathEvery = u < 0.5 ? 2 : ( u < 0.85 ? 4 : 8 );
    static const int Mid[3] = { 9, 10, 12 }, End[3] = { 4, 6, 8 };
    m.m_breathStep = Mid[r.below( 3 )];
    m.m_breathEnd = End[r.below( 3 )];
    // A pickup of two or three sixteenths into the next phrase, in two tracks of five.
    const bool pickup = r.uniform() < 0.4f;
    const int  length = 2 + r.below( 2 );
    m.m_pickup = pickup ? length : 0;
}

}   // namespace mel

}   // namespace phos
