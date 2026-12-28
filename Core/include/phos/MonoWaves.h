/**
 * @file MonoWaves.h
 * @brief What a mono synth has beside its saw and pulse (27.12.2026): any wavetable of the poly voices in their place, a second
 *        oscillator with a table of its own at an interval, phase modulation of the one by the other, and a slow walk through
 *        the tables.
 *
 * The bass and the acid knew one oscillator between a saw and a pulse, so their banks were that one sound with its filter
 * turned. A walk goes on across the notes: a rolling bass moves over its bars, not anew with every sixteenth. The second
 * oscillator starts every note where the first does, so that the notes of a line are alike, and stands two cents beside it.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#pragma once
#include "phos/Params.h"
#include "phos/WaveTableFile.h"
#include <algorithm>
#include <cmath>

namespace phos
{

/** @brief One voice's further oscillators. */
class MonoWaves
{
public:
    /**
     * @brief Takes the knobs.
     * @param[in] v  the module's values from its first waves:: knob on
     */
    void set( const float *v )
    {
        static constexpr int Semis[] = { -12, 0, 12, 19, 24 };
        auto pick = [&]( int k, int top ) { return std::clamp( static_cast<int>( std::lround( v[k] ) ), 0, top ); };
        const int first = pick( waves::TABLE, NumWaveTables ), second = pick( waves::WAVE2, NumWaveTables );
        m_first = first > 0 ? &waveTable( first - 1 ) : nullptr;
        m_second = second > 0 ? &waveTable( second - 1 ) : nullptr;
        m_position = v[waves::TABLE_POS];
        m_position2 = v[waves::POSITION2];
        m_scan = v[waves::SCAN];
        m_scanHz = v[waves::SCAN_HZ];
        m_ratio = std::exp2( ( Semis[pick( waves::OSC2_PITCH, 4 )] + 0.02 ) / 12.0 );
        const float mix = m_second != nullptr ? 1.5707963f * std::clamp( v[waves::OSC_MIX], 0.0f, 1.0f ) : 0.0f;
        m_gain1 = std::cos( mix );
        m_gain2 = std::sin( mix );
        m_fm = 0.4f * v[waves::FM];
    }
    /**
     * @brief Whether anything here is heard.
     * @return true if so
     */
    bool on() const { return m_first != nullptr || m_second != nullptr; }
    /**
     * @brief A note begins from a phase.
     * @param[in] phase  both oscillators' phase, cycles
     */
    void restart( double phase ) { m_phase1 = m_phase2 = phase - std::floor( phase ); }
    /**
     * @brief The slow things, every few samples.
     * @param[in] hz       the voice's frequency
     * @param[in] sr       the rate tick() is called at
     * @param[in] samples  how many ticks until the next call
     */
    void control( double hz, double sr, int samples )
    {
        m_step = hz / sr;
        m_walk += m_scanHz * samples / sr;
        m_walk -= std::floor( m_walk );
        const float by = 0.5f * m_scan * std::sin( 6.2831853f * static_cast<float>( m_walk ) );
        m_at1 = std::clamp( m_position + by, 0.0f, 1.0f );
        m_at2 = std::clamp( m_position2 - by, 0.0f, 1.0f );   // the two walk against each other
        if ( m_first != nullptr ) m_level1 = waveLevelFor( hz * ( 1.0 + 2.0 * m_fm ), sr, m_level1 );
        if ( m_second != nullptr ) m_level2 = waveLevelFor( hz * m_ratio, sr, m_level2 );
    }
    /**
     * @brief The next sample.
     * @param[in] x  the synth's own oscillator, taken where no table stands in its place
     * @return both oscillators mixed
     */
    float tick( float x )
    {
        float second = 0.0f;
        if ( m_second != nullptr )
        {
            second = Level * m_second->sampleAt( std::max( 0, m_level2 ), m_at2, m_phase2 );
            m_phase2 += m_step * m_ratio;
            m_phase2 -= std::floor( m_phase2 );
        }
        if ( m_first != nullptr )
        {
            double p = m_phase1 + static_cast<double>( m_fm * second );
            p -= std::floor( p );
            x = Level * m_first->sampleAt( std::max( 0, m_level1 ), m_at1, p );
            m_phase1 += m_step;
            m_phase1 -= std::floor( m_phase1 );
        }
        return m_gain1 * x + m_gain2 * second;
    }

private:
    static constexpr float Level = 1.63f;         ///< a table's 0.354 rms at a saw's 0.577
    const WaveTable       *m_first = nullptr;     ///< the first oscillator's table
    const WaveTable       *m_second = nullptr;    ///< the second's
    double                 m_phase1 = 0.0;        ///< their phases, cycles
    double                 m_phase2 = 0.0;        ///< ...
    double                 m_step = 0.0;          ///< the first's step
    double                 m_ratio = 1.0011559;   ///< the second's over it
    double                 m_walk = 0.0;          ///< the walk, cycles
    float                  m_scan = 0.0f;         ///< how far it goes
    float                  m_scanHz = 0.1f;       ///< how fast
    float                  m_position = 0.0f;     ///< the places in the tables as set
    float                  m_position2 = 0.0f;    ///< ...
    float                  m_at1 = 0.0f;          ///< ... and now
    float                  m_at2 = 0.0f;          ///< ...
    int                    m_level1 = -1;         ///< the tables' resolutions
    int                    m_level2 = -1;         ///< ...
    float                  m_fm = 0.0f;           ///< the phase modulation, cycles
    float                  m_gain1 = 1.0f;        ///< the mixer
    float                  m_gain2 = 0.0f;        ///< ...
};

}   // namespace phos
