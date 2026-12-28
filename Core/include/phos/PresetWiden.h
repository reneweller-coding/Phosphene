/**
 * @file PresetWiden.h
 * @brief Free draws for the preset banks (27.12.2026): what a group says a sound is for, and any sound that fits it.
 *
 * A group of the bank was a grid of eight cutoffs by eight decays over one source, so sixty-four presets were three or four
 * sounds. A draw keeps what makes the group -- its envelopes' order, its modulation recipes, now and then its source -- and
 * chooses the rest freely: any wave between sine, triangle, saw and square, a pulse whose width moves, any table, a second
 * oscillator with a wave of its own, a sub, another filter, and for the pads and the drones a second body and a motion
 * (PadLayer.h). What then stands in the bank is chosen by how it sounds (Tools/preset_select.py), not by its number.
 * @note Shared by the generators; its home is in Parhelion: change it there, then run Tools/family/sync_shared.py.
 * @author Rene Weller
 */
#pragma once
#include "phos/Dsp.h"
#include "phos/Params.h"
#include "phos/PresetDraw.h"
#include "phos/Modulation.h"
#include "phos/PadLayer.h"
#include "phos/WaveTableFile.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace phos
{

/**
 * @brief A table's index: a built-in one, one chosen for the voice's lane, or a drawn one.
 * @param[in,out] d     the preset
 * @param[in]     lane  the voice's lane
 * @return the index
 */
inline float anyTable( PresetDraw &d, WaveTableLaneE lane )
{
    const float which = d.rng().uniform();
    if ( which < 0.3f ) return static_cast<float>( d.below( NumBuiltinWaveTables ) );
    if ( which < 0.6f ) return static_cast<float>( FirstDrawnWaveTable + d.below( NumDrawnWaveTables ) );
    const std::vector<int> t = waveTableLaneTables( lane );
    return t.empty() ? 0.0f : static_cast<float>( t[static_cast<size_t>( d.below( static_cast<int>( t.size() ) ) )] );
}

/**
 * @brief A sound of the polyphonic voices drawn freely over what its group sets.
 * @param[in,out] d      the preset
 * @param[in]     voice  the instance's name: lead, counter, arp, pluck, stab, pad, drone
 * @param[in]     group  the group's name
 */
inline void widenPoly( PresetDraw &d, const std::string &voice, const std::string &group )
{
    const bool drone = voice == "drone", held = voice == "pad" || drone, line = voice == "lead" || voice == "counter";
    const WaveTableLaneE lane = voice == "pad"       ? WaveTableLaneE::PAD
                                : voice == "drone"   ? WaveTableLaneE::DRONE
                                : voice == "lead"    ? WaveTableLaneE::LEAD
                                : voice == "counter" ? WaveTableLaneE::COUNTER
                                                     : WaveTableLaneE::ARP;
    const int            osc = static_cast<int>( std::lround( d.get( "osc" ) ) );
    const bool           strung = osc > static_cast<int>( PolyOscE::WAVETABLE );   // a plucked string stays one
    // The source: the group's own in half of them; else a basic wave or one between, a pulse that breathes, a table.
    const float source = d.rng().uniform();
    bool        pulse = false;
    if ( !strung && source < 0.17f )
    {
        d.set( "osc", static_cast<float>( PolyOscE::WAVETABLE ) );
        d.set( "table", 0.0f );
        d.set( "position", d.rng().uniform() );
        d.set( "pos_env", d.chance( 0.3f ) ? d.between( -0.6f, 0.6f ) : 0.0f );
    }
    else if ( !strung && source < 0.29f )
    {
        d.set( "osc", static_cast<float>( PolyOscE::VA ) );
        d.set( "wave", d.chance( 0.6f ) ? 1.0f : d.rng().uniform() );
        d.set( "pulse_width", d.between( 0.12f, 0.5f ) );
        pulse = true;
    }
    else if ( !strung && source < 0.5f )
    {
        d.set( "osc", static_cast<float>( PolyOscE::WAVETABLE ) );
        d.set( "table", anyTable( d, lane ) );
        d.set( "position", d.rng().uniform() );
        d.set( "pos_env", d.chance( 0.5f ) ? d.between( -0.7f, 0.7f ) : 0.0f );
        d.set( "pos_decay", d.ratio( 80.0f, 3000.0f ) );
    }
    // The rate is drawn before the amount, here and below, and in statements of their own: two draws among a call's arguments
    // have no order in C++, and Linux, macOS and Android take them the other way round than Windows (28.12.2026).
    if ( pulse )
    {
        const float hz = d.ratio( 0.1f, held ? 1.2f : 4.0f );
        d.move( 3, d.between( 0.15f, 0.4f ), hz );
    }
    d.set( "detune", held ? d.between( 0.05f, 0.6f ) : std::min( 0.9f, d.get( "detune" ) * d.ratio( 0.3f, 1.3f ) ) );
    d.set( "mix", d.between( 0.1f, 0.95f ) );
    // The second oscillator: another kind, often with a table of its own, an octave away or beside the first.
    if ( d.get( "osc2" ) < 0.5f && d.chance( 0.55f ) )
    {
        const float kind = d.rng().uniform(), apart = d.rng().uniform(), own = d.rng().uniform();
        d.set( "osc2", static_cast<float>( kind < 0.15f ? PolyOsc2E::SUPERSAW
                                                        : ( kind < 0.35f ? PolyOsc2E::VA : PolyOsc2E::WAVETABLE ) ) );
        d.set( "osc2_table", 1.0f + ( own < 0.45f ? 0.0f : ( own < 0.6f ? 3.0f : anyTable( d, lane ) ) ) );
        d.set( "osc2_position", d.rng().uniform() );
        d.set( "osc2_mix", d.between( 0.2f, 0.75f ) );
        d.set( "osc2_interval",
               apart < 0.4f ? 3.0f : ( apart < 0.7f ? 1.0f : 5.0f ) );   // unison, an octave under or over
        d.set( "osc2_detune", d.between( 0.0f, 8.0f ) );
    }
    if ( d.chance( held ? 0.25f : 0.3f ) )
    {
        d.set( "sub", d.between( 0.25f, 0.9f ) );
        d.set( "sub_wave", static_cast<float>( d.below( 4 ) ) );
    }
    // The filter: the group's, or another's low pass; the cutoff up to an octave and a half away.
    if ( d.chance( 0.35f ) )
    {
        d.set( "filter_model", static_cast<float>( d.below( 10 ) ) );
        d.set( "filter_mode", 0.0f );
    }
    d.scale( "cutoff", held ? 0.3f : 0.45f, held ? 1.6f : 1.9f );
    d.set( "resonance", d.get( "resonance" ) + d.between( -0.25f, 0.25f ) );
    d.scale( "env_amount", 0.5f, 1.7f );
    d.scale( "filter_decay", 0.4f, 2.5f );
    if ( d.chance( 0.5f ) )
    {
        const float hz = d.ratio( held ? 0.03f : 0.1f, held ? 0.6f : 4.0f );
        d.move( 6, d.between( 0.04f, held ? 0.25f : 0.14f ), hz );
    }
    if ( d.chance( 0.35f ) )
    {
        const float hz = d.ratio( 0.05f, 1.5f );
        d.move( 4, d.between( 0.1f, 0.45f ), hz );
    }
    if ( held )
    {
        d.set( "amp_attack", drone ? d.ratio( 200.0f, 4000.0f ) : d.ratio( 20.0f, 2500.0f ) );
        d.set( "amp_release", d.ratio( 500.0f, 5000.0f ) );
        if ( d.chance( 0.35f ) )
        {
            d.set( "filt_attack", d.ratio( 100.0f, 4000.0f ) );
            d.set( "filt_sustain", d.rng().uniform() );
        }
        widenBody( d, group, drone );
        return;
    }
    if ( line )
    {
        if ( d.chance( 0.35f ) ) d.set( "amp_attack", d.ratio( 2.0f, 90.0f ) );
        if ( d.chance( 0.3f ) ) d.set( "amp_sustain", d.between( 0.25f, 1.0f ) );
    }
    else
    {
        d.scale( "amp_decay", 0.5f, 2.2f );
        if ( d.chance( 0.25f ) ) d.set( "amp_sustain", d.between( 0.0f, 0.5f ) );
    }
    // What no draw of a line or a stab had used (27.12.2026, found by the knob check): the second body, which follows the
    // voice's envelope, so a struck sound gets struck glass and a line a choir's breath; under the voice, never in its place.
    if ( !strung && d.chance( 0.35f ) )
    {
        widenBody( d, group, false );
        d.set( "tone_mix", d.between( 0.2f, 0.6f ) );
        d.set( "dust", 0.5f * d.get( "dust" ) );
        d.set( "low", 0.0f );
        if ( d.chance( 0.5f ) ) d.set( "motion", 0.0f );
    }
    // The filter that opens slowly or stays open, and the disperser's liquid chirp.
    if ( d.chance( 0.3f ) )
    {
        d.set( "filt_attack", d.ratio( 3.0f, line ? 200.0f : 60.0f ) );
        d.set( "filt_sustain", d.between( 0.1f, 0.7f ) );
        d.set( "filt_release", d.ratio( 60.0f, 1500.0f ) );
    }
    if ( d.chance( 0.12f ) )
    {
        d.set( "disperse", static_cast<float>( 2 + d.below( 20 ) ) );
        d.set( "disperse_freq", d.ratio( 300.0f, 4000.0f ) );
    }
}

constexpr int SwellDraws = 160;   ///< the pads' and the drones' draws from here on open their filter slowly

/**
 * @brief Lets a pitch sweep land: the modulation envelope's release goes on at the speed of its decay (five thirds of it),
 *        and the sweep is no longer than it may be. The groups name the two knobs as one turn; a free draw turns every knob
 *        by itself, and a note let go of halfway stayed beside its pitch through the whole tail (28.12.2026, 544 of
 *        Phosphene's 559 sweeping presets). Nothing where the envelope does not move the pitch.
 * @param[in,out] d        the preset, after everything else has been drawn
 * @param[in]     longest  the longest decay, ms
 */
inline void landSweep( PresetDraw &d, float longest )
{
    for ( int s = 1; s <= 8; ++s )
    {
        const std::string slot = "mx" + std::to_string( s );
        if ( d.get( slot + "_src" ) != static_cast<float>( ModSourceE::MOD_ENV ) ||
             d.get( slot + "_dst" ) != static_cast<float>( ModDestE::PITCH ) || d.get( slot + "_amount" ) == 0.0f )
            continue;
        d.set( "menv_decay", std::min( longest, d.get( "menv_decay" ) ) );
        d.set( "menv_release", d.get( "menv_decay" ) * 5.0f / 3.0f );
        return;
    }
}

/**
 * @brief A pad or a drone whose filter opens slowly and closes again: five groups in thirty-two had given it any way to go
 *        (27.12.2026, found by the knob check), and a slow opening is what a deep pad lives from.
 * @param[in,out] d      the preset, drawn by widenPoly()
 * @param[in]     drone  a drone: slower, and less far
 */
inline void widenSwell( PresetDraw &d, bool drone )
{
    const float octaves = d.between( 0.6f, drone ? 2.5f : 3.5f );
    d.set( "env_amount", octaves );
    // It starts under the group's cutoff, so that it opens to about there and not far over it.
    d.set( "cutoff", std::max( 90.0f, d.get( "cutoff" ) * std::pow( 2.0f, -octaves * d.between( 0.5f, 0.9f ) ) ) );
    d.set( "filt_attack", d.ratio( drone ? 400.0f : 120.0f, 4000.0f ) );
    d.set( "filter_decay", d.ratio( 400.0f, 6000.0f ) );
    d.set( "filt_sustain", d.between( 0.1f, 1.0f ) );
    d.set( "filt_release", d.ratio( 300.0f, 6000.0f ) );
}

/**
 * @brief A sound of a mono synth -- a bass, the acid -- drawn freely over what its group sets.
 * @param[in,out] d      the preset
 * @param[in]     voice  the synth's name: bass, acid
 */
inline void widenMono( PresetDraw &d, const std::string &voice )
{
    const bool acid = voice == "acid";
    if ( d.chance( 0.6f ) ) d.set( "wave", d.rng().uniform() );
    if ( d.chance( 0.6f ) ) d.set( "pulse_width", d.between( 0.12f, 0.5f ) );
    if ( d.chance( 0.5f ) ) d.set( "sub", d.between( 0.0f, 0.7f ) );
    if ( d.chance( 0.5f ) ) d.set( "sub_osc", d.between( 0.0f, 0.8f ) );
    // The wavetables (MonoWaves.h): in the oscillator's place, or beside it at an octave or a unison -- under an acid line an
    // octave below is its sub.
    const WaveTableLaneE lane = static_cast<WaveTableLaneE>( d.below( NumWaveTableLanes ) );
    const bool           table = d.chance( acid ? 0.35f : 0.5f ), second = d.chance( 0.45f );
    if ( table )
    {
        d.set( "table", 1.0f + anyTable( d, lane ) );
        d.set( "table_pos", d.rng().uniform() );
    }
    if ( second )
    {
        const float apart = d.rng().uniform();
        d.set( "wave2", 1.0f + anyTable( d, lane ) );
        d.set( "position2", d.rng().uniform() );
        d.set( "osc2_pitch", apart < 0.35f ? 1.0f : ( apart < 0.7f ? 2.0f : ( apart < 0.85f ? 0.0f : 3.0f ) ) );
        d.set( "osc_mix", d.between( 0.2f, 0.7f ) );
        if ( table && d.chance( 0.35f ) ) d.set( "fm", d.between( 0.1f, 0.8f ) );
    }
    if ( table || second )
    {
        d.set( "scan", d.chance( 0.35f ) ? 0.0f : d.between( 0.1f, 0.8f ) );
        d.set( "scan_hz", d.ratio( 0.03f, 4.0f ) );
    }
    d.set( "sub_wave", static_cast<float>( d.below( 4 ) ) );
    d.scale( "cutoff", 0.45f, 2.0f );
    d.set( "resonance", d.get( "resonance" ) + d.between( -0.25f, acid ? 0.15f : 0.25f ) );
    d.scale( "env_amount", 0.5f, 1.6f );
    d.scale( "filter_decay", 0.4f, 2.5f );
    d.scale( "decay", 0.4f, 2.5f );
    d.scale( "amp_decay", 0.5f, 2.2f );
    if ( !acid && d.chance( 0.35f ) ) d.set( "amp_sustain", d.between( 0.0f, 0.9f ) );
    d.set( "drive", d.get( "drive" ) + d.between( -0.35f, 0.35f ) );
    d.set( "bite", d.rng().uniform() );
    d.scale( "bite_cutoff", 0.5f, 2.5f );
    d.set( "bite_drive", d.rng().uniform() );
    d.set( "bite_resonance", d.between( 0.0f, 0.7f ) );
    if ( acid )
    {
        d.set( "comb_mix", d.chance( 0.4f ) ? 0.0f : d.rng().uniform() );
        d.set( "comb_feedback", d.between( 0.3f, 0.95f ) );
        if ( d.chance( 0.3f ) ) d.set( "squelch", 1.0f );
        d.set( "squelch_start", d.ratio( 3.0f, 28.0f ) );
        d.set( "squelch_time", d.ratio( 8.0f, 90.0f ) );
        if ( d.chance( 0.3f ) ) d.set( "disperse", static_cast<float>( d.below( 33 ) ) );
        d.set( "disperse_freq", d.ratio( 300.0f, 4000.0f ) );
    }
    if ( d.chance( 0.4f ) )
    {
        // Any filter but the last, which is a comb in one list and out of tune with every note under it.
        const float model = static_cast<float>( d.below( 9 ) );
        d.set( "filter_model", model );
        d.set( "filter_mode", d.chance( 0.75f ) ? 0.0f : d.between( 0.1f, acid ? 0.6f : 0.35f ) );
        d.set( "filter", model );
    }
    // The filter's envelope that opens, or stays open (27.12.2026: no draw had used it, so its release did nothing).
    if ( d.chance( 0.25f ) ) d.set( "filt_attack", d.ratio( 4.0f, 140.0f ) );
    if ( d.chance( 0.3f ) ) d.set( "filt_sustain", d.between( 0.1f, 0.7f ) );
    d.set( "filt_release", d.ratio( 40.0f, 1200.0f ) );
}

}   // namespace phos
