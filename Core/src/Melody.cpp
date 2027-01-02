/**
 * @file Melody.cpp
 * @brief The line machinery (symbols, allowed sets, the constrained draw and its repair), the melody plan, and the
 *        bars of the melodic parts. The parts' makers are in MelodyHarmony.cpp, MelodyLead.cpp and MelodyParts.cpp,
 *        the bar's chord and how a written line is played over it in MelodyFit.cpp.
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
 * @brief The measured tension curve of a role: deviation of Lerdahl instability from the role's mean.
 *
 * Counted by Tools/corpus/measure_tension.py over 655 deduplicated corpus lines (655 of 666; the
 * near-duplicate pass of Tools/train/dataset.py). @c beat holds the mean instability of each beat of
 * the bar minus the role's own mean over the four beats, and @c parity half the paired per-line
 * difference between the odd and the even bar of a two-bar pair, so that the even bar gets
 * @c -parity and the odd bar @c +parity.
 *
 * | role | beat 1 | beat 2 | beat 3 | beat 4 | beat 4 - beat 1 (paired, 95 %) | bar parity (paired, 95 %) |
 * |------|--------|--------|--------|--------|--------------------------------|---------------------------|
 * | acid | 0.994  | 1.198  | 1.270  | 1.230  | +0.446 [+0.164, +0.760]        | +0.139 [+0.044, +0.248]   |
 * | lead | 1.169  | 1.318  | 1.406  | 1.636  | +0.552 [+0.318, +0.788]        | +0.199 [+0.074, +0.323]   |
 * | arp  | 0.960  | 1.000  | 1.048  | 1.219  | +0.287 [+0.212, +0.360]        | +0.116 [+0.089, +0.144]   |
 *
 * Every interval excludes zero, so both effects are real. What the corpus does **not** show is the
 * eight-bar schedule the review proposed: there is no peak in bar 7, and the last note of a bar is
 * *less* often a tonic or a fifth as a four-bar group goes on (arp 0.731 to 0.596, acid 0.638 to
 * 0.538, lead 0.582 to 0.484), the opposite of a phrase-final resolution. So only these two effects
 * are implemented.
 */
/** @brief A role's tension: per beat of the bar and the bar parity. */
struct TensionCurve
{
    double m_beat[4];   ///< the tension on each beat of the bar
    double m_parity;    ///< the bar parity's
};
/** @brief Each role's tension over the beats of a bar and its bar parity. */
constexpr TensionCurve TensionCurves[NumCorpusRoles] = {
    { { -0.179, 0.025, 0.097, 0.057 }, 0.070 },     // acid
    { { -0.213, -0.064, 0.024, 0.254 }, 0.100 },    // lead
    { { -0.097, -0.057, -0.009, 0.162 }, 0.058 },   // arp
};

/**
 * @brief How hard the measured curve tilts a position's weights, per role.
 *
 * The weights are an exponential tilt @c exp(TensionTilt * D * instability). A first-order estimate
 * says the expected instability at a position then moves by about @c tilt * D * Var(instability)
 * over the position's allowed set, which for the seven degrees of a minor mode is roughly 1.27 and
 * would put the tilt near 0.8. **Measured, that overshoots by three to one**: at 0.8 the composer's
 * own lines came out at a lead beat contrast of +1.13 against the corpus's +0.55 and a lead parity
 * of +0.74 against +0.20 -- the model's own distribution reacts far more sharply to a tilt than a
 * uniform allowed set would. The tilt was therefore calibrated backwards from the measurement, over
 * 400 tracks per setting:
 *
 * | tilt   | acid beat | lead beat | acid parity | lead parity |
 * |--------|-----------|-----------|-------------|-------------|
 * | 0.00   | +0.147    | +0.381    | +0.062      | +0.203      |
 * | 0.20   | +0.228    | +0.558    | +0.079      | +0.276      |
 * | 0.28   | +0.235    | +0.603    | +0.106      | +0.316      |
 * | 0.40   | +0.265    | +0.696    | +0.101      | +0.376      |
 * | corpus | +0.446    | +0.552    | +0.139      | +0.199      |
 *
 * 0.20 puts the lead's beat contrast on the corpus value and all four inside the corpus's own 95 %
 * intervals; 0.40 pushes the lead's parity out of its interval, and 0 -- the behaviour before this
 * round -- leaves the acid's beat contrast below its interval. The acid moves least, because its own
 * corpus model already dominates its within-bar shape. The self test re-measures all four.
 *
 * **The arp is 0 on purpose.** Its allowed set is the chord and nothing else (PLAN 6.5: every arp
 * note is a chord tone), and within one triad the three pitch classes carry Lerdahl instabilities of
 * only 0, 2 and 1. At a tilt of 0.8 the arp's measured beat contrast came out at +0.017 against a
 * corpus value of +0.287: there is simply not enough stability variance inside a triad for the curve
 * to act on. Carrying it would mean letting the arp off the chord, which is a bigger change than the
 * curve is worth, so the arp's curve is reported and not implemented.
 */
constexpr double TensionTilt[NumCorpusRoles] = { 0.20, 0.20, 0.0 };

/**
 * @brief How much of the tilt the bar-parity term carries, relative to the within-bar term.
 *
 * Measured, not assumed. With one gain for both halves of the curve the calibrated tilt put the beat
 * contrast where the corpus has it (+0.47 against +0.45 for the acid, +0.43 against +0.55 for the
 * lead) but the bar parity at +0.33 and +0.37 against corpus means of +0.14 and +0.20 -- outside the
 * corpus's own intervals. The reason is structural: the parity term is a constant offset over a
 * whole bar and moves a line's mean about twice as hard as a difference *within* a bar does. So the
 * parity term carries half the gain, which is what puts both contrasts inside both intervals.
 */
constexpr double ParityGain = 0.5;

/**
 * @brief The curve's tilt at one step of a pattern: the measured deviation times the role's tilt.
 * @param[in] role  which role's measured curve
 * @param[in] step  sixteenths from the start of the pattern
 * @param[in] bars  the pattern's length in bars; under two the bar-parity term has nowhere to live and is dropped,
 *                  because a one-bar cell is replayed in every bar and would otherwise be biased to the stable side of
 *                  a contrast that is about the *pair* of bars.
 * @return 0 where the curve is not implemented (the arp), which leaves the allowed sets exactly as they were before
 *         16.09.2026.
 */
double tensionAt( CorpusRoleIdE role, int step, int bars )
{
    const int r = static_cast<int>( role );
    if ( TensionTilt[r] == 0.0 ) return 0.0;
    const TensionCurve &c = TensionCurves[r];
    double              d = c.m_beat[( ( step % 16 ) + 16 ) % 16 / 4];
    if ( bars >= 2 ) d += ParityGain * ( ( ( step / 16 ) % 2 == 0 ) ? -c.m_parity : c.m_parity );
    return TensionTilt[r] * d;
}

/**
 * @brief The share of a role's notes that are colour tones, at the arc's full colour (rule 2).
 *
 * The one mechanism for colour since 18.09.2026. The flat second and the upper note of an augmented
 * second are kept out of every sampler set and are placed only at drawn colour slots -- a weak
 * sixteenth followed at once by the tonic -- so the share is what these numbers ask for and nothing
 * the model or the arc could push on top. Before, the arc lifted the colour tones by 1 + 2 * colour
 * in the lead's sets and the neural model's mode table lifted the same tones again; the lead came
 * out at 0.34 to 0.42 in the colourful modes (self test, section "genre rules", before) against the
 * corpus's 0.14 (section "the mode's colour"), and in Phrygian that meant a lead parked on the b2.
 *
 * The values sit a little under the corpus's in-mode shares (acid 0.137, lead 0.141, arp 0.157,
 * measured by the mode-colour section on the three packs) because a colour tone is now always a
 * passing note: the corpus counts every b2, held ones included, and the rules allow none of those.
 * The arp's is the smallest because rule 13 asks for the b2 only as a "short glint". The arc's
 * colour (Composer.cpp: style x arc, 0.82 at the default) scales the target between 0.6 and 1.0 of
 * these values: Farbood's dissonance as one of the quantities an energy arc moves.
 */
constexpr double ColourShare[NumCorpusRoles] = { 0.11, 0.13, 0.055 };

/**
 * @brief The target colour share of a role at the arc's colour @p colour (0..1).
 * @param[in] role    the role
 * @param[in] colour  the arc's colour, 0..1
 * @return the target share
 */
double colourTarget( CorpusRoleIdE role, float colour )
{
    return ColourShare[static_cast<int>( role )] *
           ( 0.6 + 0.4 * std::clamp( static_cast<double>( colour ), 0.0, 1.0 ) );
}

/**
 * @brief The colour tones of a mode as pitch classes above the tonic (Harmony.h, isColourTone) -- for the acid and
 *        the lead (@p line) without the Phrygian family's b2, which is a degree of theirs (isLineColourTone).
 * @param[in] scale  the mode
 * @param[in] line   true for the acid and the lead
 * @return the pitch classes
 */
std::vector<int> colourPcs( int scale, bool line )
{
    std::vector<int> out;
    for ( int d = 0; d < 7; ++d )
    {
        const int pc = scaleDegree( scale, d ) % 12;
        if ( line ? isLineColourTone( scale, pc ) : isColourTone( scale, pc ) ) out.push_back( pc );
    }
    return out;
}

/**
 * @brief Whether a set admits nothing at all.
 * @param[in] a  the set
 * @return true when it admits nothing
 */
bool emptySet( const std::vector<uint8_t> &a )
{
    for ( uint8_t v : a )
        if ( v != 0 ) return false;
    return true;
}

/**
 * @brief Allowed symbols: the chord's tones in [lo, hi], optionally tilted by the tension curve.
 * @param[in] scale       index into ScaleSteps
 * @param[in] degree      the chord's scale degree
 * @param[in] rootOffset  the part root's distance from the key, in semitones
 * @param[in] lo          the interval range to the part root
 * @param[in] hi          the interval range to the part root
 * @param[in] tension     the tension curve's tilt at this position (tensionAt); 0 leaves the set flat
 * @param[in] noColour    leave out the chord tones that are colour tones of the mode (rule 1: those are neighbour tones
 *                        and are placed only at colour slots)
 * @return the allowed symbols
 */
std::vector<uint8_t> chordSet( int scale, int degree, int rootOffset, int lo, int hi, double tension = 0.0,
                               bool noColour = false )
{
    int pcs[3];
    chordTones( scale, degree, pcs );
    std::vector<uint8_t> a( static_cast<size_t>( CorpusAlphabet ), 0 );
    std::vector<double>  w( static_cast<size_t>( CorpusAlphabet ), 0.0 );
    for ( int rel = lo; rel <= hi; ++rel )
    {
        if ( rel < CorpusRelMin || rel > CorpusRelMax ) continue;
        const int pc = ( ( rel + rootOffset ) % 12 + 12 ) % 12;
        if ( pc != pcs[0] && pc != pcs[1] && pc != pcs[2] ) continue;
        if ( noColour && isColourTone( scale, pc ) ) continue;
        if ( tension == 0.0 )
            a[static_cast<size_t>( sym( rel ) )] = 1;
        else
            w[static_cast<size_t>( sym( rel ) )] = std::exp( tension * lerdahlInstability( rel + rootOffset ) );
    }
    if ( tension != 0.0 ) quantise( w, a );
    return a;
}

/**
 * @brief An allowed-symbol set that admits the one interval @p rel.
 * @param[in] rel  the interval
 * @return the set
 */
std::vector<uint8_t> single( int rel )
{
    std::vector<uint8_t> a( static_cast<size_t>( CorpusAlphabet ), 0 );
    a[static_cast<size_t>( sym( rel ) )] = 1;
    return a;
}

/**
 * @brief Where a colour tone and its resolution stand: the colour pitch nearest to @p near inside
 *        [lo, hi], and the tonic nearest to it inside [lo, resHi].
 *
 * With @p line set (the acid's or the lead's slot) the Phrygian family's b2 is a degree there, not a colour
 * (25.09.2026), so a slot of theirs in plain Phrygian has nothing to place.
 * @param[in]     scale       the mode
 * @param[in]     rootOffset  the part root over the tonic
 * @param[in]     lo          the lowest interval
 * @param[in]     hi          the highest interval
 * @param[in]     resHi       the resolution's highest interval
 * @param[in]     near        the interval to stay near
 * @param[in,out] cr          the random stream
 * @param[out]    colourRel   the colour tone's interval
 * @param[out]    tonicRel    the resolution's interval
 * @param[in]     line        true for the acid's or the lead's slot
 * @return false where the mode has no colour tone or neither fits the window
 */
bool placeColour( int scale, int rootOffset, int lo, int hi, int resHi, int near, Rng &cr, int &colourRel,
                  int &tonicRel, bool line )
{
    const std::vector<int> pcs = colourPcs( scale, line );
    if ( pcs.empty() ) return false;
    // The sampler's alphabet ends at CorpusRelMin / CorpusRelMax: a pitch outside it could not be
    // written into a set (sym() would clamp it onto another pitch -- the arp's glint under a G#3
    // anchor landed on the anchor itself).
    lo = std::max( lo, CorpusRelMin );
    hi = std::min( hi, CorpusRelMax );
    resHi = std::min( resHi, CorpusRelMax );
    // The flat second is the genre's signature interval (Easwaran 2004): twice as likely as the others.
    std::vector<double> w;
    for ( int pc : pcs ) w.push_back( pc == 1 ? 2.0 : 1.0 );
    const int pc = pcs[static_cast<size_t>( drawIndex( cr, w.data(), static_cast<int>( w.size() ) ) )];
    int       best = 1 << 20;
    for ( int rel = lo; rel <= hi; ++rel )
        if ( ( ( ( rel + rootOffset ) % 12 ) + 12 ) % 12 == pc && std::abs( rel - near ) < std::abs( best - near ) )
            best = rel;
    if ( best == ( 1 << 20 ) ) return false;
    int tonic = 1 << 20;
    for ( int rel = lo; rel <= resHi; ++rel )
        if ( ( ( ( rel + rootOffset ) % 12 ) + 12 ) % 12 == 0 && std::abs( rel - best ) < std::abs( tonic - best ) )
            tonic = rel;
    if ( tonic == ( 1 << 20 ) ) return false;
    colourRel = best;
    tonicRel = tonic;
    return true;
}

/**
 * @brief Onsets over @p steps sixteenths from the role's corpus counts; the first step always sounds.
 * @param[in,out] r      the random stream
 * @param[in]     role   the role's counts
 * @param[in]     steps  the sixteenths
 * @return the onset steps
 */
std::vector<int> drawOnsets( Rng &r, const CorpusRole &role, int steps )
{
    std::vector<int> on;
    int              prev = 1;
    for ( int s = 0; s < steps; ++s )
    {
        const auto  &c = role.m_onset[s % 16][prev];
        const double total = static_cast<double>( c[0] ) + c[1];
        const double pOn = total > 0.0 ? c[1] / total : 0.5;
        const bool   hit = s == 0 || r.uniform() < pOn;
        if ( hit ) on.push_back( s );
        prev = hit ? 1 : 0;
    }
    return on;
}

/**
 * @brief A length in sixteenths from the role's counts at @p step, capped by @p gap.
 * @param[in,out] r     the random stream
 * @param[in]     role  the role's counts
 * @param[in]     step  the onset's sixteenth
 * @param[in]     gap   the sixteenths to the next onset
 * @return the length in sixteenths
 */
int drawLength( Rng &r, const CorpusRole &role, int step, int gap )
{
    double w[8];
    for ( int k = 0; k < 8; ++k ) w[k] = role.m_length[step % 16][k + 1];
    return std::clamp( drawIndex( r, w, 8 ) + 1, 1, std::max( 1, gap ) );
}

/** @brief The uniform source the sampler draws from. */
struct Uniform
{
    Rng *m_r;   ///< the stream
    /**
     * @brief A uniform draw in [0, 1).
     * @return the draw
     */
    double operator()() const { return static_cast<double>( m_r->uniform() ); }
};

/**
 * @brief The per-note conditioning of a line, from the onset steps the maker has already drawn.
 *
 * docs/MODEL_FORMAT.md section 3: the stage-B model is told, for the note it is about to predict,
 * where in the bar it sits, which bar of the pattern that is, how far the next note is and roughly
 * how far into the line it stands. All four are known before any pitch exists, because all three
 * makers here draw the rhythm first. The steps are relative to the pattern the line belongs to --
 * one acid pattern, one two-bar lead window, one arp cell -- not to the track.
 * @param[in] steps  the onset steps
 * @return the conditioning per note
 */
std::vector<NoteCond> noteConds( const std::vector<int> &steps )
{
    std::vector<NoteCond> c( steps.size() );
    for ( size_t i = 0; i < steps.size(); ++i )
    {
        const int  s = steps[i];
        const bool hasNext = i + 1 < steps.size();
        c[i].m_step = ( s % 16 + 16 ) % 16;
        c[i].m_bar = ( s / 16 % 8 + 8 ) % 8;
        c[i].m_gap = noteGapCode( s, hasNext ? steps[i + 1] : 0, hasNext );
        c[i].m_idx = noteIndexBucket( static_cast<int>( i ) );
    }
    return c;
}

/**
 * @brief Draws pitches for a sequence of allowed sets; falls back to the lowest allowed symbol of each.
 * @param[in]     model        the corpus Markov model (when @p src has no neural model)
 * @param[in]     role         the corpus role whose statistics are drawn
 * @param[in]     src          the neural model and its conditioning, if any
 * @param[in]     allowed      the allowed symbols per position
 * @param[in]     steps        the onset step of each position inside its pattern (the conditioning of stage B)
 * @param[in]     bars         the pattern's length in bars
 * @param[in]     ctx2         the two symbols before the first position
 * @param[in]     ctx1         the two symbols before the first position
 * @param[in]     temperature  the sampler's temperature
 * @param[in,out] r            the stream the draw consumes
 * @return the intervals drawn
 */
std::vector<int> drawPitches( const PitchModel &model, CorpusRoleIdE role, const DrawSource &src,
                              const AllowedT &allowed, const std::vector<int> &steps, int bars, int ctx2, int ctx1,
                              double temperature, Rng &r )
{
    std::vector<int> syms;
    bool             ok = false;
    if ( src.m_nn != nullptr && steps.size() == allowed.size() )
    {
        const std::vector<NoteCond> cond = noteConds( steps );
        NeuralStepper stepper{ src.m_nn, static_cast<int>( role ), src.m_style, bars, &cond, 0, src.m_mode };
        // Stage B has no order-2 state: it is primed with the previous symbol only, and before the
        // first note that is the start token docs/MODEL_FORMAT.md section 3 fixes at the interval 0.
        ok = sampleMasked( stepper, allowed, sym( ctx2 ), sym( ctx1 ), temperature, Uniform{ &r }, syms );
    }
    else
    {
        ok = sampleConstrained( model, allowed, sym( ctx2 ), sym( ctx1 ), temperature, Uniform{ &r }, syms );
    }
    if ( !ok )
    {
        syms.clear();
        for ( const auto &a : allowed )
        {
            int s = 0;
            while ( s < CorpusAlphabet - 1 && !a[static_cast<size_t>( s )] ) ++s;
            syms.push_back( s );
        }
    }
    std::vector<int> rels;
    for ( int s : syms ) rels.push_back( PitchModel::rel( s ) );
    return rels;
}

/**
 * @brief Redraws single notes of a drawn line until it keeps @p rules.
 *
 * Each repair redraws one note from the same model, with every other note of the line fixed -- the
 * constrained sampler then draws that note from the model's distribution given both its neighbours,
 * which is how the variations of the acid have always been drawn. The note's own set loses exactly
 * what the rule forbids there (the pitch of a run, or the pitch classes a window already has too
 * many or too few of), so the learned model still chooses; it only chooses inside the rule. The
 * rules win where the model disagrees: the acid corpus plays two pitch classes a bar and repeats
 * 59 % of its notes (docs/rounds/2026-09.md, 18.09.2026), and that is exactly what the brake is there for.
 * @param[in]     model        as for drawPitches()
 * @param[in]     role         as for drawPitches()
 * @param[in]     src          as for drawPitches()
 * @param[in]     allowed      as for drawPitches()
 * @param[in]     steps        as for drawPitches()
 * @param[in]     bars         as for drawPitches()
 * @param[in]     fixed        positions no repair may touch (the tonic that opens a cell, colour slots and their
 *                             resolutions, the fifth a lead rests on, the notes a variation keeps)
 * @param[in]     rules        the line's rules (LineRules)
 * @param[in]     ctx2         as for drawPitches()
 * @param[in]     ctx1         as for drawPitches()
 * @param[in]     temperature  as for drawPitches()
 * @param[in,out] r            the stream the repairs consume
 * @param[in,out] rels         the line, intervals to the part root, repaired in place
 */
void enforceLine( const PitchModel &model, CorpusRoleIdE role, const DrawSource &src, const AllowedT &allowed,
                  const std::vector<int> &steps, int bars, std::vector<uint8_t> fixed, const LineRules &rules, int ctx2,
                  int ctx1, double temperature, Rng &r, std::vector<int> &rels )
{
    const size_t n = rels.size();
    if ( n < 2 ) return;
    auto pcOf = []( int rel ) { return ( ( rel % 12 ) + 12 ) % 12; };
    for ( int iter = 0; iter < 96; ++iter )
    {
        int                  pos = -1;
        std::vector<uint8_t> set;
        // Runs: the last free note of a run of maxRun + 1 loses the run's pitch.
        const size_t len = rules.m_loop ? n + static_cast<size_t>( rules.m_maxRun ) : n;
        for ( size_t k = static_cast<size_t>( rules.m_maxRun ); k < len && pos < 0; ++k )
        {
            bool run = true;
            for ( int d = 1; d <= rules.m_maxRun && run; ++d )
                run = rels[k % n] == rels[( k - static_cast<size_t>( d ) ) % n];
            if ( !run ) continue;
            for ( int d = 0; d <= rules.m_maxRun; ++d )
            {
                const size_t c = ( k - static_cast<size_t>( d ) ) % n;
                if ( fixed[c] ) continue;
                set = allowed[c];
                set[static_cast<size_t>( sym( rels[c] ) )] = 0;
                if ( emptySet( set ) ) continue;
                pos = static_cast<int>( c );
                break;
            }
        }
        // Pitch classes per window.
        if ( pos < 0 && rules.m_pcLo > 0 )
        {
            const int windows = std::max( 1, ( steps.empty() ? 0 : steps.back() ) / rules.m_window + 1 );
            for ( int w = 0; w < windows && pos < 0; ++w )
            {
                int                 count[12] = {};
                std::vector<size_t> idx;
                for ( size_t i = 0; i < n; ++i )
                    if ( steps[i] / rules.m_window == w )
                    {
                        idx.push_back( i );
                        ++count[pcOf( rels[i] )];
                    }
                int distinct = 0;
                for ( int c : count ) distinct += c > 0 ? 1 : 0;
                if ( idx.empty() || ( distinct >= rules.m_pcLo && distinct <= rules.m_pcHi ) ) continue;
                const bool tooFew = distinct < rules.m_pcLo;
                // Too few: the commonest class gives a note away to a class the window lacks.
                // Too many: the rarest class's note moves onto a class the window already has.
                std::vector<size_t> order( idx.rbegin(), idx.rend() );
                std::stable_sort( order.begin(), order.end(),
                                  [&]( size_t a, size_t b )
                                  {
                                      return tooFew ? count[pcOf( rels[a] )] > count[pcOf( rels[b] )]
                                                    : count[pcOf( rels[a] )] < count[pcOf( rels[b] )];
                                  } );
                for ( size_t c : order )
                {
                    if ( fixed[c] ) continue;
                    set = allowed[c];
                    for ( size_t s = 0; s < set.size(); ++s )
                    {
                        if ( !set[s] ) continue;
                        const int  pc = pcOf( PitchModel::rel( static_cast<int>( s ) ) );
                        const bool keep = tooFew ? count[pc] == 0 : ( count[pc] > 0 && pc != pcOf( rels[c] ) );
                        if ( !keep ) set[s] = 0;
                    }
                    if ( emptySet( set ) ) continue;
                    pos = static_cast<int>( c );
                    break;
                }
            }
        }
        if ( pos < 0 ) return;
        AllowedT one;
        for ( size_t i = 0; i < n; ++i ) one.push_back( static_cast<int>( i ) == pos ? set : single( rels[i] ) );
        const std::vector<int> redrawn = drawPitches( model, role, src, one, steps, bars, ctx2, ctx1, temperature, r );
        if ( redrawn[static_cast<size_t>( pos )] == rels[static_cast<size_t>( pos )] )
        {
            fixed[static_cast<size_t>( pos )] = 1;
            continue;
        }
        rels = redrawn;
    }
}

/**
 * @brief Whether a line keeps @p rules (the check enforceLine works towards).
 * @param[in] rels   the line's intervals
 * @param[in] steps  its onset steps
 * @param[in] rules  the rules
 * @return true when the line keeps them
 */
bool lineKeeps( const std::vector<int> &rels, const std::vector<int> &steps, const LineRules &rules )
{
    const size_t n = rels.size();
    if ( n >= static_cast<size_t>( rules.m_maxRun ) + 1 )
    {
        const size_t len = rules.m_loop ? n + static_cast<size_t>( rules.m_maxRun ) : n;
        for ( size_t k = static_cast<size_t>( rules.m_maxRun ); k < len; ++k )
        {
            bool run = true;
            for ( int d = 1; d <= rules.m_maxRun && run; ++d )
                run = rels[k % n] == rels[( k - static_cast<size_t>( d ) ) % n];
            if ( run ) return false;
        }
    }
    if ( rules.m_pcLo > 0 && n > 0 )
    {
        const int windows = steps.back() / rules.m_window + 1;
        for ( int w = 0; w < windows; ++w )
        {
            bool seen[12] = {};
            int  distinct = 0, notes = 0;
            for ( size_t i = 0; i < n; ++i )
            {
                if ( steps[i] / rules.m_window != w ) continue;
                ++notes;
                const int pc = ( ( rels[i] % 12 ) + 12 ) % 12;
                if ( !seen[pc] )
                {
                    seen[pc] = true;
                    ++distinct;
                }
            }
            if ( notes > 0 && ( distinct < rules.m_pcLo || distinct > rules.m_pcHi ) ) return false;
        }
    }
    return true;
}

/**
 * @brief The median index of a histogram of @p n bins (12 when it is empty).
 * @param[in] counts  the histogram
 * @param[in] n       its bins
 * @return the median index
 */
int median( const uint32_t *counts, int n )
{
    uint64_t total = 0;
    for ( int i = 0; i < n; ++i ) total += counts[i];
    uint64_t acc = 0;
    for ( int i = 0; i < n; ++i )
    {
        acc += counts[i];
        if ( acc * 2 >= total && total > 0 ) return i;
    }
    return 12;
}

// ---------------------------------------------------------------------------------------------

/**
 * @brief The counter-lead's gate, as a fraction of its written span (20.09.2026, round "dialogue").
 *
 * The rule asks for "trockenes Staccato" against the lead's legato. At 145 BPM a sixteenth is 103 ms,
 * so 0.45 of at most two sixteenths is a note of at most 93 ms -- shorter than the counter's own filter
 * decay (60 ms) plus its release (35 ms) takes to die, which is what makes it read as a whip rather
 * than as a short held note. The lead's gate is 0.92 of its written length (composeMelodyBar) and its
 * longest written note is two sixteenths, so the measured contrast is a factor of two in note length
 * at the same written span -- and far more where the counter's block gave it four or six sixteenths
 * to hold, which is where it used to sustain over the lead's riff.
 */
constexpr double CounterStaccato = 0.45;
}   // namespace mel

MelodyPlan makeMelodyPlan( const ParamStore &p, const StyleProfile &style, uint64_t seed, int key, int scale,
                           bool firstTrack, float colour, uint32_t scaleMask, unsigned bassMask, const SetMotif &motif )
{
    const int    cb = p.base( ModuleE::COMPOSE );
    const double temperature = p.get( cb + compose::MELODY_TEMPERATURE );
    // 22.09.2026, round "Lead": the two knobs over the style's lead vector (Form.h, LeadStyle); 0 = Auto.
    const int   leadDensity = p.getInt( cb + compose::LEAD_DENSITY );
    const int   pitchEntropy = p.getInt( cb + compose::PITCH_ENTROPY );
    const int   counterKnob = p.getInt( cb + compose::COUNTER_MODE );   // 23.09.2026: 0 = Auto (the style's weights)
    const float mv = p.get( cb + compose::MELODY_VARIATION );
    MelodyPlan  m;
    Rng         r;
    r.seed( seed );
    // The style profile scales the knobs' amounts; Full-On, the default, scales everything by one.
    static const int AmountKnob[MelodyParts] = { compose::ACID_AMOUNT, compose::LEAD_AMOUNT, compose::COUNTER_AMOUNT,
                                                 compose::ARP_AMOUNT,  compose::STAB_AMOUNT, compose::PAD_AMOUNT,
                                                 compose::DRONE_AMOUNT };
    float            amounts[MelodyParts];
    for ( int k = 0; k < MelodyParts; ++k )
        amounts[k] = std::clamp( p.get( cb + AmountKnob[k] ) * style.m_partAmount[k], 0.0f, 1.0f );
    // The four older parts draw first and in their old order (acid, lead, arp, pad), so that which of
    // them a track has did not move when the three new voices joined (19.09.2026); then the new ones.
    // The counter-lead answers the lead, so a track without a lead has none.
    for ( int k = 0; k < MelodyParts; ++k ) m.m_amount[k] = amounts[k];
    for ( int k : { AcidI, LeadI, ArpI, PadI } ) m.m_present[k] = r.uniform() < amounts[k];
    // 21.09.2026: the lead is not a coin flip any more. Drawing it per track meant that "Lead
    // Amount 0.5" gave half the tracks a lead and the other half none at all -- measured over four
    // seeds, two of them had no lead in 256 bars, and with it went the counter-lead, which only
    // answers where the lead plays. A track without its lead is the complaint this fixes. The knob
    // now says how much the lead plays, not whether it exists: the draw above is left standing so
    // that the other parts' draws keep their place in the random stream, and Form.cpp's per-section
    // draw uses `amount` where it used a fixed 0.85.
    // 22.09.2026: acid, arp, pad and drone follow the lead (21.09.2026). The draws above still
    // happen, so nothing else this plan decides moves -- but their answer is no longer used. A coin
    // flip per *track* meant a track simply had no acid line at all (0.6 at the knob's default), no
    // arp (0.5), no drone (0.6), and it is what the user reported on 21.09: "Leads gibt es jetzt gar
    // nicht mehr, ebensowenig wie eine Drone oder Acid-Lines". Measured on seed 7, the first track
    // had none of the three. The knob still says how much each plays; it says it per *section* now
    // (Form.cpp, the section draws), so a line comes and goes inside a track instead of being absent
    // from the whole of it -- which is how a psytrance arrangement works anyway.
    for ( int k : { AcidI, LeadI, ArpI, PadI } ) m.m_present[k] = amounts[k] > 0.0f;
    // Every track has at least one melodic part unless all three amounts are zero: the likeliest one.
    if ( !m.m_present[AcidI] && !m.m_present[LeadI] && !m.m_present[ArpI] )
    {
        static const int Line[3] = { AcidI, LeadI, ArpI };
        int              best = 0;
        for ( int k = 1; k < 3; ++k )
        {
            const float it = amounts[Line[k]] * r.uniform(), held = amounts[Line[best]] * r.uniform();
            if ( it > held ) best = k;
        }
        m.m_present[Line[best]] = amounts[Line[best]] > 0.0f;
    }
    for ( int k : { CounterI, StabI, DroneI } ) m.m_present[k] = r.uniform() < amounts[k];
    m.m_present[DroneI] = amounts[DroneI] > 0.0f;   // see above: its share is the sections', not the tracks'
    m.m_present[CounterI] = m.m_present[CounterI] && m.m_present[LeadI];
    // 20.09.2026, round "climax-polish": the guarantee above can be satisfied by the acid alone, and acid
    // is not a "line" for the presence match or for a drop's brightness (ComposerLevels.cpp, matchPresence and
    // probeLoudness's isLine: lead, counter, arp, stab). Measured over 30 tracks: 5 of them had none of
    // those four in their drops -- matchPresence corrects a level, it cannot lift a part that never plays,
    // so those tracks stayed dark no matter the cap. Counter is not a candidate here: it never plays alone
    // (it answers the lead, the line above), so forcing it on would not open a lead-less drop. Lead and
    // arp play in every drop that has them (the instrumentation matrix's `drop || draw`, Form.cpp); the
    // stab only in three quarters of sections there (its own per-section draw) -- so lead and arp are
    // tried first, the same weighted draw as the guarantee above, and the stab only if both their amounts
    // are zero. Scoped to the tracks that actually have nothing: a track that already carries a line does
    // not have its melody touched.
    if ( !m.m_present[LeadI] && !m.m_present[ArpI] && !m.m_present[StabI] )
    {
        static const int Voice[3] = { LeadI, ArpI, StabI };
        int              best = 0;
        for ( int k = 1; k < 3; ++k )
        {
            const float it = amounts[Voice[k]] * r.uniform(), held = amounts[Voice[best]] * r.uniform();
            if ( it > held ) best = k;
        }
        m.m_present[Voice[best]] = amounts[Voice[best]] > 0.0f;
    }
    m.m_key = ( ( key % 12 ) + 12 ) % 12;
    m.m_tonal =
        style.m_id == StyleIdE::GOA || style.m_id == StyleIdE::FULL_ON || style.m_id == StyleIdE::PROGRESSIVE;
    makeBreath( m, seed );
    m.m_root[AcidI] = AcidLowest + ( ( key - 2 ) % 12 + 12 ) % 12;   // D3 .. C#4
    // 20.09.2026, round "dialogue": the lead's tonic moved down into the rule's window. With the root at
    // E4 .. D#5 and the window narrowed to C4 .. G4, the highest keys would have had a window of four
    // semitones and the lowest one of eight; from C4 .. B4 every key keeps the full fifth, and every
    // interval to the root still fits the corpus alphabet (CorpusRelMin .. CorpusRelMax).
    // 23.09.2026, round "Counter": the window stands the style's registerShift above C4, with a semitone of
    // jitter per track (the literature's 250 Hz .. 2 kHz, weight at 500 Hz .. 1 kHz; the user: "teils zu tief").
    m.m_leadWindowLo = LeadLowest + std::clamp( style.m_lead.m_registerShift + ( r.below( 3 ) - 1 ), 0, 12 );
    m.m_root[LeadI] = m.m_leadWindowLo + ( ( key - m.m_leadWindowLo ) % 12 + 12 ) % 12;   // the window's octave
    m.m_root[CounterI] = m.m_root[LeadI] + 12;                         // C5 .. B5: the lead's register an octave up
    m.m_root[ArpI] = 57 + ( ( key - 9 ) % 12 + 12 ) % 12;              // A3 .. G#4
    m.m_root[StabI] = m.m_root[ArpI];                                  // unused: the stab's chord carries its own root
    m.m_root[PadI] = PadLowest;                                        // unused: the voicings carry their own
    m.m_root[DroneI] = DroneLowest + ( ( key - 2 ) % 12 + 12 ) % 12;   // D2 .. C#3: the drone's low root
    makeChords( m, scale, seed, temperature, style );
    // The predictive model of the melodic lines (Phase 8). Loaded once, on whichever thread composes
    // first -- never the audio thread -- and null whenever the knob says Markov or no weight file is
    // there, in which case every draw below is exactly the Phase 5 draw.
    DrawSource src;
    if ( p.getInt( cb + compose::MELODY_MODEL ) == 1 )
    {
        std::string note;
        src.m_nn = sharedMelodyModel( &note );
        if ( src.m_nn == nullptr )
        {
            static bool told = false;
            if ( !told )
            {
                told = true;
                std::printf( "%s\n", note.c_str() );
            }
        }
    }
    // The style slot stays 0, "unknown": the MIDI packs carry no label that maps onto the five
    // style profiles, so every training line was labelled 0 and the inference side must match
    // (docs/MODEL_FORMAT.md section 3, the warning). The slot exists for a labelled corpus later.
    src.m_style = 0;
    m.m_scale = std::clamp( scale, 0, NumScales - 1 );
    makeAcid( m, key, scale, seed, temperature, colour, src );
    makeLead( m, key, scale, seed, temperature, colour, src, style.m_lead, leadDensity, pitchEntropy, bassMask, motif );
    makeArp( m, key, scale, seed, temperature, colour, src );
    for ( int c = 0; c < 4; ++c )
        m.m_padVoicing[c] =
            voiceChord( scale, key, m.m_chordDegree[c], m.m_chordType[c], c > 0 ? &m.m_padVoicing[c - 1] : nullptr );
    for ( int c = 0; c < 4; ++c )
        m.m_breakVoicing[c] =
            voiceChord( scale, key, m.m_breakDegree[c], m.m_breakType[c], c > 0 ? &m.m_breakVoicing[c - 1] : nullptr );
    if ( m.m_secondHalf )
        for ( int c = 0; c < 4; ++c )
            m.m_padVoicing2[c] = voiceChord( scale, key, m.m_chordDegree2[c], m.m_chordType2[c],
                                             c > 0 ? &m.m_padVoicing2[c - 1] : nullptr );
    // The three new voices (19.09.2026), each from a salt of its own, after everything older: nothing
    // any older maker drew moves because of them.
    // The counter's mode (23.09.2026): the knob, else the style's weights, from the counter's own stream.
    {
        Rng cm;
        cm.seed( mixSeed( seed ^ SaltCounter, 77u ) );
        double modeWeight[NumCounterModes];   // times the listener's preferences (Preferences.h)
        for ( int a = 0; a < NumCounterModes; ++a )
            modeWeight[a] =
                style.m_lead.m_counterMode[a] * preferenceFactor( "counter.mode", CounterModeFeatureNames[a] );
        m.m_counterMode = counterKnob > 0 ? counterKnob - 1 : drawIndex( cm, modeWeight, NumCounterModes );
    }
    makeCounter( m, key, scale, seed );
    // The second theme (01.01.2027): the lead's and the counter's makers once more, from a seed of their own and without
    // the set's motif, which belongs to the main theme.
    const auto secondTheme = [&]( const MelodyPlan &from, int sc, std::vector<MelodyNote> *lead,
                                  std::vector<MelodyNote> *counter )
    {
        const uint64_t own = mixSeed( seed ^ SaltLead, 0x5448454D4532ull );   // "THEME2"
        MelodyPlan     b = from;
        makeLead( b, key, sc, own, temperature, colour, src, style.m_lead, leadDensity, pitchEntropy, bassMask,
                  SetMotif() );
        makeCounter( b, key, sc, own );
        for ( int i = 0; i < 2; ++i )
        {
            lead[i] = b.m_lead[i];
            counter[i] = b.m_counter[i];
        }
    };
    secondTheme( m, scale, m.m_lead2, m.m_counter2 );
    makeStab( m, seed );
    makeDrone( m, seed );
    // Modal interchange (Form.h): the material of every mode a section of the form borrows. The
    // makers are run again with the *same* seed and another mode, so the rhythm, the accents and the
    // slides come out identical and only the pitches are recoloured -- interchange rather than a
    // second riff. The scratch plan carries the chords, the roots and the part switches, which are
    // the track's and do not belong to a mode. Nothing here can move the base mode's material: the
    // makers above have already run, and each of these calls starts its own Rng.
    for ( int sc = 0; sc < NumScales; ++sc )
    {
        if ( sc == m.m_scale || ( scaleMask & ( 1u << sc ) ) == 0 ) continue;
        MelodyPlan tmp = m;
        makeAcid( tmp, key, sc, seed, temperature, colour, src );
        makeLead( tmp, key, sc, seed, temperature, colour, src, style.m_lead, leadDensity, pitchEntropy, bassMask,
                  motif );
        makeArp( tmp, key, sc, seed, temperature, colour, src );
        makeCounter( tmp, key, sc, seed );
        secondTheme( tmp, sc, m.m_mode[sc].m_lead2, m.m_mode[sc].m_counter2 );
        for ( int c = 0; c < 4; ++c )
            tmp.m_padVoicing[c] = voiceChord( sc, key, tmp.m_chordDegree[c],
                                              chordTypeIn( sc, tmp.m_chordDegree[c], tmp.m_chordType[c] ),
                                              c > 0 ? &tmp.m_padVoicing[c - 1] : nullptr );
        for ( int c = 0; c < 4; ++c )
            tmp.m_breakVoicing[c] = voiceChord( sc, key, tmp.m_breakDegree[c],
                                                chordTypeIn( sc, tmp.m_breakDegree[c], tmp.m_breakType[c] ),
                                                c > 0 ? &tmp.m_breakVoicing[c - 1] : nullptr );
        if ( m.m_secondHalf )
            for ( int c = 0; c < 4; ++c )
                tmp.m_padVoicing2[c] = voiceChord( sc, key, tmp.m_chordDegree2[c],
                                                   chordTypeIn( sc, tmp.m_chordDegree2[c], tmp.m_chordType2[c] ),
                                                   c > 0 ? &tmp.m_padVoicing2[c - 1] : nullptr );
        ModeMaterial &mm = m.m_mode[sc];
        for ( int i = 0; i < AcidCells; ++i ) mm.m_acid[i] = tmp.m_acid[i];
        for ( int i = 0; i < 2; ++i ) mm.m_lead[i] = tmp.m_lead[i];
        for ( int i = 0; i < 2; ++i ) mm.m_counter[i] = tmp.m_counter[i];
        for ( int i = 0; i < ArpCells; ++i ) mm.m_arp[i] = tmp.m_arp[i];
        for ( int c = 0; c < 4; ++c ) mm.m_padVoicing[c] = tmp.m_padVoicing[c];
        for ( int c = 0; c < 4; ++c ) mm.m_breakVoicing[c] = tmp.m_breakVoicing[c];
        for ( int c = 0; c < 4; ++c ) mm.m_padVoicing2[c] = tmp.m_padVoicing2[c];
        mm.m_built = true;
    }
    makeRangesAndPad( m, seed );

    Rng s;
    s.seed( seed ^ SaltSound );
    if ( !firstTrack )
    {
        // The older parts' draws first and in their old order, then the new voices' (19.09.2026).
        for ( int k : { AcidI, LeadI, ArpI, PadI } ) m.m_recipe[k] = ( 2.0f * s.uniform() - 1.0f ) * mv;
        const float chance = std::clamp( p.get( cb + compose::SQUELCH_CHANCE ) * style.m_squelchChance, 0.0f, 1.0f );
        m.m_acidSquelch = s.uniform() < chance ? 1 : 0;
        const float o = s.uniform();
        m.m_leadOsc = o < 0.65f ? static_cast<int>( PolyOscE::SUPERSAW )
                                : ( o < 0.85f ? static_cast<int>( PolyOscE::FM ) : static_cast<int>( PolyOscE::VA ) );
        static const int Left[3] = { 2, 1, 4 }, Right[3] = { 3, 2, 1 };
        for ( int k : { AcidI, LeadI, ArpI } )
        {
            m.m_delay[k][0] = Left[s.below( 3 )];
            m.m_delay[k][1] = Right[s.below( 3 )];
        }
        for ( int k : { CounterI, StabI, DroneI } ) m.m_recipe[k] = ( 2.0f * s.uniform() - 1.0f ) * mv;
    }
    return m;
}

BarPlan allPartsBar( const MelodyPlan &m )
{
    BarPlan bp;
    bp.m_parts = 0;
    for ( int k = 0; k < MelodyParts; ++k )
        if ( m.m_present[k] )
            bp.m_parts = static_cast<uint8_t>( bp.m_parts | partBit( static_cast<MelodyPartE>( k ) ) );
    bp.m_partsNext = bp.m_parts;
    bp.m_type = SectionTypeE::DROP;
    bp.m_energy = 1.0f;
    return bp;
}

/**
 * @brief The material a bar plays: the section's borrowed mode where it has one, else the track's.
 *
 * A section's mode is a property of the melodic layer alone (Form.h). A bar plan that names no mode
 * (-1: the transition's pad bar, the level-match probe of a single part) or names a mode the track
 * never built falls back to the track's own material, which is what every caller before 16.09.2026
 * got.
 * @param[in] m      the melody's plan
 * @param[in] scale  the bar's mode, -1 for the track's
 * @return the material
 */
static const ModeMaterial *materialOf( const MelodyPlan &m, int scale )
{
    if ( scale < 0 || scale >= NumScales || scale == m.m_scale ) return nullptr;
    return m.m_mode[scale].m_built ? &m.m_mode[scale] : nullptr;
}

namespace mel
{

/**
 * @brief The pitch span each line voice occupies at each sixteenth of a bar (the register guard).
 *
 * A voice's entry at step s is the lowest and the highest of its notes that sound during s, or empty.
 * A lead note sounds from its onset for as many sixteenths as it is long; a counter note likewise; a
 * stab chord and an arp note sound on their onset sixteenth (their gates are shorter than a sixteenth
 * plus a release of a few tens of milliseconds).
 */
struct RegisterMap
{
    int m_lo[StepsPerBar];   ///< per sixteenth: the lowest note sounding
    int m_hi[StepsPerBar];   ///< per sixteenth: the highest note sounding
    RegisterMap()
    {
        for ( int s = 0; s < StepsPerBar; ++s )
        {
            m_lo[s] = 1000;
            m_hi[s] = -1000;
        }
    }
    /**
     * @brief Marks @p pitch as sounding from @p first for @p span sixteenths (clipped to the bar).
     * @param[in] first  the first sixteenth
     * @param[in] span   the sixteenths
     * @param[in] pitch  the MIDI note
     */
    void add( int first, int span, int pitch )
    {
        for ( int s = std::max( 0, first ); s < std::min( StepsPerBar, first + std::max( 1, span ) ); ++s )
        {
            m_lo[s] = std::min( m_lo[s], pitch );
            m_hi[s] = std::max( m_hi[s], pitch );
        }
    }
    /**
     * @brief Whether the span [a, b] at step @p s keeps RegisterGap semitones from everything marked.
     * @param[in] s  the sixteenth
     * @param[in] a  the span's lowest note
     * @param[in] b  its highest
     * @return true when the span keeps its distance
     */
    bool clear( int s, int a, int b ) const
    {
        if ( s < 0 || s >= StepsPerBar || m_lo[s] > m_hi[s] ) return true;
        return a - m_hi[s] >= RegisterGap || m_lo[s] - b >= RegisterGap;
    }
};

/**
 * @brief The octave a line voice takes in a bar where others already sound: the shift among
 *        @p shifts (tried in order, so the first is preferred on a tie) that leaves the fewest of its
 *        events colliding, within [lo, hi].
 * @param[in] events  (step, lowest pitch, highest pitch) of each event before any shift
 * @param[in] taken   the pitches the other voices already hold, per step
 * @param[in] shifts  the octave shifts to try, in semitones
 * @param[in] lo      the lowest and highest pitch the shifted events may reach
 * @param[in] hi      the lowest and highest pitch the shifted events may reach
 * @return the shift in semitones
 */
int bestShift( const std::vector<std::array<int, 3>> &events, const RegisterMap &taken,
               std::initializer_list<int> shifts, int lo, int hi )
{
    int  best = 0, bestBad = 1 << 20;
    bool any = false;
    for ( int sh : shifts )
    {
        int  bad = 0;
        bool fits = true;
        for ( const auto &e : events )
        {
            if ( e[1] + sh < lo || e[2] + sh > hi )
            {
                fits = false;
                break;
            }
            if ( !taken.clear( e[0], e[1] + sh, e[2] + sh ) ) ++bad;
        }
        if ( !fits ) continue;
        if ( !any || bad < bestBad )
        {
            best = sh;
            bestBad = bad;
            any = true;
        }
    }
    return best;
}

}   // namespace mel

const std::vector<int> *padVoicingAt( const MelodyPlan &m, const BarPlan &bp, int barInTrack )
{
    if ( !m.m_present[mpIndex( MelodyPartE::PAD )] || ( bp.m_parts & partBit( MelodyPartE::PAD ) ) == 0 )
        return nullptr;
    // The voicing composeMelodyBar plays in this bar: the section's mode has its own material.
    const ModeMaterial     *mat = materialOf( m, bp.m_scale );
    const PadChord          chord = padChordAt( m, bp, barInTrack );
    const std::vector<int> *set = chord.m_inBreak     ? ( mat != nullptr ? mat->m_breakVoicing : m.m_breakVoicing )
                                  : chord.m_secondSet ? ( mat != nullptr ? mat->m_padVoicing2 : m.m_padVoicing2 )
                                                      : ( mat != nullptr ? mat->m_padVoicing : m.m_padVoicing );
    return &set[std::clamp( chord.m_slot, 0, 3 )];
}

bool padRubsDroneFifth( const MelodyPlan &m, const BarPlan &bp, int barInTrack )
{
    const std::vector<int> *voicing = padVoicingAt( m, bp, barInTrack );
    if ( voicing == nullptr ) return false;
    for ( const int pitch : *voicing )
    {
        const int over = ( ( pitch - m.m_key ) % 12 + 12 ) % 12;
        if ( over == 8 || over == 3 ) return true;
    }
    return false;
}

void composeMelodyBar( const ParamStore &p, const MelodyPlan &m, int bar, int barInTrack, int scale, const BarPlan &bp,
                       std::vector<NoteEvent> &out, const MelodyContext &ctx )
{
    (void)scale;
    const ModeMaterial            *mat = materialOf( m, bp.m_scale );
    const std::vector<MelodyNote> *acid = mat != nullptr ? mat->m_acid : m.m_acid;
    const std::vector<MelodyNote> *lead = bp.m_secondTheme ? ( mat != nullptr ? mat->m_lead2 : m.m_lead2 )
                                                           : ( mat != nullptr ? mat->m_lead : m.m_lead );
    const std::vector<MelodyNote> *counter = bp.m_secondTheme ? ( mat != nullptr ? mat->m_counter2 : m.m_counter2 )
                                                              : ( mat != nullptr ? mat->m_counter : m.m_counter );
    const std::vector<MelodyNote> *arp = mat != nullptr ? mat->m_arp : m.m_arp;
    const std::vector<int>        *voicing = mat != nullptr ? mat->m_padVoicing : m.m_padVoicing;
    const std::vector<int>        *breakVoicing = mat != nullptr ? mat->m_breakVoicing : m.m_breakVoicing;
    const std::vector<int>        *voicing2 =
        mat != nullptr ? mat->m_padVoicing2 : m.m_padVoicing2;   // the second half's (23.09.2026)
    const int     set = std::clamp( ctx.m_material, 0, MaterialSets - 1 );
    const int     cb = p.base( ModuleE::COMPOSE );
    const float   swing = p.get( cb + compose::SWING );
    const double  barBeat = static_cast<double>( bar ) * BeatsPerBar;
    const uint8_t parts = bp.m_parts;
    auto          has = [&]( MelodyPartE part ) { return ( parts & partBit( part ) ) != 0; };
    // The cut of Grosz et al.: for its first beats a breakdown holds nothing but the reverb tail.
    const double cut = static_cast<double>( bp.m_cutBeats );
    auto         beatOf = [&]( int stepInBar )
    {
        double b = barBeat + stepInBar * 0.25;
        if ( stepInBar % 2 == 1 ) b += swing * 0.25;
        return b;
    };
    auto emit = [&]( PartE part, const MelodyNote &n, int stepInBar, int pitch, double lengthBeats )
    {
        const double beat = beatOf( stepInBar );
        if ( beat < barBeat + cut ) return;
        NoteEvent e;
        e.m_beat = beat;
        e.m_length = static_cast<float>( lengthBeats );
        e.m_part = part;
        e.m_pitch = static_cast<uint8_t>( std::clamp( pitch, 0, 127 ) );
        e.m_velocity = n.m_velocity;
        e.m_flags = n.m_flags;
        out.push_back( e );
    };

    // Notes that give way (23.12.2026). The lead and the acid are each written against the key, not against what the pad
    // holds or the other line plays; half of what still ground in the harmony check was that. A note a semitone, a major
    // seventh or a minor ninth from a tone sounding there moves to the nearest tone of the mode that is none from any of
    // them. The minor second over the tonic drone stays: it is the style's colour, a sixteenth at a time. An anchor, a lead
    // note on beat 1 or 3, moves to a tone of the tonic chord or not at all.
    const BarHarmony harmony = harmonyAt( m, bp, barInTrack );
    // The pad's third over a running bass: Dark Forest and Hi-Tech leave it to the lines (see the pad below).
    const bool openPad = !m.m_tonal && bp.m_bassBeats != 0 && !bp.m_floorSilent;
    auto       leftOut = [&]( const std::vector<int> &v, int pitch )
    {
        const int iv = ( ( pitch - v.front() ) % 12 + 12 ) % 12;
        return openPad && v.size() > 2 && ( iv == 3 || iv == 4 );
    };
    std::vector<int> padHeld;
    if ( const std::vector<int> *v = padVoicingAt( m, bp, barInTrack ) )
        for ( const int pitch : liftLowSeconds( *v, ctx.m_low ) )
            if ( !leftOut( *v, pitch ) ) padHeld.push_back( pitch );
    auto grates = []( const std::vector<int> &held, int pitch )
    {
        for ( const int h : held )
        {
            // (23 and 25: the same rubs an octave wider, since the pads went down an octave, 26.12.2026.)
            const int d = std::abs( h - pitch );
            if ( d == 1 || d == 11 || d == 13 || d == 23 || d == 25 ) return true;
        }
        return false;
    };
    auto giveWay = [&]( const std::vector<int> &held, int pitch, int lo, int hi )
    {
        if ( !grates( held, pitch ) ) return pitch;
        // A tone of the bar's chord first, then any of its mode.
        for ( const bool chord : { true, false } )
            for ( const int d : { -1, 1, -2, 2, -3, 3 } )
            {
                const int cand = pitch + d, pc = cand - m.m_key;
                if ( cand < lo || cand > hi || grates( held, cand ) ) continue;
                if ( chord ? harmony.has( pc ) : inScale( harmony.m_scale, pc ) ) return cand;
            }
        return pitch;
    };
    // The plan's note as fitLine wants it.
    auto written = []( const MelodyNote &n, int step, int pitch )
    {
        FitNote f;
        f.m_step = step;
        f.m_len = std::max<int>( 1, n.m_len );
        f.m_written = f.m_pitch = pitch;
        f.m_note = &n;
        return f;
    };
    const size_t acidFrom = out.size();
    if ( has( MelodyPartE::ACID ) )
    {
        // A A A' A'' over four cell lengths (rule 4): four bars for a one-bar cell, eight for two.
        const int steps = m.m_acidSteps;
        const int cellBars = steps / 16;
        const int inPhrase = barInTrack % ( 4 * cellBars );
        const int offset = ( inPhrase % cellBars ) * 16;
        // The loop goes with the chord (29.12.2026), as the bass does: every note as many degrees up or down, the root
        // never under D3. Before, it stood on the tonic under every chord of the pad.
        const int  rootOffset = ( ( m.m_root[AcidI] - m.m_key ) % 12 + 12 ) % 12;
        const bool down = harmony.m_root > 6 && m.m_root[AcidI] + harmony.m_root - 12 >= AcidLowest;
        const int  degrees = harmony.m_degree - ( down ? 7 : 0 );
        const bool ends = ( bp.m_partsNext & partBit( MelodyPartE::ACID ) ) == 0;
        auto moved = [&]( const MelodyNote &n )
        {
            int pitch = m.m_root[AcidI] + transposeRel( harmony.m_scale, rootOffset, n.m_rel, degrees );
            while ( pitch < AcidLowest ) pitch += 12;
            while ( pitch > AcidJumpHighest ) pitch -= 12;
            return pitch;
        };
        std::vector<FitNote> line;
        for ( const MelodyNote &n : acid[acidCell( set, variantOfBar( inPhrase, cellBars ) )] )
            if ( n.m_step >= offset && n.m_step < offset + 16 )
                line.push_back( written( n, n.m_step - offset, moved( n ) ) );
        const int next = ( inPhrase + 1 ) % ( 4 * cellBars ), nextStep = ( next % cellBars ) * 16;
        int       after = -1;
        for ( const MelodyNote &n : acid[acidCell( set, variantOfBar( next, cellBars ) )] )
            if ( n.m_step == nextStep ) after = moved( n );
        // Its last bar comes to rest on the chord instead of breaking off (29.12.2026).
        if ( ends ) landLine( line, 12, 4, 16 );
        fitLine( line, harmony, m.m_key, AcidLowest, AcidJumpHighest, FitE::RUN, after );
        for ( const FitNote &f : line )
        {
            MelodyNote note = *f.m_note;
            // A slide that reaches into the next bar needs a note there to slide into; where the acid
            // stops at the end of a section it is a plain note instead.
            if ( ( note.m_flags & NOTE_SLIDE ) != 0 && ( f.m_rest || f.m_step + note.m_len >= 16 ) && ends )
                note.m_flags = static_cast<uint8_t>( note.m_flags & ~NOTE_SLIDE );
            // A slide overlaps the next note by a little; other steps are short, as a 303's gate.
            const double len = f.m_rest                          ? f.m_len * 0.25 * 0.9
                               : ( note.m_flags & NOTE_SLIDE ) ? note.m_len * 0.25 + 0.03
                                                               : std::min<int>( note.m_len, 2 ) * 0.25 * 0.55;
            emit( PartE::ACID, note, f.m_step, f.m_pitch, len );
        }
    }

    // The line voices -- lead, counter-lead, stab, arp -- in that order of priority, under the register
    // guard (19.09.2026, round "voices"): at every sixteenth their sounding notes lie in disjoint spans
    // at least RegisterGap semitones apart ("two voices never double the same register at the same
    // time"). The lead is placed as written; each voice after it takes, for the whole bar, the octave
    // that collides least with what is already placed, and gives up the few events that still collide.
    const size_t                    acidTo = out.size();
    std::vector<std::array<int, 3>> leadHeld;   // the lead's notes in this bar: first sixteenth, sixteenths, pitch
    RegisterMap                     taken;
    const int                       window = ( barInTrack / 8 ) % 2;
    const int                       stepBase = ( barInTrack % 8 ) * 16;
    if ( has( MelodyPartE::LEAD ) )
    {
        // The form's octave for the lead only where the whole phrase stays inside B3..A5 (rule 17).
        int shift = 12 * bp.m_leadOctave;
        for ( const MelodyNote &n : lead[window] )
        {
            const int pitch = m.m_root[LeadI] + n.m_rel + shift;
            if ( pitch < m.m_leadWindowLo || pitch > leadWindowHi( m ) )
            {
                shift = 0;
                break;
            }
        }
        std::vector<FitNote> line;
        for ( const MelodyNote &n : lead[window] )
            if ( n.m_step >= stepBase && n.m_step < stepBase + 16 )
                line.push_back( written( n, n.m_step - stepBase, m.m_root[LeadI] + n.m_rel + shift ) );
        // It breathes (29.12.2026): at the end of every second, fourth or eighth bar the line comes to rest on a held
        // tone of the chord and leaves at least half a beat free; the phrase's last bar rests longer, on root or fifth.
        const int  rest = breathStep( m, barInTrack );
        const bool phraseEnd = barInTrack % 8 == 7, ends = ( bp.m_partsNext & partBit( MelodyPartE::LEAD ) ) == 0;
        if ( rest >= 0 || ends )
            landLine( line, phraseEnd || ends ? m.m_breathEnd : rest, phraseEnd || ends ? 4 : 3,
                      phraseEnd || ends ? 12 : 14 );
        // The phrase is an arc (29.12.2026): in its third bar the lowest note reaches for the foot of the lead's window, in
        // its fifth, where the B motif starts, the highest for the top, and from there it comes down to its rest.
        const auto lower = []( const FitNote &a, const FitNote &b ) { return a.m_written < b.m_written; };
        if ( barInTrack % 8 == LeadFootBar && !line.empty() )
        {
            FitNote &foot = *std::min_element( line.begin(), line.end(), lower );
            foot.m_written = std::min( foot.m_written, m.m_leadWindowLo );
        }
        if ( barInTrack % 8 == LeadPeakBar && !line.empty() )
        {
            FitNote &top = *std::max_element( line.begin(), line.end(), lower );
            top.m_written = std::max( top.m_written, leadWindowHi( m ) );
        }
        if ( phraseEnd && !line.empty() )
            line.back().m_written = std::min( line.back().m_written, m.m_leadWindowLo + 2 );
        int after = -1;
        for ( const MelodyNote &n : lead[( ( barInTrack + 1 ) / 8 ) % 2] )
            if ( n.m_step == ( ( barInTrack + 1 ) % 8 ) * 16 ) after = m.m_root[LeadI] + n.m_rel + shift;
        fitLine( line, harmony, m.m_key, m.m_leadWindowLo, leadWindowHi( m ), FitE::LINE, after );
        for ( const FitNote &f : line )
        {
            // The jump (makeLead): this sixteenth an octave up, not over B5 and not onto something it grinds on; the
            // octave above is the counter-lead's in the bars it plays in.
            int pitch = f.m_pitch;
            if ( f.m_step == m.m_leadJumpStep && f.m_len <= 2 && !f.m_rest && pitch + 12 <= CounterHighest &&
                 !has( MelodyPartE::COUNTER ) && !grates( padHeld, pitch + 12 ) )
                pitch += 12;
            taken.add( f.m_step, f.m_len, pitch );
            leadHeld.push_back( { f.m_step, f.m_len, pitch } );
            // NOTE_SHORT (22.09.2026): the lead's staccato gate, half the written length.
            emit( PartE::LEAD, *f.m_note, f.m_step, pitch,
                  f.m_len * 0.25 * 0.92 * ( ( f.m_note->m_flags & NOTE_SHORT ) && !f.m_rest ? 0.5 : 1.0 ) );
        }
    }
    // The pickup (29.12.2026): two or three sixteenths that climb, or fall, into the first note of the lead's next phrase,
    // where the lead goes on or, inside a drop, comes back in the next bar.
    if ( m.m_pickup > 0 && barInTrack % 8 == 7 &&
         ( bp.m_leadPickup || ( has( MelodyPartE::LEAD ) && ( bp.m_partsNext & partBit( MelodyPartE::LEAD ) ) != 0 ) ) )
    {
        const std::vector<MelodyNote> &next = lead[1 - window];
        const int                      target = next.empty() ? 0 : m.m_root[LeadI] + next.front().m_rel;
        const int                      rootOffset = ( ( m.m_root[LeadI] - m.m_key ) % 12 + 12 ) % 12;
        const int                      rel = target - m.m_root[LeadI];
        const bool rises =
            m.m_root[LeadI] + transposeRel( harmony.m_scale, rootOffset, rel, -m.m_pickup ) >= m.m_leadWindowLo;
        for ( int k = m.m_pickup; k >= 1 && !next.empty(); --k )
        {
            const int pitch =
                m.m_root[LeadI] + transposeRel( harmony.m_scale, rootOffset, rel, rises ? -k : k );
            if ( pitch < m.m_leadWindowLo || pitch > leadWindowHi( m ) ) continue;
            MelodyNote note;
            note.m_velocity = static_cast<uint8_t>( 100 - 8 * k );
            taken.add( 16 - k, 1, pitch );
            leadHeld.push_back( { 16 - k, 1, pitch } );
            emit( PartE::LEAD, note, 16 - k, pitch, 0.25 * 0.92 );
        }
    }
    // The acid gives way to both: to the lead's held notes sounding with it, and to the pad. (Not to the lead's passing
    // sixteenths, 24.12.2026: they bent a note in every other half bar, and the loop was no loop any more.)
    for ( size_t i = acidFrom; i < acidTo; ++i )
    {
        NoteEvent       &e = out[i];
        const int        first = static_cast<int>( ( e.m_beat - barBeat ) * 4.0 + 1e-6 );
        const int        last = first + std::max( 1, static_cast<int>( std::ceil( e.m_length * 4.0 - 0.2 ) ) );
        std::vector<int> held = padHeld;
        for ( const std::array<int, 3> &n : leadHeld )
            if ( n[1] >= 2 && n[0] < last && n[0] + n[1] > first ) held.push_back( n[2] );
        e.m_pitch = static_cast<uint8_t>( giveWay( held, e.m_pitch, AcidLowest, AcidJumpHighest ) );
    }
    if ( has( MelodyPartE::COUNTER ) )
    {
        // The answer to the lead (makeCounter), in the lead's register an octave up; the guard may take
        // it one more octave up, or down one, and drops a note that still sits on a lead note.
        std::vector<std::array<int, 3>> ev;
        std::vector<FitNote>            notes;
        const std::vector<MelodyNote>  &phrase = counter[window];
        const bool answers = m.m_counterMode == static_cast<int>( CounterModeE::ANSWER );
        for ( size_t i = 0; i < phrase.size(); ++i )
        {
            // Only the notes that start in this bar: a counter note is cut at the bar line (below), so
            // nothing of it reaches into the next bar, whose guard could not see it.
            const MelodyNote &n = phrase[i];
            if ( n.m_step < stepBase || n.m_step >= stepBase + 16 ) continue;
            notes.push_back( written( n, n.m_step - stepBase, m.m_root[CounterI] + n.m_rel ) );
            FitNote &f = notes.back();
            f.m_len = std::min( f.m_len, 16 - f.m_step );
            // An answer's last note, on root or fifth of the chord as makeCounter wrote it on the tonic's, is held.
            f.m_rest = answers && ( i + 1 == phrase.size() || phrase[i + 1].m_step - n.m_step > 4 );
        }
        fitLine( notes, harmony, m.m_key, counterWindowLo( m ), counterWindowHi( m ), FitE::LINE );
        for ( const FitNote &f : notes )
            for ( int s = f.m_step; s < f.m_step + f.m_len; ++s ) ev.push_back( { s, f.m_pitch, f.m_pitch } );
        const int shift = bestShift( ev, taken, { 0, 12, -12 }, counterWindowLo( m ), counterWindowHi( m ) );
        for ( const FitNote &f : notes )
        {
            const int first = f.m_step, span = f.m_len;
            // The bar's octave first; a single note that still collides tries the octave above and the
            // one below before it gives way, so that an answer keeps its resting note where it can.
            int pitch = -1;
            for ( int extra : { 0, 12, -12 } )
            {
                const int cand = f.m_pitch + shift + extra;
                if ( cand < counterWindowLo( m ) || cand > counterWindowHi( m ) ) continue;
                bool ok = true;
                for ( int s = first; s < first + span; ++s ) ok = ok && taken.clear( s, cand, cand );
                if ( ok )
                {
                    pitch = cand;
                    break;
                }
            }
            if ( pitch < 0 ) continue;
            taken.add( first, span, pitch );
            // The gate by mode (23.09.2026; Form.h, CounterMode). The written note keeps its place in the
            // register guard for its whole span -- the guard is about what *may* sound there. Hocket whips
            // (CounterStaccato of a sixteenth, at most two sixteenths' worth: the staccato of 20.09.2026);
            // an answer sounds for an eighth at most, at 0.6 of its span, and holds its last note up to a beat
            // (29.12.2026: every phrase of it broke off); an echo and a timbral note for what they were written.
            const CounterModeE cmode =
                static_cast<CounterModeE>( std::clamp( m.m_counterMode, 0, NumCounterModes - 1 ) );
            const double gate = cmode == CounterModeE::HOCKET   ? std::min( span, 2 ) * 0.25 * CounterStaccato
                                : f.m_rest                      ? std::min( span, 4 ) * 0.25 * 0.9
                                : cmode == CounterModeE::ANSWER ? std::min( span, 2 ) * 0.25 * 0.6
                                : cmode == CounterModeE::ECHO   ? span * 0.25 * 0.8
                                                                : span * 0.25 * 0.95;
            emit( PartE::COUNTER, *f.m_note, first, pitch, gate );
        }
    }
    if ( has( MelodyPartE::STAB ) && ( ( m.m_stabBars >> ( barInTrack % 4 ) ) & 1u ) != 0 )
    {
        // Short chord hits on the off-sixteenths of the track's figure (makeStab), over the bar's chord.
        const std::vector<int>          chord = stabChord( harmony, m.m_key, m.m_stabTones );
        const uint16_t                  mask = m.m_stabMask[barInTrack % 2];
        std::vector<std::array<int, 3>> ev;
        // A hit sounds for an eighth (two sixteenths), cut at the bar line so the next bar starts clear.
        for ( int s = 0; s < StepsPerBar; ++s )
        {
            if ( ( ( mask >> s ) & 1u ) == 0 || chord.empty() ) continue;
            ev.push_back( { s, chord.front(), chord.back() } );
            if ( s + 1 < StepsPerBar ) ev.push_back( { s + 1, chord.front(), chord.back() } );
        }
        // The bar's octave first: the chord's own (G3 up), an octave under it where the lead sits above
        // (down to D3, the depth rule's floor), or one or two over it where the lead sits below. A hit
        // that still meets a lead or counter note tries the other octaves on its own before it gives way
        // -- the whole chord or nothing.
        const int  shift = bestShift( ev, taken, { 0, -12, 12, 24 }, StabLowest, StabHighest );
        MelodyNote hit;
        hit.m_velocity = 108;
        for ( int s = 0; s < StepsPerBar; ++s )
        {
            if ( ( ( mask >> s ) & 1u ) == 0 || chord.empty() ) continue;
            const int span = s + 1 < StepsPerBar ? 2 : 1;
            int       at = -1000;
            for ( int extra : { 0, -12, 12, 24, -24 } )
            {
                const int lo = chord.front() + shift + extra, hi = chord.back() + shift + extra;
                if ( lo < StabLowest || hi > StabHighest ) continue;
                if ( !taken.clear( s, lo, hi ) || ( span == 2 && !taken.clear( s + 1, lo, hi ) ) ) continue;
                at = shift + extra;
                break;
            }
            if ( at == -1000 ) continue;
            for ( int pitch : chord )
            {
                taken.add( s, span, pitch + at );
                emit( PartE::STAB, hit, s, pitch + at, 0.25 * span );
            }
        }
    }
    if ( has( MelodyPartE::ARP ) )
    {
        // The bar's own chord (29.12.2026): the cell written for this slot of the first progression, else the tonic's
        // moved to the chord's root, and either over the tones the pad holds. Until then the arp played the first
        // progression in every section, over a pad that had gone on to the breakdown's or the second half's chords.
        const bool own = harmony.m_moves && !harmony.m_chord.m_inBreak && !harmony.m_chord.m_secondSet;
        const int  c = own ? harmony.m_chord.m_slot : 0;
        // (makeArp anchors a cell on the tonic where the chord's root is a colour tone.)
        const int  asked = m.m_chordDegree[c];
        const int  home = isColourTone( harmony.m_scale, scaleDegree( harmony.m_scale, asked ) % 12 ) ? 0 : asked;
        const int  rootOffset = ( ( m.m_root[ArpI] - m.m_key ) % 12 + 12 ) % 12;
        // Down where the root would leave G3..F#4 otherwise.
        const int  anchor = ArpLowest + ( ( m.m_key + harmony.m_root - ArpLowest ) % 12 + 12 ) % 12;
        const int  anchorWas =
            ArpLowest + ( ( m.m_key + scaleDegree( harmony.m_scale, home ) - ArpLowest ) % 12 + 12 ) % 12;
        int degrees = harmony.m_degree - home;
        if ( degrees > 0 && anchor < anchorWas ) degrees -= 7;
        if ( degrees < 0 && anchor > anchorWas ) degrees += 7;
        std::vector<FitNote> cell;
        for ( const MelodyNote &n : arp[arpCell( set, variantOfBar( barInTrack % 4, 1 ), c )] )
        {
            int pitch = m.m_root[ArpI] + transposeRel( harmony.m_scale, rootOffset, n.m_rel, degrees );
            while ( pitch > ArpHighest ) pitch -= 12;
            while ( pitch < ArpLowest ) pitch += 12;
            cell.push_back( written( n, n.m_step, pitch ) );
            // The polymeter's cell meets every sixteenth of the bar in turn: chord tones alone.
            if ( m.m_arpPolymeter ) cell.back().m_len = 3;
        }
        fitLine( cell, harmony, m.m_key, ArpLowest, ArpHighest, FitE::ARP );
        // G3..G5 whatever the form's octave and the octave jump ask for (rule 14): a shift is played
        // only where the whole cell stays inside, and the cells already span most of the register.
        // Drop 2 (19.09.2026, round "arrangement"): the user's rule "the arp an octave higher" stands above
        // rule 14 there -- the form's octave (BarPlan::arpOctave, set only in drop 2) may take the cell up to
        // G6, the ceiling the register guard already allows beside the lead; the octave jump comes on top
        // only where it still fits.
        const int ceiling = bp.m_arpOctave > 0 ? ArpOverHighest : ArpHighest;
        auto      fits = [&]( int sh )
        {
            for ( const FitNote &n : cell )
                if ( n.m_pitch + sh < ArpLowest || n.m_pitch + sh > ceiling ) return false;
            return true;
        };
        int shift = ( ( m.m_arpOctaveJump && ( barInTrack / 2 ) % 2 == 1 ) ? 12 : 0 ) + 12 * bp.m_arpOctave;
        // In drop 2 the octave is the rule's and is kept: a cell too wide for G6 folds its top notes down an
        // octave instead of giving the octave up (below, where the events are built).
        if ( !fits( shift ) ) shift = ( bp.m_arpOctave > 0 || fits( 12 * bp.m_arpOctave ) ) ? 12 * bp.m_arpOctave : 0;
        // Which note sounds on which sixteenth: the cell as written, or the polymeter's three-sixteenth
        // cell read at the *absolute* sixteenth of the track (it starts one step later in every bar and
        // comes home every three bars; its high note precesses with it).
        std::vector<std::pair<int, const FitNote *>> steps;
        if ( m.m_arpPolymeter && cell.size() == 3 )
        {
            for ( int s = 0; s < StepsPerBar; ++s )
                steps.emplace_back( s, &cell[static_cast<size_t>( ( barInTrack + s ) % 3 )] );
        }
        else
        {
            for ( const FitNote &n : cell ) steps.emplace_back( n.m_step, &n );
        }
        // Its last bar ends on the chord's root on beat four, held (29.12.2026), instead of running into nothing.
        const bool ends = ( bp.m_partsNext & partBit( MelodyPartE::ARP ) ) == 0;
        FitNote    landing;
        if ( ends )
        {
            while ( !steps.empty() && steps.back().first >= 12 )
            {
                landing = *steps.back().second;
                steps.pop_back();
            }
            if ( landing.m_note != nullptr )
            {
                landing.m_pitch = anchor;
                steps.emplace_back( 12, &landing );
            }
        }
        // The arp beside the lead (19.09.2026). Until then the form silenced the arp in every bar the
        // lead played (Composer::restoreArp put it back only where the lead rested). Now the register
        // guard decides, bar by bar, against the lead's (and the counter's and the stab's) real notes:
        // the arp keeps its own octave where that is clear, moves under the lead or over it where that
        // is clearer -- up to G6, past rule 14's G5, because the brief asks for a split "under or over
        // the lead by rule" -- and gives up the single sixteenths that still collide, which puts its
        // accents into the lead's gaps (the interlock). Where nothing else sounds this is the arp as
        // it always was.
        std::vector<std::array<int, 3>> ev;
        for ( const auto &st : steps )
        {
            int pitch = st.second->m_pitch + shift;
            while ( bp.m_arpOctave > 0 && pitch > ceiling ) pitch -= 12;
            ev.push_back( { st.first, pitch, pitch } );
        }
        const bool shared = has( MelodyPartE::LEAD ) || has( MelodyPartE::COUNTER ) || has( MelodyPartE::STAB );
        // In drop 2 the guard may lift the arp further but never take it back under its climax octave.
        // 22.09.2026: **the octave over G5 belongs to the climax.** Outside drop 2 the guard clears the
        // lead within rule 14's own ceiling -- under the lead's lowest note, or interlocked into its
        // rests, both of which it already prefers -- and only drop 2 may go up to G6. Until now both
        // used ArpOverHighest, so in a track whose lead sat in the guard's way the arp was already at
        // the top in drop 1 and drop 2's octave had nowhere to go: the cell was pulled back under the
        // ceiling note by note and the two drops stood level. That is the brief's climax rule not
        // happening at all, and it got much more common once the lead played in every track
        // (21.09.2026) -- measured, the arp rose in drop 2 in 14 of 17 tracks before that and in 9 of
        // 30 after it.
        const int move = !shared              ? 0
                         : bp.m_arpOctave > 0 ? bestShift( ev, taken, { 0, 12 }, ArpLowest, ArpOverHighest )
                                              : bestShift( ev, taken, { 0, -12, 12, 24 }, ArpLowest, ArpHighest );
        // The gate (rule 15): ArpGate of a sixteenth; the arp's own release (Params.cpp) finishes it.
        const double gate = 0.25 * ArpGate;
        // 23.09.2026, round "Counter": the lead window moved up into the arp's octaves (Form.h, registerShift),
        // and the sixteenths the bar's best shift still left colliding were *dropped* -- 4 and 13 % holes in
        // the listening seed's arps, measured, in a line whose rule is "continuous sixteenths" (rule 11). A
        // colliding note now moves by an octave on its own -- up, down, two up -- inside the guard's ceiling,
        // and gives way only where no octave is clear. Same pitch class, so the material stands.
        const int guardCeiling = bp.m_arpOctave > 0 ? ArpOverHighest : ArpHighest;
        for ( const auto &st : steps )
        {
            int pitch = st.second->m_pitch + shift + move;
            if ( !taken.clear( st.first, pitch, pitch ) )
            {
                int alt = -1;
                for ( int d : { 12, -12, 24 } )
                {
                    const int cand = pitch + d;
                    if ( cand >= ArpLowest && cand <= guardCeiling && taken.clear( st.first, cand, cand ) )
                    {
                        alt = cand;
                        break;
                    }
                }
                if ( alt < 0 ) continue;
                pitch = alt;
            }
            // The landing holds as long as no other line comes near.
            int span = 1;
            while ( st.second == &landing && span < 4 && taken.clear( st.first + span, pitch, pitch ) ) ++span;
            emit( PartE::ARP, *st.second->m_note, st.first, pitch, span > 1 ? span * 0.25 * 0.9 : gate );
        }
    }
    if ( has( MelodyPartE::PAD ) )
    {
        // The block's onsets are worked out every bar and only this bar's are written: the conductor
        // composes one bar at a time into the engine's ring, in beat order (22.09.2026, round "Figuren").
        //
        // Which chord, and how long it holds, is padChordAt's (round "Harmonik", the same day): the
        // cores on the pendulum's track-absolute blocks of 4, 8 or 16 bars, a main breakdown on its
        // own progression from its first bar, any other breakdown on one chord for the whole of it. A
        // chord never rings past its section either: a block that straddles a section boundary is
        // cut there, so the breakdown's first chord is not heard under the tail of the groove's last.
        const PadChord chord = padChordAt( m, bp, barInTrack );
        const int      barsLeft =
            std::max( 1, std::min( chord.m_blockBars - chord.m_barInBlock, bp.m_sectionBars - bp.m_barInSection ) );
        MelodyNote held;
        held.m_velocity = 90;
        const double            barBeats = static_cast<double>( BeatsPerBar );
        const std::vector<int>  v = liftLowSeconds(
            ( chord.m_inBreak ? breakVoicing : ( chord.m_secondSet ? voicing2 : voicing ) )[chord.m_slot], ctx.m_low );
        // Intro, breakdown, buildup and outro hold whatever figure the track drew (round "Figuren").
        const bool carpet = bp.m_type == SectionTypeE::INTRO || bp.m_type == SectionTypeE::BREAK ||
                            bp.m_type == SectionTypeE::OUTRO || bp.m_type == SectionTypeE::BUILD;
        std::vector<std::pair<int, double>> onsets;
        const int                           figure = carpet ? static_cast<int>( PadFigureE::HELD )
                                                     : bp.m_type == SectionTypeE::GROOVE ? m.m_padFigureGroove
                                                                                         : m.m_padFigure;
        padOnsets( figure, chord.m_blockBars, onsets );
        // A pad that comes in inside a chord's block starts its chord here (02.01.2027, a set's opening): held from the
        // block's first bar alone, it would stay silent until the next one.
        if ( bp.m_padEnters && chord.m_barInBlock > 0 )
            onsets.assign( 1, { chord.m_barInBlock * StepsPerBar, static_cast<double>( barsLeft * BeatsPerBar ) } );
        const double                        blockEnd = barsLeft * barBeats;
        std::vector<std::pair<int, double>> here;
        for ( const auto &on : onsets )
        {
            if ( on.first / StepsPerBar != chord.m_barInBlock ) continue;
            double at = ( on.first % StepsPerBar ) * 0.25;
            double len = on.second;
            if ( at < cut - 1e-9 )
            {
                len -= cut - at;
                at = cut;
            }
            len = std::min( len, blockEnd - at ) - 1.0 / 16.0;
            if ( len > 1.0 / 16.0 ) here.emplace_back( static_cast<int>( std::lround( at * 4.0 ) ), len );
        }
        const int  step = static_cast<int>( std::lround( cut * 4.0 ) );
        const bool foundation = ctx.m_foundationBars > 0 && v.size() >= 2;
        // Composer sets foundationBars on the bar a foundation starts -- a block start, or the first
        // bar the floor falls silent inside a held chord -- and nowhere else, so this is that bar.
        if ( foundation )
        {
            // The sub foundation (rule 20): the root under the voicing, only where the form silences
            // kick and bass, fading in with the pad's attack; where the silence ends inside this chord
            // it stops a bar early so the pad's release has taken it away by the time the kick returns.
            // Held whatever the figure, and written on the block's first bar alone: the rule is about
            // *filling* the band under 140 Hz, and a stabbed foundation leaves it empty between hits.
            const std::vector<int> f = foundationVoicing( v );
            const double           length = barsLeft * barBeats - 1.0 / 16.0 - cut;
            const double           silentBeats = ctx.m_foundationBars * barBeats;
            const double subLength = ctx.m_foundationBars > barsLeft
                                         ? length
                                         : std::max( 0.5 * barBeats, silentBeats - barBeats ) - 1.0 / 16.0 - cut;
            MelodyNote   sub = held;
            sub.m_velocity = 118;   // +1 dB at the pad's velocity sensitivity: one voice carrying the register
            emit( PartE::PAD, sub, step, f[0], subLength );
            for ( size_t i = 1; i < f.size(); ++i )
                for ( const auto &on : here ) emit( PartE::PAD, held, on.first, f[i], on.second );
        }
        else
        {
            // The third belongs to the lines while the bass runs (25.09.2026, the Dark-Ambient addon: "Pad-Grundton zum
            // Bass in reiner Oktave oder Quinte; die Terz liegt im Lead, nicht im Pad, sobald der Bass laeuft") -- since
            // 29.12.2026 in Dark Forest and Hi-Tech alone. In Goa, Full-On and Progressive it made two pads of five a
            // bare fifth, and nothing in the mix said major or minor; there the pad keeps it, a tenth over its root.
            for ( int pitch : v )
            {
                if ( leftOut( v, pitch ) ) continue;
                for ( const auto &on : here ) emit( PartE::PAD, held, on.first, pitch, on.second );
            }
        }
    }
    if ( has( MelodyPartE::DRONE ) && ctx.m_droneBars > 0 )
    {
        // The tonic drone (19.09.2026): one held chord per run of the form (Composer.cpp, melodyContext),
        // the root and the fifth, the octave above where the track takes it and the pad is silent. On a
        // silent floor it lies an octave under the pad's register (D2 .. C#3, the exception the pad's sub
        // foundation uses), and it ends droneTail bars before the run does so that its release has died
        // away before the kick returns; where kick and bass play it moves up an octave and back in level
        // (velocity 64 against 110 at a velocity sensitivity of 1: -4.7 dB). The next run's note starts
        // on the run's first beat with the drone's slow attack over this one's release: the cross-fade.
        // 20.09.2026, round "dialogue": the carpet. Where pad or acid share the band (ctx.droneShaded) the
        // drone holds its **root alone** -- the "tiefer, warmer Grundton" of the user's words -- and drops
        // another 2.5 dB (velocity 64 -> 48 at a velocity sensitivity of 1), so that what fills the vacuum
        // is a fundamental and not a second voicing of the chord. With the band to itself it holds root
        // and fifth as before.
        MelodyNote held;
        held.m_velocity = bp.m_droneBelow ? 70 : ctx.m_droneLow ? 110 : ( ctx.m_droneShaded ? 48 : 64 );
        const int root = m.m_root[DroneI] + ( ctx.m_droneLow ? 0 : 12 );
        // 10.11.2026: where the pad holds the key's minor sixth during the run, the fifth would lie a semitone under
        // it (a minor ninth across the octaves; Melody.h, droneBare), and the drone holds the octave in its place.
        std::vector<int> pitches = { root };
        if ( !ctx.m_droneShaded ) pitches.push_back( ctx.m_droneBare ? root + 12 : root + 7 );
        if ( m.m_droneOctave && !ctx.m_droneShaded && !ctx.m_droneBare && !has( MelodyPartE::PAD ) )
            pitches.push_back( root + 12 );
        const double run = ctx.m_droneBars * static_cast<double>( BeatsPerBar );
        const double tail =
            ctx.m_droneLow ? std::min( run - 0.5 * BeatsPerBar, ctx.m_droneTail * static_cast<double>( BeatsPerBar ) )
                           : 0.0;
        const double length = std::max( 0.5 * BeatsPerBar, run - tail ) - 1.0 / 16.0 - cut;
        const int    step = static_cast<int>( std::lround( cut * 4.0 ) );
        for ( int pitch : pitches ) emit( PartE::DRONE, held, step, pitch, length );
    }
}

void composeSfxBar( const FormPlan &f, double trackBeat, int barInTrack, std::vector<NoteEvent> &out, int fieldSemis )
{
    // Over the blend (Form.h, FormPlan::overlapTail; 23.09.2026, round "DJ") the next track's intro owns the
    // effects: nothing of this track's is played over its last overlapTail bars. The events were placed when
    // the form was made, before the next track -- and so the blend's length -- existed, which is why the cut
    // is made here and not in makeFormSfx.
    const bool outroEnd = f.m_count > 0 && f.m_section[f.m_count - 1].m_type == SectionTypeE::OUTRO;
    if ( outroEnd && barInTrack >= f.m_bars - std::clamp( f.m_overlapTail, 0, f.m_bars ) ) return;
    for ( const SfxEvent &s : f.m_sfx )
    {
        if ( static_cast<int>( std::floor( s.m_beat / BeatsPerBar ) ) != barInTrack ) continue;
        NoteEvent e;
        e.m_beat = trackBeat + s.m_beat;
        e.m_length = s.m_length;
        // Since 19.09.2026 the score carries the part that plays the event -- Sfx, Texture or Vocal
        // (Sfx.h, sfxTypePart) -- instead of leaving the engine and the MIDI export to re-route every
        // effect by its type; and a voice's or the bed's variant rides in the lane (Form.h, SfxEvent).
        e.m_part = sfxTypePart( static_cast<SfxTypeE>( std::clamp( s.m_type, 0, NumSfxTypes - 1 ) ) );
        e.m_lane = s.m_variant;
        e.m_pitch = static_cast<uint8_t>( SfxBaseNote + s.m_type );
        e.m_velocity = 110;
        out.push_back( e );
    }
    // The Field track (27.09.2026, Form.h FormPlan::field): a place, at middle C (no transposition), its velocity in
    // the variant. Since 10.11.2026 a place that carries a tone is transposed into the key (fieldSemis).
    for ( const SfxEvent &s : f.m_field )
    {
        if ( static_cast<int>( std::floor( s.m_beat / BeatsPerBar ) ) != barInTrack ) continue;
        NoteEvent e;
        e.m_beat = trackBeat + s.m_beat;
        e.m_length = s.m_length;
        e.m_part = PartE::FIELD;
        e.m_lane = 0;
        e.m_pitch = static_cast<uint8_t>( 60 + std::clamp( fieldSemis, -12, 12 ) );
        e.m_velocity = static_cast<uint8_t>( std::clamp( static_cast<int>( s.m_variant ), 1, 127 ) );
        out.push_back( e );
    }
}

}   // namespace phos
