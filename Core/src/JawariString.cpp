/**
 * @file JawariString.cpp
 * @brief The string's loops, the pluck, the jawari and the tarab (JawariString.h).
 * @author Rene Weller
 */
#include "phos/JawariString.h"
#include <algorithm>
#include <cmath>

namespace phos
{

namespace
{
constexpr double PiD = 3.141592653589793;   ///< pi
constexpr double PluckRms = 0.5;            ///< the pluck's level: a table's is 0.35, but a string falls
constexpr double JawariDepth = 0.03;        ///< how far a full swing shortens the string with the bridge wide open
constexpr float  TarabDrive = 1.4f;         ///< the sympathetic strings' coupling
}   // namespace

void JawariString::prepare( double sr )
{
    m_sr = sr;
    for ( Loop *l : { &m_main, &m_tarab[0], &m_tarab[1] } ) l->m_line.assign( LineSize, 0.0f );
    m_swingC = static_cast<float>( 1.0 - std::exp( -1.0 / ( 0.012 * sr ) ) );
    m_moveC = static_cast<float>( 1.0 - std::exp( -1.0 / ( 0.001 * sr ) ) );
    reset();
}

void JawariString::reset()
{
    for ( Loop *l : { &m_main, &m_tarab[0], &m_tarab[1] } )
    {
        std::fill( l->m_line.begin(), l->m_line.end(), 0.0f );
        l->m_low = l->m_y = l->m_gain = l->m_drive = 0.0f;
    }
    m_write = 0;
    m_swing = 0.0f;
}

double JawariString::lengthFor( double hz, float damp ) const
{
    const double w = 2.0 * PiD * hz / m_sr, a = damp;
    const double late = std::atan2( a * std::sin( w ), 1.0 - a * std::cos( w ) ) / w;
    return std::clamp( m_sr / hz - late, 3.0, LineSize - 4.0 );
}

void JawariString::tune( Loop &l, double hz, double seconds, double share )
{
    // The fundamental's loss per period, nepers; the low pass takes `share` of it. A one-pole low pass with the
    // coefficient a loses a w^2 / (2 (1 - a)^2) per pass at a low frequency w: solved for a.
    const double loss = 3.0 / ( std::max( 0.02, seconds ) * hz );
    const double w = 2.0 * PiD * hz / m_sr;
    const double q = 2.0 * share * loss / ( w * w );
    l.m_damp =
        static_cast<float>( std::clamp( ( 2.0 * q + 1.0 - std::sqrt( 4.0 * q + 1.0 ) ) / ( 2.0 * q ), 0.0, 0.92 ) );
    l.m_gain = static_cast<float>( std::exp( -( 1.0 - share ) * loss ) );
    l.m_target = l.m_length = lengthFor( hz, l.m_damp );
}

void JawariString::pluck( double hz, double noteHz, float bright, float place, float decayMs, Rng &rng )
{
    hz = std::clamp( hz, 20.0, 0.2 * m_sr );
    noteHz = std::clamp( noteHz, 20.0, 0.2 * m_sr );
    const double b = std::clamp( static_cast<double>( bright ), 0.0, 1.0 );
    const double seconds = 0.001 * decayMs;
    tune( m_main, hz, seconds, 0.12 * std::pow( 0.02, b ) );
    // One period of the bridge's force: a pulse as wide as the place of the plectrum, a little scratch, both under the
    // low pass of the plectrum's edge, run twice so that the period closes on itself.
    const int           len = static_cast<int>( std::ceil( m_main.m_length ) ) + 2;
    const double        duty = std::clamp( static_cast<double>( place ), 0.03, 0.97 );
    const double        c = 1.0 - std::exp( -2.0 * PiD * hz * ( 4.0 + 60.0 * b * b ) / m_sr );
    std::vector<float> &line = m_main.m_line;
    double              s = 0.0, sum = 0.0, power = 0.0;
    const double        scratch = 0.1 + 0.35 * b;
    const uint64_t      noise = rng.next();
    for ( int round = 0; round < 2; ++round )
    {
        Rng r;
        r.seed( noise );   // (the same scratch both times)
        sum = power = 0.0;
        for ( int i = 0; i < len; ++i )
        {
            const double phase = i / m_main.m_length;
            const double pulse = ( phase - std::floor( phase ) < duty ? 1.0 - duty : -duty );
            s += c * ( pulse + scratch * static_cast<double>( r.bipolar() ) - s );
            line[static_cast<size_t>( ( m_write - len + i + LineSize ) % LineSize )] = static_cast<float>( s );
            sum += s;
            power += s * s;
        }
    }
    const double mean = sum / len, rms = std::sqrt( std::max( 1.0e-9, power / len - mean * mean ) );
    for ( int i = 0; i < len; ++i )
    {
        float &x = line[static_cast<size_t>( ( m_write - len + i + LineSize ) % LineSize )];
        x = static_cast<float>( ( x - mean ) * PluckRms / rms );
    }
    m_main.m_low = m_main.m_y = 0.0f;
    m_swing = static_cast<float>( 0.8 * PluckRms );
    // The tarab: a hair off the partials they answer, so that they beat slowly against the string.
    const double ring = std::max( 1.5, 2.0 * seconds );
    for ( int k = 0; k < 2; ++k )
    {
        Loop        &t = m_tarab[k];
        const double at = std::min( noteHz * ( k == 0 ? 2.0 * 1.0007 : 3.0 * 0.9993 ), 0.2 * m_sr );
        tune( t, at, ring, 0.02 );
        std::fill( t.m_line.begin(), t.m_line.end(), 0.0f );
        t.m_low = t.m_y = 0.0f;
        t.m_drive = TarabDrive * static_cast<float>( 3.0 / ( ring * at ) );   // as loud at every pitch
    }
}

void JawariString::setPitch( double hz )
{
    m_main.m_target = lengthFor( std::clamp( hz, 20.0, 0.2 * m_sr ), m_main.m_damp );
}

float JawariString::pass( Loop &l, float in, double length )
{
    double r = static_cast<double>( m_write ) - std::max( 3.0, length );
    if ( r < 0.0 ) r += LineSize;
    // A cubic through four samples: a line through two would damp the high notes' fundamental by itself.
    const int    i = static_cast<int>( r );
    const float  f = static_cast<float>( r - i );
    const float *y = l.m_line.data();
    const float  y0 = y[( i - 1 ) & ( LineSize - 1 )], y1 = y[i & ( LineSize - 1 )];
    const float  y2 = y[( i + 1 ) & ( LineSize - 1 )], y3 = y[( i + 2 ) & ( LineSize - 1 )];
    const float  g = f - 1.0f, h = f - 2.0f, k = f + 1.0f;
    const float  x = -f * g * h * ( 1.0f / 6.0f ) * y0 + k * g * h * 0.5f * y1 - k * f * h * 0.5f * y2 +
                     k * f * g * ( 1.0f / 6.0f ) * y3;
    l.m_low += ( 1.0f - l.m_damp ) * ( x - l.m_low );
    l.m_y = l.m_gain * l.m_low;
    l.m_line[static_cast<size_t>( m_write )] = l.m_y + in;
    return l.m_y;
}

void JawariString::tick( float buzz, float *out )
{
    m_main.m_length += m_moveC * ( m_main.m_target - m_main.m_length );
    // The jawari: the swing shortens the string, its slow mean does not count.
    const float swing = std::min( 1.0f, std::fabs( m_main.m_y ) );
    m_swing += m_swingC * ( swing - m_swing );
    const double bend = JawariDepth * static_cast<double>( std::clamp( buzz, 0.0f, 1.0f ) * ( swing - m_swing ) );
    const float  y = pass( m_main, 0.0f, m_main.m_length * ( 1.0 - bend ) );
    out[MAIN] = y;
    out[TARAB_LEFT] = pass( m_tarab[0], m_tarab[0].m_drive * y, m_tarab[0].m_length );
    out[TARAB_RIGHT] = pass( m_tarab[1], m_tarab[1].m_drive * y, m_tarab[1].m_length );
    out[SILENT] = 0.0f;
    m_write = ( m_write + 1 ) & ( LineSize - 1 );
}

}   // namespace phos
