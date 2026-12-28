/**
 * @file PresetDraw.h
 * @brief What the preset banks' free draws need everywhere (27.12.2026): a preset's knobs by key, its dice, the second body and
 *        the motion for held sounds (PadLayer.h), and a step aside for every knob of a physical model or a drum.
 *
 * A group of a bank was a grid of eight values by eight over one source, so sixty-four presets were three or four sounds. A
 * draw keeps what makes the group and chooses the rest freely; which draws stand in the bank is decided by how they sound
 * (Tools/preset_select.py). What is free in a synth of its own stands with that generator's banks.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#pragma once
#include "phos/Dsp.h"
#include "phos/Params.h"
#include "phos/PadLayer.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace phos
{

/** @brief One preset while it is drawn: its synth's knobs by key, and the dice. */
class PresetDraw
{
public:
    /**
     * @param[in] p      the knobs, as the group sets them
     * @param[in] synth  the synth's key prefix ("pad"; "chords.rec_": a synth inside a module)
     * @param[in] r      the random numbers
     */
    PresetDraw( ParamStore &p, const std::string &synth, Rng &r )
        : m_p( p ), m_synth( synth.back() == '_' ? synth : synth + "." ), m_r( r )
    {
    }
    /**
     * @brief Whether the synth has a knob.
     * @param[in] key  the knob
     * @return true if so
     */
    bool has( const std::string &key ) const { return m_p.find( m_synth + key ) >= 0; }
    /**
     * @brief A knob's value.
     * @param[in] key  the knob
     * @return it, 0 where the synth has none
     */
    float get( const std::string &key ) const
    {
        const int id = m_p.find( m_synth + key );
        return id < 0 ? 0.0f : m_p.get( id );
    }
    /**
     * @brief Sets a knob, within its range; nothing where the synth has none.
     * @param[in] key  the knob
     * @param[in] value  its value
     */
    void set( const std::string &key, float value )
    {
        const int id = m_p.find( m_synth + key );
        if ( id < 0 ) return;
        const ParamDesc &d = m_p.desc( id );
        m_p.set( id, std::clamp( value, d.m_minValue, d.m_maxValue ) );
    }
    /**
     * @brief Whether a chance comes up.
     * @param[in] c  the chance, 0..1
     * @return true if so
     */
    bool chance( float c ) { return m_r.uniform() < c; }
    /**
     * @brief Evenly between two values.
     * @param[in] lo  the lower one
     * @param[in] hi  the upper one
     * @return the value
     */
    float between( float lo, float hi ) { return lo + ( hi - lo ) * m_r.uniform(); }
    /**
     * @brief Evenly between two values as an ear counts them.
     * @param[in] lo  the lower one
     * @param[in] hi  the upper one
     * @return the value
     */
    float ratio( float lo, float hi ) { return lo * std::pow( hi / lo, m_r.uniform() ); }
    /**
     * @brief One of the numbers under a limit.
     * @param[in] n  the limit
     * @return 0 .. n - 1
     */
    int below( int n ) { return m_r.below( n ); }
    /**
     * @brief The dice.
     * @return the random numbers
     */
    Rng &rng() { return m_r; }
    /**
     * @brief Multiplies a knob by a factor between two.
     * @param[in] key  the knob
     * @param[in] lo  the lower one
     * @param[in] hi  the upper one
     */
    void scale( const std::string &key, float lo, float hi ) { set( key, get( key ) * ratio( lo, hi ) ); }
    /**
     * @brief A free LFO on a free slot of the matrix.
     * @param[in] target  the matrix's target
     * @param[in] amount  how far
     * @param[in] hz      how fast
     */
    void move( int target, float amount, float hz )
    {
        bool used[5] = {};
        int  slot = 0;
        for ( int s = 1; s <= 8; ++s )
        {
            const int src = static_cast<int>( std::lround( get( "mx" + std::to_string( s ) + "_src" ) ) );
            if ( src >= 1 && src <= 4 ) used[src] = true;
            if ( src == 0 && slot == 0 ) slot = s;
        }
        const int lfo = !used[1] ? 1 : ( !used[2] ? 2 : ( !used[3] ? 3 : ( !used[4] ? 4 : 0 ) ) );
        if ( lfo == 0 || slot == 0 ) return;
        const std::string l = "lfo" + std::to_string( lfo ) + "_", m = "mx" + std::to_string( slot ) + "_";
        set( l + "rate", hz );
        set( l + "shape", static_cast<float>( below( 2 ) ) );
        set( l + "sync", 0.0f );
        set( m + "src", static_cast<float>( lfo ) );
        set( m + "dst", static_cast<float>( target ) );
        set( m + "amount", amount );
    }

private:
    ParamStore &m_p;       ///< the knobs
    std::string m_synth;   ///< the synth's prefix
    Rng        &m_r;       ///< the dice
};

/**
 * @brief A second body and a motion for a held sound.
 * @param[in,out] d      the preset
 * @param[in]     group  the group's name: a choir's group gets voices, a dark one the abyss
 * @param[in]     drone  a drone: the still and the deep ones
 */
inline void widenBody( PresetDraw &d, const std::string &group, bool drone )
{
    auto is = [&]( const char *word ) { return group.find( word ) != std::string::npos; };
    // Psytrance and trance lean on wide, deep, moving pads: the nebula, the abyss, the monks and the overtones come up most.
    std::vector<int> tones = drone ? std::vector<int>{ 3, 7, 11, 11, 12, 13, 13, 4, 15 }
                                   : std::vector<int>{ 1, 2, 3, 7, 8, 10, 11, 12, 12, 13, 14 };
    if ( is( "Choir" ) || is( "Vocal" ) || is( "Vowel" ) || is( "Soprano" ) || is( "Throat" ) || is( "Om" ) ||
         is( "Ritual" ) )
        tones = { 2, 2, 3, 3, 13, 10 };
    else if ( is( "Glass" ) || is( "Bell" ) || is( "Shimmer" ) || is( "FM" ) || is( "Metal" ) )
        tones = { 6, 6, 14, 14, 12, 8 };
    else if ( is( "Dark" ) || is( "Growl" ) || is( "Sub" ) || is( "Deep" ) || is( "Earth" ) || is( "Underwater" ) )
        tones = { 11, 11, 3, 7, 12, 5 };
    else if ( is( "Organ" ) || is( "Drawbar" ) || is( "Harmonium" ) || is( "Reed" ) || is( "Pedal" ) )
        tones = { 4, 4, 5, 15, 8 };
    else if ( is( "String" ) || is( "Cinematic" ) || is( "Warm" ) || is( "Lush" ) )
        tones = { 1, 1, 9, 5, 2 };
    int tone = tones[static_cast<size_t>( d.below( static_cast<int>( tones.size() ) ) )];
    if ( d.chance( 0.35f ) ) tone = 1 + d.below( PadToneCount - 1 );
    std::string recipe = std::string( PadToneNames[tone] ) + " " +
                         PadMotionNames[d.chance( 0.85f ) ? 1 + d.below( PadMotionCount - 1 ) : 0];
    if ( d.chance( 0.12f ) ) recipe += " air";
    if ( d.chance( 0.18f ) ) recipe += " dust";
    if ( d.chance( drone ? 0.3f : 0.18f ) ) recipe += " low";
    if ( d.chance( 0.1f ) ) recipe += " fast";
    PadLayerSettings b = padBody( recipe.c_str(), d.rng().uniform(), d.rng() );
    const float      share = d.rng().uniform();
    if ( share < 0.15f ) b.m_mix = 0.0f;
    if ( share > 0.85f ) b.m_mix = 1.0f;
    d.set( d.has( "body" ) ? "body" : "tone", static_cast<float>( b.m_mix > 0.0f ? b.m_tone : 0 ) );
    d.set( "tone_mix", b.m_mix );
    d.set( "tone_colour", b.m_colour );
    d.set( "tone_walk", b.m_walk );
    d.set( "tone_rate", b.m_walkHz );
    d.set( "dust", b.m_dust );
    d.set( "air", b.m_air );
    d.set( "low", b.m_low );
    d.set( "motion", static_cast<float>( b.m_motion ) );
    d.set( "motion_depth", b.m_depth );
    d.set( "motion_rate", b.m_rateHz );
    d.set( "motion_tint", b.m_tint );
}

/**
 * @brief What stands behind a piano (KeysFinish.h; 27.12.2026): the tone, a preamplifier, a tremolo, a low pass, and under
 *        every other one a pad.
 * @param[in,out] d      the piano's knobs
 * @param[in,out] body   the second body's, by the pads' names
 * @param[in]     group  the group's name
 * @param[in]     dirt   how far the preamplifier goes, 0..1
 */
inline void widenKeysFinish( PresetDraw &d, PresetDraw &body, const std::string &group, float dirt = 1.0f )
{
    d.set( "tone", d.chance( 0.3f ) ? 0.5f : d.between( 0.05f, 0.95f ) );
    d.set( "drive", d.chance( 0.4f ) ? d.between( 0.08f, 0.8f ) * dirt : 0.0f );
    d.set( "tremolo", d.chance( 0.25f ) ? d.between( 0.2f, 0.9f ) : 0.0f );
    d.set( "trem_rate", d.ratio( 0.15f, 8.0f ) );
    d.set( "cut", d.chance( 0.35f ) ? d.ratio( 700.0f, 7000.0f ) : 18000.0f );
    if ( !d.chance( 0.55f ) )
    {
        body.set( "tone", 0.0f );
        body.set( "motion", 0.0f );
        return;
    }
    widenBody( body, group, false );
    if ( body.get( "tone" ) > 0.5f ) body.set( "tone_mix", d.between( 0.12f, 0.6f ) );   // (it stays a piano)
    d.set( "body_attack", d.chance( 0.5f ) ? d.ratio( 8.0f, 120.0f ) : d.ratio( 120.0f, 2500.0f ) );
    d.set( "body_release", d.ratio( 150.0f, 4000.0f ) );
}

/**
 * @brief A kick: what strikes, the skin and the body's sweep and length, drawn wide round what its group is. Its place in the
 *        key, its level and its low cut stay the bank's affair (presetLeaves).
 * @param[in,out] d  the preset
 */
inline void widenKick( PresetDraw &d )
{
    if ( d.chance( 0.75f ) ) d.set( "click_type", static_cast<float>( d.below( 6 ) ) );
    d.set( "click_level", d.chance( 0.15f ) ? 0.0f : d.between( 0.1f, 1.0f ) );
    d.set( "click_tone", d.ratio( 700.0f, 9000.0f ) );
    d.set( "click_decay", d.ratio( 1.0f, 24.0f ) );
    if ( d.chance( 0.6f ) )
    {
        d.set( "knock", d.between( 0.2f, 1.0f ) );
        d.set( "knock_hz", d.ratio( 110.0f, 1300.0f ) );
        d.set( "knock_decay", d.ratio( 8.0f, 100.0f ) );
    }
    d.scale( "pitch_start", 0.5f, 2.2f );
    d.scale( "pitch_decay", 0.6f, 1.6f );
    d.scale( "punch_decay", 0.4f, 2.2f );
    d.set( "punch", d.between( 0.05f, 0.95f ) );
    d.scale( "amp_decay", 0.55f, 1.5f );
    d.scale( "amp_hold", 0.3f, 2.0f );
    d.set( "drive", d.between( 0.0f, 0.75f ) );
    d.set( "clip", d.chance( 0.35f ) ? 1.0f : 0.0f );
    d.set( "tone", d.ratio( 1200.0f, 15000.0f ) );
    if ( !d.has( "top_level" ) ) return;
    d.set( "top_level", d.chance( 0.25f ) ? -60.0f : d.between( -24.0f, -4.0f ) );
    d.set( "top_pitch", d.between( -14.0f, 0.0f ) );
    d.set( "top_decay", d.ratio( 25.0f, 260.0f ) );
    d.set( "top_drive", d.between( 0.0f, 0.9f ) );
    d.set( "top_cut", d.ratio( 150.0f, 900.0f ) );
    d.set( "dip", d.between( -9.0f, 0.0f ) );
    d.set( "dip_freq", d.ratio( 250.0f, 900.0f ) );
}

/**
 * @brief A brass section: the mute in the bell, the distance, the trombones an octave lower, the flutter tongue, how it
 *        is blown (27.12.2026).
 * @param[in,out] d  the preset
 */
inline void widenBrass( PresetDraw &d )
{
    d.set( "players", static_cast<float>( 1 + d.below( 4 ) ) );
    d.scale( "pressure", 0.6f, 1.6f );
    d.set( "brassiness", d.rng().uniform() );
    d.scale( "attack", 0.4f, 3.0f );
    d.scale( "release", 0.5f, 2.0f );
    d.scale( "vibrato", 0.3f, 2.5f );
    if ( d.chance( 0.65f ) ) d.set( "tone", d.ratio( 700.0f, 9000.0f ) );
    if ( d.chance( 0.4f ) )
    {
        d.set( "mute", d.between( 0.4f, 1.0f ) );
        d.set( "mute_hz", d.ratio( 380.0f, 1500.0f ) );
    }
    if ( d.chance( 0.4f ) ) d.set( "octave", d.between( 0.4f, 1.0f ) );
    if ( d.chance( 0.15f ) ) d.set( "growl", d.between( 0.3f, 1.0f ) );
}

/**
 * @brief Drums of a skin over a shell: from the kettle to the taiko, the pitch that falls, the snares (27.12.2026).
 * @param[in,out] d  the preset
 */
inline void widenTimpani( PresetDraw &d )
{
    d.scale( "hardness", 0.3f, 3.0f );
    d.scale( "decay", 0.4f, 1.8f );
    d.set( "strike", d.between( 0.1f, 0.9f ) );
    if ( d.chance( 0.6f ) ) d.set( "shell", d.chance( 0.4f ) ? 1.0f : d.rng().uniform() );
    if ( d.chance( 0.5f ) ) d.set( "fall", d.between( 0.5f, 9.0f ) );
    if ( d.chance( 0.35f ) )
    {
        d.set( "rattle", d.between( 0.15f, 1.0f ) );
        d.set( "rattle_hz", d.ratio( 1000.0f, 5500.0f ) );
    }
    if ( d.chance( 0.55f ) ) d.set( "tone", d.ratio( 350.0f, 6000.0f ) );
}

/**
 * @brief A sound of a physical model or a drum: every knob that goes smoothly, a third of them each time, a little away
 *        from where the group has it.
 * @param[in,out] p      the knobs
 * @param[in]     base   the module's first knob
 * @param[in]     count  how many it has
 * @param[in]     moves  whether knob k of the module may move
 * @param[in]     far    how far at most, of the knob's whole way
 * @param[in,out] r      the dice
 */
template <typename Moves>
void widenAny( ParamStore &p, int base, int count, Moves moves, float far, Rng &r )
{
    for ( int k = 0; k < count; ++k )
    {
        const CurveE curve = p.desc( base + k ).m_curve;
        const float  which = r.uniform(), way = 2.0f * r.uniform() - 1.0f;
        if ( which > 0.35f || !moves( k ) || ( curve != CurveE::LINEAR && curve != CurveE::LOG ) ) continue;
        p.setNormalised( base + k,
                         std::clamp( p.toNormalised( base + k, p.get( base + k ) ) + far * way, 0.0f, 1.0f ) );
    }
}

}   // namespace phos
