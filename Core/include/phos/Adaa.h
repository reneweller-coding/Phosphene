/**
 * @file Adaa.h
 * @brief Saturation with first-order antiderivative antialiasing (ADAA).
 *
 * A saturator creates partials above Nyquist that fold back as inharmonic tones. First-order ADAA
 * evaluates the antiderivative of the curve and differentiates it across the sample interval --
 * the curve convolved with a one-sample rectangle -- which lowers the aliases by roughly 20 dB for
 * half a sample of delay.
 *
 * References: Parker, Zavalishin, Le Bihan, "Reducing the aliasing of nonlinear waveshaping using
 * continuous-time convolution", DAFx 2016; Bilbao, Esqueda, Parker, Valimaki, "Antiderivative
 * antialiasing for memoryless nonlinearities", IEEE SPL 2017.
 *
 * @note TanhAdaa copied from Noctuary `Core/include/ambient/Adaa.h` at b60a2fe (15.09.2026);
 *       HardClipAdaa is new in Phosphene.
 * @note Copied from Phosphene `Core/include/phos/Adaa.h` at 9a2f615 (24.09.2026); namespace eph, prefix EPH_.
 * @note Copied from Ephemeris `Core/include/eph/Adaa.h` at d047d79 (27.09.2026); namespace parh, prefix PARH_.
 * @note Copied from Totality `Core/include/tot/Adaa.h` at 4d3c0d2 (29.09.2026); namespace parh, prefix PARH_.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#pragma once
#include <cmath>

namespace phos
{

/**
 * @brief log(cosh(x)), the antiderivative of tanh, without overflow or cancellation.
 * @param[in] x  the argument
 * @return log(cosh(x))
 */
inline double logCosh( double x )
{
    const double a = std::fabs( x );
    return a + std::log1p( std::exp( -2.0 * a ) ) - 0.6931471805599453;
}

/**
 * @brief tanh through first-order ADAA.
 *
 * Where two successive inputs are too close for the difference quotient to be accurate, the
 * curve at their midpoint is used, which is its limit.
 */
struct TanhAdaa
{
    float  m_x1 = 0.0f;   ///< previous input
    double m_f1 = 0.0;    ///< antiderivative at the previous input

    /**
     * @brief One sample; half a sample late.
     * @param[in] x  the input sample
     * @return the shaped sample, half a sample behind the input
     */
    float operator()( float x )
    {
        const double fx = logCosh( static_cast<double>( x ) );
        const double dx = static_cast<double>( x ) - static_cast<double>( m_x1 );
        const float  y =
            std::fabs( dx ) > 1.0e-5 ? static_cast<float>( ( fx - m_f1 ) / dx ) : std::tanh( 0.5f * ( x + m_x1 ) );
        m_x1 = x;
        m_f1 = fx;
        return y;
    }
    /** @brief Clears the state. */
    void reset()
    {
        m_x1 = 0.0f;
        m_f1 = 0.0;
    }
};

/**
 * @brief Hard clip at +-1 through first-order ADAA.
 *
 * The antiderivative of clip(x) is x^2/2 inside and |x| - 1/2 outside. A hard clip is the
 * "punchier" saturation for a kick: it keeps the attack's shape up to the ceiling and squares the
 * body off beyond it, where tanh rounds everything a little.
 */
struct HardClipAdaa
{
    float  m_x1 = 0.0f;   ///< previous input
    double m_f1 = 0.0;    ///< antiderivative at the previous input

    /**
     * @brief The antiderivative of the clip.
     * @param[in] x  the argument
     * @return the antiderivative of the hard clip at x
     */
    static double anti( double x )
    {
        const double a = std::fabs( x );
        return a <= 1.0 ? 0.5 * x * x : a - 0.5;
    }

    /**
     * @brief One sample; half a sample late.
     * @param[in] x  the input sample
     * @return the clipped sample, half a sample behind the input
     */
    float operator()( float x )
    {
        const double fx = anti( static_cast<double>( x ) );
        const double dx = static_cast<double>( x ) - static_cast<double>( m_x1 );
        float        y;
        if ( std::fabs( dx ) > 1.0e-5 )
            y = static_cast<float>( ( fx - m_f1 ) / dx );
        else
        {
            const float m = 0.5f * ( x + m_x1 );
            y = m > 1.0f ? 1.0f : ( m < -1.0f ? -1.0f : m );
        }
        m_x1 = x;
        m_f1 = fx;
        return y;
    }
    /** @brief Clears the state. */
    void reset()
    {
        m_x1 = 0.0f;
        m_f1 = 0.0;
    }
};

}   // namespace phos
