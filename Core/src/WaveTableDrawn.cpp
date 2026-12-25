/**
 * @file WaveTableDrawn.cpp
 * @brief The drawn wavetables (25.12.2026): twelve more tables written as spectra in code, behind the library's indices.
 *
 * The six built-in tables of WaveTable.cpp are what a voice reads without the library file, and every wavetable preset of
 * the factory banks came from them: a saw, a pulse, a vowel, glass, a sync sweep, a formant. These add what was missing
 * from the genre's palette and costs no file: an organ whose drawbars change, a bell that dulls as it rings, the stepped
 * spectra of the first digital wavetables, a reed, a soprano, a growl of two formants that cross, a sine through a
 * folder, a stack of two modulators, a saw in stairs, two saws that drift apart, a plucked string and an overtone singer.
 *
 * Every frame has unit RMS and phases that agree with its neighbours', so the position knob walks without a dip.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#include "phos/WaveTable.h"
#include "phos/Fft.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

namespace phos
{

namespace
{

using HarmonicsT = std::vector<std::complex<double>>;   ///< a frame's harmonics as complex amplitudes of cosines
constexpr double TwoPiD = 6.28318530717958647692;       ///< two pi
constexpr int    DrawnFrames = 32;                      ///< frames of a drawn table

/**
 * @brief The harmonics scaled to unit RMS.
 * @param[in] c  the harmonics
 * @return the same at unit RMS
 */
HarmonicsT level( HarmonicsT c )
{
    double e = 0.0;
    for ( const auto &v : c ) e += std::norm( v );
    const double s = e > 0.0 ? 1.0 / std::sqrt( 0.5 * e ) : 0.0;
    for ( auto &v : c ) v *= s;
    return c;
}

/**
 * @brief A table whose frames are given harmonic by harmonic, all in sine phase.
 * @param[out] table      the table
 * @param[in]  amplitude  the amplitude of harmonic h (from 1) at position x (0 .. 1)
 */
void fromAmplitudes( WaveTable &table, const std::function<double( int, double )> &amplitude )
{
    const int               top = WaveTable::levelHarmonics( 0 );
    std::vector<HarmonicsT> f( DrawnFrames, HarmonicsT( static_cast<size_t>( top ) ) );
    for ( int k = 0; k < DrawnFrames; ++k )
    {
        const double x = static_cast<double>( k ) / ( DrawnFrames - 1 );
        for ( int h = 1; h <= top; ++h )
            f[static_cast<size_t>( k )][static_cast<size_t>( h - 1 )] = std::complex<double>( 0.0, -amplitude( h, x ) );
        f[static_cast<size_t>( k )] = level( std::move( f[static_cast<size_t>( k )] ) );
    }
    table.buildFromHarmonics( f );
}

/**
 * @brief A table whose frames are given as waveforms: written at 32 times the harmonics kept and analysed.
 * @param[out] table  the table
 * @param[in]  wave   the sample at phase t (0 .. 1) and position x (0 .. 1)
 */
void fromWave( WaveTable &table, const std::function<double( double, double )> &wave )
{
    constexpr int                     N = 16384;
    const int                         top = WaveTable::levelHarmonics( 0 );
    const Fft                         fft( N );
    std::vector<std::complex<double>> buf( static_cast<size_t>( N ) );
    std::vector<HarmonicsT>           f( DrawnFrames, HarmonicsT( static_cast<size_t>( top ) ) );
    for ( int k = 0; k < DrawnFrames; ++k )
    {
        const double x = static_cast<double>( k ) / ( DrawnFrames - 1 );
        for ( int n = 0; n < N; ++n ) buf[static_cast<size_t>( n )] = wave( static_cast<double>( n ) / N, x );
        fft.transform( buf, false );
        for ( int h = 1; h <= top; ++h )
            f[static_cast<size_t>( k )][static_cast<size_t>( h - 1 )] = buf[static_cast<size_t>( h )] * ( 2.0 / N );
        f[static_cast<size_t>( k )] = level( std::move( f[static_cast<size_t>( k )] ) );
    }
    table.buildFromHarmonics( f );
}

/**
 * @brief A bell over the harmonics: 1 at @p centre, falling with the distance in octaves.
 * @param[in] h       the harmonic
 * @param[in] centre  the centre's harmonic
 * @param[in] width   its width in octaves
 * @return the weight
 */
double hump( double h, double centre, double width )
{
    const double d = std::log2( h / centre ) / width;
    return std::exp( -0.5 * d * d );
}

/** @brief The drawn tables, built together on first use. */
struct Drawn
{
    WaveTable m_t[NumDrawnWaveTables];   ///< the tables, in the order of DrawnWaveTableE
    /** @brief Builds them. */
    Drawn()
    {
        auto at = [this]( DrawnWaveTableE t ) -> WaveTable & { return m_t[static_cast<int>( t )]; };
        // The drawbars 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1' (harmonics 1 .. 8 without the seventh) in five registrations.
        fromAmplitudes( at( DrawnWaveTableE::ORGAN ),
                        []( int h, double x )
                        {
                            static const double Bars[5][8] = { { 8, 0, 4, 0, 0, 0, 0, 0 },
                                                               { 8, 6, 8, 0, 0, 0, 0, 0 },
                                                               { 8, 8, 8, 6, 0, 0, 0, 3 },
                                                               { 8, 8, 8, 8, 7, 7, 0, 8 },
                                                               { 8, 0, 0, 5, 0, 3, 0, 8 } };
                            if ( h > 8 ) return 0.0;
                            const double p = 4.0 * x;
                            const int    i = std::min( 3, static_cast<int>( p ) );
                            const double v = Bars[i][h - 1] + ( p - i ) * ( Bars[i + 1][h - 1] - Bars[i][h - 1] );
                            return v > 0.0 ? std::pow( 10.0, 0.15 * ( v - 8.0 ) ) * std::min( 1.0, v )
                                           : 0.0;   // 3 dB a mark
                        } );
        // A struck bar's partials as whole numbers, bright at the start of the table and the fundamental at its end.
        fromAmplitudes( at( DrawnWaveTableE::BELL ),
                        []( int h, double x )
                        {
                            static const int    Partial[10] = { 1, 3, 5, 8, 11, 14, 19, 26, 34, 45 };
                            static const double Gain[10] = { 1.0, 0.75, 0.6, 0.7, 0.55, 0.45, 0.4, 0.3, 0.22, 0.15 };
                            for ( int i = 0; i < 10; ++i )
                                if ( h == Partial[i] )
                                    return Gain[i] * std::exp( -3.4 * x * std::pow( h - 1.0, 0.45 ) );
                            return 0.0;
                        } );
        // Eight unrelated spectra, four frames each: a step every eighth of the way.
        fromAmplitudes( at( DrawnWaveTableE::STEPS ),
                        []( int h, double x )
                        {
                            if ( h > 64 ) return 0.0;
                            const uint32_t step = static_cast<uint32_t>( std::min( 7, static_cast<int>( x * 7.999 ) ) );
                            uint32_t       s = 2166136261u ^ ( step * 7919u + static_cast<uint32_t>( h ) * 104729u );
                            for ( int i = 0; i < 4; ++i ) s = ( s ^ ( s >> 15 ) ) * 2246822519u;
                            const double u = static_cast<double>( s >> 8 ) / 16777216.0;
                            if ( h == 1 ) return 0.8;
                            return u < 0.5 ? 0.0 : ( 2.0 * u - 0.8 ) * std::pow( static_cast<double>( h ), -0.75 );
                        } );
        // The odd harmonics of a closed pipe, the even ones and a formant coming in as it is blown harder.
        fromAmplitudes( at( DrawnWaveTableE::REED ),
                        []( int h, double x )
                        {
                            const double odd = h % 2 == 1 ? 1.0 : 0.05 + 0.4 * x;
                            return odd * std::pow( static_cast<double>( h ), -1.7 + 0.7 * x ) *
                                   ( 1.0 + 3.0 * hump( h, 3.0 * std::pow( 4.5, x ), 0.35 ) );
                        } );
        // A woman's a, o, u, i, e (Peterson and Barney 1952), as if the table were played at C4.
        fromAmplitudes( at( DrawnWaveTableE::SOPRANO ),
                        []( int h, double x )
                        {
                            static const double Formant[5][3] = { { 850, 1220, 2810 },
                                                                  { 590, 920, 2710 },
                                                                  { 370, 950, 2670 },
                                                                  { 310, 2790, 3310 },
                                                                  { 610, 2330, 2990 } };
                            static const double Gain[3] = { 1.0, 0.45, 0.3 }, Width[3] = { 110.0, 140.0, 190.0 };
                            const double        p = 4.0 * x, hz = 261.63 * h;
                            const int           v = std::min( 3, static_cast<int>( p ) );
                            double              a = 0.03;
                            for ( int i = 0; i < 3; ++i )
                            {
                                const double d =
                                    ( hz - Formant[v][i] - ( p - v ) * ( Formant[v + 1][i] - Formant[v][i] ) ) /
                                    Width[i];
                                a += Gain[i] / ( 1.0 + d * d );
                            }
                            return hz < 14000.0 ? a / std::sqrt( static_cast<double>( h ) ) : 0.0;
                        } );
        // Two formants on a saw that cross on their way.
        fromAmplitudes( at( DrawnWaveTableE::GROWL ),
                        []( int h, double x )
                        {
                            const double up = 2.0 * std::pow( 14.0, x ), down = 48.0 * std::pow( 1.0 / 16.0, x );
                            return ( 0.35 + 5.0 * hump( h, up, 0.16 ) + 6.0 * hump( h, down, 0.14 ) ) / h;
                        } );
        // A sine through a wave folder, driven harder and harder, a little off centre.
        fromWave(
            at( DrawnWaveTableE::FOLD ), []( double t, double x )
            { return std::sin( 0.25 * TwoPiD * ( 0.9 + 7.0 * x * x + x ) * std::sin( TwoPiD * t ) + 0.45 * x ); } );
        // A sine whose modulator is modulated itself (1 : 1 : 2).
        fromWave( at( DrawnWaveTableE::FM_STACK ),
                  []( double t, double x )
                  {
                      const double inner = std::sin( TwoPiD * t + 1.6 * x * std::sin( 2.0 * TwoPiD * t ) );
                      return std::sin( TwoPiD * t + ( 0.15 + 4.6 * x ) * inner );
                  } );
        // A saw held in stairs, three to forty of them in a cycle: the images of a low sample rate.
        fromWave( at( DrawnWaveTableE::STAIRS ),
                  []( double t, double x )
                  {
                      const double n = 3.0 * std::pow( 40.0 / 3.0, x );
                      return 2.0 * std::floor( t * n ) / std::max( 1.0, std::ceil( n ) - 1.0 ) - 1.0;
                  } );
        // Two saws, the second behind the first by half a cycle down to a hundredth: a flanger standing still.
        fromAmplitudes(
            at( DrawnWaveTableE::SAW_PAIR ), []( int h, double x )
            { return ( 0.12 + std::fabs( std::cos( 0.5 * TwoPiD * h * 0.5 * std::pow( 0.02, x ) ) ) ) / h; } );
        // A string plucked in its middle, then nearer and nearer to the bridge.
        fromAmplitudes( at( DrawnWaveTableE::STRING ),
                        []( int h, double x )
                        {
                            const double p = 0.5 * std::pow( 0.12, x );
                            return std::fabs( std::sin( 0.5 * TwoPiD * h * p ) ) /
                                   std::pow( static_cast<double>( h ), 1.75 - 0.75 * x );
                        } );
        // The overtone singer: the fundamental, its first partials soft, and one band that whistles its way up.
        fromAmplitudes( at( DrawnWaveTableE::OVERTONE ),
                        []( int h, double x )
                        {
                            const double body = h == 1 ? 1.0 : 0.35 / std::pow( static_cast<double>( h ), 1.1 );
                            return body + 1.1 * hump( h, 3.0 * std::pow( 9.0, x ), 0.09 );
                        } );
    }
};

}   // namespace

const WaveTable &drawnWaveTable( int index )
{
    static const Drawn d;
    return d.m_t[std::clamp( index, 0, NumDrawnWaveTables - 1 )];
}

}   // namespace phos
