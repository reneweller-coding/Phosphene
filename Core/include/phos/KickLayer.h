/**
 * @file KickLayer.h
 * @brief What strikes a kick and the skin it strikes (27.12.2026): six clicks and a damped skin over the body.
 *
 * The kicks had one click, a burst of noise in a band, so a bank of them differed in its length and its sweep and little else.
 * The **clicks**: Noise (that one), Tick (a sine falling an octave), Crack (the noise struck three times within 11 ms), Wood
 * (three modes of a block, 1 : 1.59 : 2.66), Grit (noise held for a period of the click's tone at a time) and Snap (a sine bent
 * by another at 1.41 times its pitch). Every one stands at Click Tone and dies with Click Decay. The **skin** is one damped mode,
 * falling a little as a struck skin does, 90 Hz to 1.6 kHz; its decay is the time to -60 dB, so that it is gone before the bass
 * comes in. Both join after the saturator, as the click always did: the body's phase, and with it the lock to the bass, stays
 * untouched.
 *
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#pragma once
#include "phos/Dsp.h"
#include <algorithm>
#include <cmath>

namespace phos
{

/** @brief The clicks. */
enum class KickClickE : int
{
    NOISE = 0,   ///< a burst of noise in a band
    TICK,        ///< a sine falling an octave
    CRACK,       ///< the noise, struck three times
    WOOD,        ///< three modes of a block
    GRIT,        ///< noise held for a period at a time
    SNAP,        ///< a sine bent by another
    COUNT
};
/** @brief kick.click_type */
inline constexpr const char *KickClickNames[static_cast<int>( KickClickE::COUNT )] = { "Noise", "Tick", "Crack",
                                                                                       "Wood",  "Grit", "Snap" };

/** @brief The click's kind and the skin, for every voice of a kick. */
class KickLayer
{
public:
    /** @brief One stroke's state. */
    struct State
    {
        double m_a = 0.0;        ///< the first mode's phase, cycles
        double m_b = 0.0;        ///< the second's
        double m_c = 0.0;        ///< the third's
        double m_skin = 0.0;     ///< the skin's phase, cycles
        float  m_skinEnv = 1.0f; ///< the skin's envelope
        float  m_held = 0.0f;    ///< the noise held
    };
    /**
     * @brief Takes the settings.
     * @param[in] click   KickClickE
     * @param[in] toneHz  the click's tone, Hz
     * @param[in] skin    the skin's level, 0..1
     * @param[in] skinHz  its pitch, Hz
     * @param[in] skinMs  its time to -60 dB, ms
     * @param[in] sr      the sample rate, Hz
     */
    void set( int click, float toneHz, float skin, float skinHz, float skinMs, double sr )
    {
        m_click = static_cast<KickClickE>( click );
        m_step = std::min( static_cast<double>( toneHz ), 0.2 * sr ) / sr;
        m_skin = skin;
        m_skinStep = static_cast<double>( skinHz ) / sr;
        m_skinDecay = static_cast<float>( std::exp( -6.9077553 / ( std::max( 1.0f, skinMs ) * 0.001 * sr ) ) );
        m_again = static_cast<int>( 0.0052 * sr );
    }
    /**
     * @brief Whether the click is the band of noise (the kick's own), struck once or thrice.
     * @return true if so
     */
    bool noise() const { return m_click == KickClickE::NOISE || m_click == KickClickE::CRACK; }
    /**
     * @brief Whether the noise is struck once more.
     * @param[in] n  samples since the kick's start
     * @return true if so
     */
    bool again( int64_t n ) const { return m_click == KickClickE::CRACK && ( n == m_again || n == 2 * m_again + 7 ); }
    /**
     * @brief The other clicks' next sample, about 0.8 at its peak.
     * @param[in,out] s      the stroke
     * @param[in]     env    the click's envelope, 1..0
     * @param[in,out] noise  the kick's noise
     * @return the sample
     */
    float click( State &s, float env, Rng &noise ) const
    {
        const auto sine = []( double phase ) { return static_cast<float>( std::sin( TwoPi * phase ) ); };
        float      y = 0.0f;
        switch ( m_click )
        {
        case KickClickE::TICK:
            y = sine( s.m_a );
            s.m_a += m_step * ( 1.0 + env );
            break;
        case KickClickE::WOOD:
            y = 0.55f * sine( s.m_a ) + 0.3f * env * sine( s.m_b ) + 0.25f * env * env * sine( s.m_c );
            s.m_a += 0.5 * m_step;
            s.m_b += 0.5 * 1.59 * m_step;
            s.m_c += 0.5 * 2.66 * m_step;
            break;
        case KickClickE::GRIT:
            s.m_a += m_step;
            if ( s.m_a >= 1.0 || s.m_held == 0.0f ) s.m_held = noise.bipolar();
            y = s.m_held;
            break;
        case KickClickE::SNAP:
            y = sine( s.m_a + 0.55 * env * sine( s.m_b ) );
            s.m_a += m_step;
            s.m_b += 1.41 * m_step;
            break;
        default: break;
        }
        s.m_a -= std::floor( s.m_a );
        s.m_b -= std::floor( s.m_b );
        s.m_c -= std::floor( s.m_c );
        return 0.8f * env * y;
    }
    /**
     * @brief The skin's next sample.
     * @param[in,out] s  the stroke
     * @return the sample
     */
    float skin( State &s ) const
    {
        if ( m_skin <= 0.0f || s.m_skinEnv < 1.0e-4f ) return 0.0f;
        const float y = static_cast<float>( std::sin( TwoPi * s.m_skin ) ) * s.m_skinEnv;
        s.m_skin += m_skinStep * ( 1.0 + 0.25 * s.m_skinEnv );
        s.m_skin -= std::floor( s.m_skin );
        s.m_skinEnv *= m_skinDecay;
        return 0.6f * m_skin * y;
    }

private:
    KickClickE m_click = KickClickE::NOISE;   ///< the click
    double     m_step = 0.05;                 ///< its tone, cycles per sample
    float      m_skin = 0.0f;                 ///< the skin's level
    double     m_skinStep = 0.01;             ///< its pitch, cycles per sample
    float      m_skinDecay = 0.99f;           ///< its decay per sample
    int        m_again = 250;                 ///< samples between two strokes of the crack
};

}   // namespace phos
