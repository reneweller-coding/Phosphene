/**
 * @file selftest_modulation.cpp
 * @brief The self test's checks of the filter models and the synths' own modulation (26.09.2026; Filters.h,
 *        Modulation.h): every model sounds and holds its level, the modulation keeps the render independent of the
 *        host's blocks, a synced LFO sits on the beat, and the filter envelope's sustain holds the filter open.
 *
 * The lanes of the models and the matrix are compared bit for bit against the scalar engine in phos_vectest
 * (testPolyModels); these are the behaviours on top.
 * @author Rene Weller
 */
#include "SelfTestHelpers.h"
#include "PresetPool.h"
#include "phos/SoundPresets.h"
#include "phos/PadLayer.h"
#include "phos/Loudness.h"
#include "phos/Fft.h"
#include <cstring>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <thread>
#include <atomic>
#include <set>

using namespace phos;

namespace phostest
{

namespace
{

/**
 * @brief Renders @p notes through a whole engine with @p settings, in blocks of @p block samples; left channel.
 * @param[in] settings  the key=value lines
 * @param[in] notes     the notes
 * @param[in] seconds   the seconds rendered
 * @param[in] block     the block size
 * @param[in] controls  the score's control events, none
 * @return the left channel
 */
std::vector<float> renderBlocks( const std::string &settings, const std::vector<NoteEvent> &notes, double seconds,
                                 int block, const std::vector<ControlEvent> &controls = {} )
{
    auto e = std::make_unique<Engine>();
    e->prepare( 48000.0, block );
    e->params().parseText( ( "mix.kick_mute=1 mix.perc_mute=1 master.limiter=Off master.clipper=Off master.clip=Off "
                             "master.comp_ratio=1 fx.hall_return=-36 fx.room_return=-36 fx.plate_return=-36 " +
                             settings )
                               .c_str() );
    std::vector<NoteEvent> sorted = notes;
    std::stable_sort( sorted.begin(), sorted.end(),
                      []( const NoteEvent &x, const NoteEvent &y ) { return x.m_beat < y.m_beat; } );
    for ( const ControlEvent &c : controls ) e->pushControl( c );
    for ( const NoteEvent &n : sorted ) e->pushEvent( n );
    std::vector<float> L( static_cast<size_t>( 48000.0 * seconds ) ), R( L.size() );
    for ( size_t done = 0; done < L.size(); )
    {
        const int n = static_cast<int>( std::min<size_t>( static_cast<size_t>( block ), L.size() - done ) );
        e->process( L.data() + done, R.data() + done, n );
        done += static_cast<size_t>( n );
    }
    return L;
}

/**
 * @brief RMS of @p y over samples [a, b), dB.
 * @param[in] y  the samples
 * @param[in] a  the first sample
 * @param[in] b  the end sample
 * @return the RMS in dB
 */
double rmsDb( const std::vector<float> &y, double a, double b )
{
    double s = 0.0;
    size_t n = 0;
    for ( size_t i = static_cast<size_t>( std::max( 0.0, a ) ); i < static_cast<size_t>( b ) && i < y.size(); ++i )
    {
        s += static_cast<double>( y[i] ) * y[i];
        ++n;
    }
    return 10.0 * std::log10( std::max( s / static_cast<double>( std::max<size_t>( n, 1 ) ), 1e-30 ) );
}

/**
 * @brief One note of @p part.
 * @param[in] part    the part
 * @param[in] beat    the start in beats
 * @param[in] length  the length in beats
 * @param[in] pitch   the MIDI note
 * @return the note
 */
NoteEvent note( PartE part, double beat, float length, int pitch )
{
    NoteEvent n;
    n.m_part = part;
    n.m_beat = beat;
    n.m_length = length;
    n.m_pitch = static_cast<uint8_t>( pitch );
    n.m_velocity = 100;
    return n;
}

}   // namespace

/**
 * @brief Filter models, part `.levels`: every model of the lead and the bass sounds, stays finite and holds the level
 *        of the synth's own filter within a few dB -- the calibration of Poly.cpp (TrimA/B) and the bass's drive.
 */
void testFilterModelsLevels()
{
    section( "filter models: every model sounds, stays finite and near the synth's own filter's level" );
    std::vector<NoteEvent> leads, basses;
    for ( int b = 0; b < 16; ++b )
    {
        leads.push_back( note( PartE::LEAD, b, 0.5f, 62 + ( b % 4 ) * 3 ) );
        basses.push_back( note( PartE::BASS, b + 0.5, 0.25f, 38 ) );
    }
    std::string worst;
    int         bad = 0;
    for ( const char *part : { "lead", "bass" } )
    {
        const bool lead = std::string( part ) == "lead";
        double     ref = 0.0;
        for ( int m = 0; m < VoiceFilterModels; ++m )
        {
            const std::string        s = fmt( "mix.%s=1 %s.filter_model=%d %s.resonance=0.45 %s.delay_send=0",
                                              lead ? "bass_mute" : "lead_mute", part, m, part, part );
            const std::vector<float> y = renderBlocks( s, lead ? leads : basses, 7.0, 256 );
            bool                     finite = true;
            for ( float x : y ) finite = finite && std::isfinite( x );
            const double r = rmsDb( y, 0.5 * 48000, 6.5 * 48000 );
            if ( m == 0 ) ref = r;
            const double d = r - ref;
            worst += fmt( " %s %d %+.2f%s;", part, m, d, finite ? "" : " (not finite)" );
            if ( !finite || r < -80.0 || std::fabs( d ) > ( lead ? 2.0 : 1.5 ) ) ++bad;
        }
    }
    check( bad == 0,
           "nine models of the lead within 2 dB, of the bass within 1.5 dB of the synth's own filter, all finite",
           fmt( "resonance 0.45, dB against model 0:%s", worst.c_str() ) );
}

/**
 * @brief Modulation, part `.blockSize`: with every synth's matrix moving, a render in blocks of 37 samples is the render
 *        in blocks of 512, bit for bit -- the envelope per sample, the matrix on the absolute 16-sample grid, the synced
 *        LFOs on the beat.
 */
void testModulationBlockSize()
{
    section( "modulation: independent of the host's blocks" );
    const std::string s =
        "compose.track_bars=32 compose.acid_amount=1 compose.lead_amount=1 "
        "lead.filter_model=5 lead.filt_attack=20 lead.filt_sustain=0.4 lead.lfo1_sync=6 lead.lfo2_rate=2.3 lead.lfo2_shape=6 "
        "lead.menv_decay=400 lead.mx1_src=1 lead.mx1_dst=6 lead.mx1_amount=0.5 lead.mx2_src=2 lead.mx2_dst=8 lead.mx2_amount=0.7 "
        "lead.mx3_src=5 lead.mx3_dst=1 lead.mx3_amount=0.1 lead.mx4_src=9 lead.mx4_dst=10 lead.mx4_amount=0.5 "
        "bass.filter_model=2 bass.lfo1_sync=7 bass.mx1_src=1 bass.mx1_dst=2 bass.mx1_amount=0.3 bass.mx2_src=5 bass.mx2_dst=3 bass.mx2_amount=0.4 "
        "acid.lfo1_sync=5 acid.mx1_src=1 acid.mx1_dst=2 acid.mx1_amount=0.3 acid.mx2_src=2 acid.mx2_dst=5 acid.mx2_amount=0.6";
    // Through the conductor, as testMelodyBlockSize: the path every render takes.
    std::vector<std::vector<float>> r;
    for ( int block : { 37, 512, 4096 } )
    {
        auto e = std::make_unique<Engine>();
        e->prepare( 48000.0, block );
        e->params().parseText( s.c_str() );
        Composer cb( 21 );
        r.push_back( renderEngine( *e, cb, 20.0 * BeatsPerBar, block, 48000.0 ) );
    }
    int    differ = 0;
    double energy = 0.0;
    for ( size_t k = 1; k < r.size(); ++k )
        for ( size_t i = 0; i < r[0].size() && i < r[k].size(); ++i )
            if ( std::memcmp( &r[0][i], &r[k][i], sizeof( float ) ) != 0 ) ++differ;
    for ( float x : r[0] ) energy += static_cast<double>( x ) * x;
    check( differ == 0 && energy > 1.0,
           "lead, bass and acid with their matrices: blocks of 37, 512 and 4096 samples, bit for bit",
           fmt( "%d differing samples, energy %.1f", differ, energy ) );
}

/**
 * @brief Modulation, part `.sync`: an LFO synced to quarters (a square on the level, amount 1) opens the first half of
 *        every beat and shuts the second -- on the beat, whatever the note's own start.
 */
void testModulationSync()
{
    section( "modulation: a synced LFO sits on the beat" );
    const double             beat = 60.0 / 145.0 * 48000.0;
    std::vector<NoteEvent>   notes{ note( PartE::PAD, 0.37, 12.0f, 60 ) };
    const std::vector<float> y = renderBlocks(
        "mix.bass_mute=1 pad.amp_attack=1 pad.amp_sustain=1 pad.delay_send=0 pad.lfo1_shape=4 pad.lfo1_sync=5 "
        "pad.mx1_src=1 pad.mx1_dst=9 pad.mx1_amount=1 pad.gate=0",
        notes, 6.0, 256 );
    double worst = 1e9;
    for ( int b = 2; b < 10; ++b )
    {
        const double open = rmsDb( y, ( b + 0.1 ) * beat, ( b + 0.4 ) * beat );
        const double shut = rmsDb( y, ( b + 0.6 ) * beat, ( b + 0.9 ) * beat );
        worst = std::min( worst, open - shut );
    }
    check( worst > 20.0, "every beat's first half open, its second shut (a square on the level, synced to quarters)",
           fmt( "the smallest difference of eight beats %.1f dB", worst ) );
}

/**
 * @brief Modulation, part `.filterAdsr`: the filter envelope's sustain holds the filter open where the exponential
 *        decay closes it, and attack at its minimum with sustain 0 is the exponential decay itself.
 */
void testModulationFilterAdsr()
{
    section( "modulation: the filter envelope as an ADSR" );
    const double           beat = 60.0 / 145.0 * 48000.0;
    std::vector<NoteEvent> notes{ note( PartE::LEAD, 0.0, 6.0f, 57 ) };
    auto                   bright = [&]( const char *s )
    {
        const std::vector<float> y =
            renderBlocks( std::string( "mix.bass_mute=1 lead.amp_sustain=1 lead.delay_send=0 lead.cutoff=300 "
                                       "lead.env_amount=4 lead.filter_decay=150 lead.lfo_cutoff=0 " ) +
                              s,
                          notes, 4.0, 256 );
        // The level of the late part of the note: the filter's opening is what reaches it.
        return rmsDb( y, 3.0 * beat, 5.0 * beat );
    };
    const double decay = bright( "" );
    const double compat = bright( "lead.filt_attack=0.1 lead.filt_sustain=0 lead.filt_release=900" );
    const double held = bright( "lead.filt_sustain=0.6" );
    check(
        held - decay > 3.0 && std::fabs( compat - decay ) < 1e-9,
        "sustain 0.6 keeps the filter open (the late part of a held note louder), attack at its minimum and sustain 0 is the decay",
        fmt( "late level with sustain %.1f dB, with the decay %.1f dB, the decay written as an ADSR %+.3g dB off", held,
             decay, compat - decay ) );
}

/**
 * @brief Modulation, part `.display`: the live ring's values (Engine::playedValues, 26.09.2026) carry the modulation of the
 *        voice one hears -- an LFO on the table position moves the position shown, and a knob nothing modulates stays as
 *        it stands.
 */
void testModulationDisplay()
{
    section( "modulation: the live ring shows what the LFO does" );
    auto e = std::make_unique<Engine>();
    e->prepare( 48000.0, 512 );
    e->params().parseText( "mix.kick_mute=1 mix.bass_mute=1 lead.osc=Wavetable lead.position=0.5 lead.lfo1_rate=2 "
                           "lead.mx1_src=LFO 1 lead.mx1_dst=Table Position lead.mx1_amount=0.3" );
    e->pushEvent( note( PartE::LEAD, 0.0, 8.0f, 60 ) );
    const ParamStore &p = e->params();
    const int pos = p.base( ModuleE::POLY, 0 ) + poly::POSITION, cut = p.base( ModuleE::POLY, 0 ) + poly::CUTOFF;
    std::vector<float> L( 512 ), R( 512 ), shown( static_cast<size_t>( p.count() ) );
    double             lo = 1.0, hi = 0.0, cutOff = 0.0;
    for ( int b = 0; b < 200; ++b )
    {   // about two seconds: four LFO cycles
        e->process( L.data(), R.data(), 512 );
        e->playedValues( shown.data() );
        lo = std::min( lo, static_cast<double>( shown[static_cast<size_t>( pos )] ) );
        hi = std::max( hi, static_cast<double>( shown[static_cast<size_t>( pos )] ) );
        cutOff = std::max(
            cutOff, std::fabs( static_cast<double>( shown[static_cast<size_t>( cut )] - e->effective( cut ) ) ) );
    }
    check( hi - lo > 0.4 && lo < 0.5 && hi > 0.5 && cutOff == 0.0,
           "an LFO of amount 0.3 on the table position swings the position shown around the knob; the cutoff stays put",
           fmt( "position shown %.3f .. %.3f around 0.5, cutoff off its knob by at most %.3g", lo, hi, cutOff ) );
}

/**
 * @brief What a sound is like, as numbers (Tools/presets/variety.py compares the groups by them): the level of 84 bands of
 *        a semitone from 65 Hz against the loudest -- the phrase's notes stay the same, so its partials show --, and how
 *        far each of 24 bands of a third of an octave moves in time, both in dB.
 * @param[in] sound  the sound, mono at 48 kHz
 * @return 84 levels, then 24 deviations
 */
std::vector<double> soundFeatures( const std::vector<float> &sound )
{
    std::vector<double> out;
    auto                analyse = [&sound]( int size, int hop, int bands, double perOctave, std::vector<double> &power,
                                            std::vector<double> &moves )
    {
        const Fft                         fft( size );
        std::vector<std::complex<double>> buf( static_cast<size_t>( size ) );
        std::vector<double>               mean( static_cast<size_t>( bands ), 0.0 ), square = mean, band = mean;
        power = mean;
        moves = mean;
        int frames = 0;
        for ( size_t at = 0; at + static_cast<size_t>( size ) <= sound.size();
              at += static_cast<size_t>( hop ), ++frames )
        {
            for ( int i = 0; i < size; ++i )
                buf[static_cast<size_t>( i )] =
                    sound[at + static_cast<size_t>( i )] * ( 0.5 - 0.5 * std::cos( 6.283185307 * i / size ) );
            fft.transform( buf, false );
            std::fill( band.begin(), band.end(), 0.0 );
            for ( int k = 1; k < size / 2; ++k )
            {
                const int b = static_cast<int>( std::floor( perOctave * std::log2( k * 48000.0 / size / 65.0 ) ) );
                if ( b >= 0 && b < bands ) band[static_cast<size_t>( b )] += std::norm( buf[static_cast<size_t>( k )] );
            }
            for ( size_t b = 0; b < band.size(); ++b )
            {
                const double db = 10.0 * std::log10( band[b] + 1e-6 );
                mean[b] += db;
                square[b] += db * db;
                power[b] += band[b];
            }
        }
        const double n = std::max( 1, frames ), top = *std::max_element( power.begin(), power.end() ) + 1e-9;
        for ( size_t b = 0; b < band.size(); ++b )
        {
            power[b] = std::max( -60.0, 10.0 * std::log10( power[b] / top + 1e-9 ) );
            moves[b] = std::sqrt( std::max( 0.0, square[b] / n - mean[b] * mean[b] / ( n * n ) ) );
        }
    };
    std::vector<double> levels, moves, unused;
    analyse( 8192, 4096, 84, 12.0, levels, unused );
    analyse( 2048, 1024, 24, 3.0, unused, moves );
    out.insert( out.end(), levels.begin(), levels.end() );
    out.insert( out.end(), moves.begin(), moves.end() );
    return out;
}

/** @brief A synth whose presets are chosen by ear (POOL_SYNTH: its place here, the order of the trims). */
struct PooledSynth
{
    const char *m_name;       ///< its table in PresetPicks.inl
    ModuleE     m_module;     ///< the module
    int         m_instance;   ///< the instance
    PartE       m_part;       ///< the part that plays it
    pool::PlayE m_play;       ///< the phrase
    int         m_base;       ///< its lowest note
    const char *m_key;        ///< its knobs' prefix
};
/** @brief The banks whose drafts are played and measured. */
const PooledSynth PooledSynths[] = {
    { "Kick", ModuleE::KICK, 0, PartE::KICK, pool::PlayE::SEQUENCE, 36, "kick" },
    { "Bass", ModuleE::BASS, 0, PartE::BASS, pool::PlayE::BASS, 40, "bass" },
    { "Acid", ModuleE::ACID, 0, PartE::ACID, pool::PlayE::ACID, 48, "acid" },
    { "Lead", ModuleE::POLY, 0, PartE::LEAD, pool::PlayE::LINE, 60, "lead" },
    { "Counter", ModuleE::POLY, 1, PartE::COUNTER, pool::PlayE::LINE, 60, "counter" },
    { "Arp", ModuleE::POLY, 2, PartE::ARP, pool::PlayE::SEQUENCE, 57, "arp" },
    { "Stab", ModuleE::POLY, 3, PartE::STAB, pool::PlayE::SEQUENCE, 57, "stab" },
    { "Pad", ModuleE::POLY, 4, PartE::PAD, pool::PlayE::CHORD, 48, "pad" },
    { "Drone", ModuleE::POLY, 5, PartE::DRONE, pool::PlayE::DRONE, 40, "drone" },
};

/**
 * @brief Plays a sound of the bank, the synth alone (Engine::setDry), its delay shut.
 * @param[in]  s      the sound
 * @param[in]  key    the synth's prefix
 * @param[in]  notes  what it plays, in beats at 120
 * @param[out] l      left
 * @param[out] r      right
 */
void renderChannel( const SoundPreset &s, const std::string &key, const std::vector<NoteEvent> &notes,
                    std::vector<float> &l, std::vector<float> &r )
{
    auto e = std::make_unique<Engine>();
    // Only the synth that plays runs (setDry).
    static const char *const Polys[] = { "lead", "counter", "arp", "stab", "pad", "drone" };
    unsigned                 parts = key == "kick" ? 1u : key == "bass" ? 2u : key == "acid" ? 4u : 0u;
    for ( unsigned k = 0; k < std::size( Polys ); ++k )
        if ( key == Polys[k] ) parts = 8u << k;
    e->setDry( true, parts != 0 ? parts : ~0u );
    e->prepare( 48000.0, 512 );
    e->params().parseText( ( s.m_text + "\n" + key + ".delay_send=0\n" + key + ".level=-6\nsong.bpm=120\n" ).c_str() );
    e->ensureVoiceTables();
    for ( const NoteEvent &n : notes ) e->pushEvent( n );
    for ( size_t done = 0; done < l.size(); done += 512 )
        e->process( l.data() + done, r.data() + done, static_cast<int>( std::min<size_t>( 512, l.size() - done ) ) );
}

/**
 * @brief POOL_FILE=\<file\>: the sounds of synth POOL_SYNTH for Tools/preset_select.py (PresetPool.h).
 * @param[in] path  where to
 */
void writePresetPool( const char *path )
{
    setWaveTableBudgetBytes( 0 );   // every table the draws name, whichever comes first
    const PooledSynth              &y = PooledSynths[std::clamp( pool::number( "POOL_SYNTH", 7 ), 0, 8 )];
    const std::vector<SoundPreset> &bank = factoryPresets( y.m_module, y.m_instance );
    pool::Pool p = pool::plan( y.m_name, y.m_play, y.m_base, static_cast<int>( bank.size() / 64 ) );
    if ( y.m_part == PartE::COUNTER ) p.m_held = false;   // (a counter melody is often plucked)
    std::vector<NoteEvent> notes;
    for ( const pool::Note &n : pool::phrase( y.m_play, y.m_base ) )
    {
        // (Beats at the tempo an engine has before a set gives it another.)
        constexpr double Beats = 145.0 / 60.0;
        notes.push_back( note( y.m_part, Beats * n.m_at, static_cast<float>( Beats * n.m_length ), n.m_pitch ) );
        notes.back().m_flags =
            static_cast<uint8_t>( ( n.m_accent ? NOTE_ACCENT : 0 ) | ( n.m_slide ? NOTE_SLIDE : 0 ) );
    }
    if ( pool::number( "POOL_KNOBS", 0 ) != 0 )
    {
        std::vector<pool::Knob> list;
        const ParamStore        probe;
        for ( int k = 0; k < ParamStore::moduleCount( y.m_module ); ++k )
        {
            const ParamDesc &d = probe.desc( probe.base( y.m_module ) + k );
            if ( !presetLeaves( y.m_module, k ) ) list.push_back( { d.m_key, d.m_minValue, d.m_maxValue, k } );
        }
        return pool::knobs(
            y.m_name, list,
            [&]( int base, const pool::Knob *knob, float v, std::vector<float> &l, std::vector<float> &r )
            {
                SoundPreset s = presetCandidate( y.m_module, y.m_instance,
                                                 ( base * p.m_groups / 6 + base / 6 ) % p.m_groups, 5 + base / 6 );
                if ( knob != nullptr )
                    s.m_text += "\n" + std::string( y.m_key ) + "." + knob->m_key + "=" + std::to_string( v );
                renderChannel( s, y.m_key, notes, l, r );
            } );
    }
    pool::write( path, p,
                 [&]( const pool::Job &j, std::vector<float> &l, std::vector<float> &r )
                 {
                     const SoundPreset s =
                         p.m_draws > 0   ? presetCandidate( y.m_module, y.m_instance, j.m_group, j.m_draw )
                         : p.m_draws < 0 ? presetCandidate( y.m_module, y.m_instance, j.m_group, -1 - j.m_draw )
                                         : bank[static_cast<size_t>( 64 * j.m_group + j.m_draw )];
                     renderChannel( s, y.m_key, notes, l, r );
                 } );
}

/**
 * The pads' second body, sub and own table for oscillator 2 (27.12.2026; PadLayer.h, Poly.h): every body stands about as loud
 * as the voice it stands beside, a motion moves the sound, and the three sources change it at all.
 */
void testSecondBody()
{
    section( "the voices' second body" );
    std::vector<NoteEvent> chord;
    for ( int k : { 48, 55, 60, 64 } ) chord.push_back( note( PartE::PAD, 1.0, 9.0f, k ) );
    auto play = [&]( const std::string &text )
    {
        SoundPreset s;
        s.m_text =
            "pad.osc=0\npad.cutoff=3000\npad.env_amount=0\npad.amp_attack=50\npad.hp_floor=40\npad.hp_track=0\n" + text;
        std::vector<float> l( 5 * 48000 ), r( l.size() );
        renderChannel( s, "pad", chord, l, r );
        for ( size_t q = 0; q < l.size(); ++q ) l[q] = 0.5f * ( l[q] + r[q] );
        return l;
    };
    // The voices alone, every body alone, the three further sources; four at a time.
    std::vector<std::string> texts = { "", "pad.sub=0.8\n", "pad.osc2=4\npad.osc2_mix=0.6\npad.osc2_table=4\n",
                                       "pad.motion=5\npad.motion_depth=1\n" };
    const size_t             bodies = texts.size();
    for ( int t = 1; t < PadToneCount; ++t ) texts.push_back( fmt( "pad.tone=%d\npad.tone_mix=1\n", t ) );
    std::vector<std::vector<float>> played( texts.size() );
    pool::each( texts.size(), [&]( size_t i ) { played[i] = play( texts[i] ); } );
    const std::vector<float> &plain = played[0];
    const double              voice = rmsDb( plain, 96000.0, 230000.0 );
    double                    lo = 99.0, hi = -99.0;
    std::string               each;
    for ( size_t i = bodies; i < played.size(); ++i )
    {
        const double d = rmsDb( played[i], 96000.0, 230000.0 ) - voice;
        lo = std::min( lo, d );
        hi = std::max( hi, d );
        each += fmt( " %+.0f", d );
    }
    check( lo > -7.0 && hi < 7.0, "every body stands within 7 dB of the voices",
           fmt( "%.1f .. %+.1f dB:%s", lo, hi, each.c_str() ) );
    auto apart = [&]( size_t i )
    {
        std::vector<float> y = played[i];
        for ( size_t q = 0; q < y.size(); ++q ) y[q] -= plain[q];
        return rmsDb( y, 96000.0, 230000.0 ) - voice;
    };
    const double sub = apart( 1 ), table = apart( 2 ), motion = apart( 3 );
    check( sub > -20.0 && table > -20.0 && motion > -20.0, "the sub, oscillator 2's own table and a motion are heard",
           fmt( "%.1f, %.1f, %.1f dB of difference", sub, table, motion ) );
}

/**
 * @brief The frequency half of a sound's energy lies under as the ear weighs it (A-weighted), Hz: where a pad is heard.
 * @param[in] y  the sound, at 48 kHz
 * @return the frequency
 */
double heardCentre( const std::vector<float> &y )
{
    constexpr int                     N = 8192;
    const Fft                         fft( N );
    std::vector<std::complex<double>> buf( N );
    std::vector<double>               power( N / 2, 0.0 );
    for ( size_t at = 0; at + N <= y.size(); at += N )
    {
        for ( int i = 0; i < N; ++i )
            buf[static_cast<size_t>( i )] =
                y[at + static_cast<size_t>( i )] * ( 0.5 - 0.5 * std::cos( 6.283185307 * i / N ) );
        fft.transform( buf, false );
        for ( int k = 1; k < N / 2; ++k ) power[static_cast<size_t>( k )] += std::norm( buf[static_cast<size_t>( k )] );
    }
    double all = 0.0, sum = 0.0;
    for ( int k = 1; k < N / 2; ++k )
    {
        const double f2 = std::pow( k * 48000.0 / N, 2.0 );
        const double a = 12194.0 * 12194.0 * f2 * f2 /
                         ( ( f2 + 424.36 ) * std::sqrt( ( f2 + 11599.29 ) * ( f2 + 544496.41 ) ) * ( f2 + 148693636.0 ) );
        all += power[static_cast<size_t>( k )] *= a * a;
    }
    for ( int k = 1; k < N / 2; ++k )
        if ( ( sum += power[static_cast<size_t>( k )] ) >= 0.5 * all ) return k * 48000.0 / N;
    return 0.0;
}

/**
 * @brief Where a pad preset is heard as the composer voices it: a low chord, E2 to B3, and a high one, C3 to E4.
 * @param[in] preset  the preset
 * @param[in] dark    how far it is turned down first (darkenPreset), octaves
 * @return its heard centre, Hz, under the chord where it is the brighter
 */
double presetCentre( const SoundPreset &preset, float dark )
{
    ParamStore p;
    const int  instance = static_cast<int>( PolyInstanceE::PAD );
    for ( const std::pair<int, float> &v : preset.m_values ) p.set( p.base( ModuleE::POLY, instance ) + v.first, v.second );
    if ( dark > 0.0f ) darkenPreset( p, instance, dark );
    // The slow movements quickened, so that these seconds hold a whole turn: a body that takes 27 s from dark to bright was
    // measured dark and heard bright for half of an intro. And two chords: the same body lay at 780 Hz under the low one
    // and at 1570 under the high one.
    auto quicken = [&]( int knob, float hz )
    {
        const int id = p.base( ModuleE::POLY, instance ) + knob;
        p.set( id, std::max( p.get( id ), hz ) );
    };
    quicken( poly::TONE_RATE, 0.5f );
    for ( const char *lfo : { "pad.lfo1_rate", "pad.lfo2_rate", "pad.lfo3_rate", "pad.lfo4_rate" } )
        quicken( p.find( lfo ) - p.base( ModuleE::POLY, instance ), 0.5f );
    std::string text = "mix.kick_mute=0 " + moduleText( p, ModuleE::POLY, instance );
    std::replace( text.begin(), text.end(), '\n', ' ' );
    std::vector<NoteEvent> chord;
    const double second = 145.0 / 60.0;   // in beats, at the default tempo
    for ( const int k : { 40, 47, 55, 59 } ) chord.push_back( note( PartE::PAD, 0.0, static_cast<float>( 3.0 * second ), k ) );
    for ( const int k : { 48, 55, 64 } )
        chord.push_back( note( PartE::PAD, 3.0 * second, static_cast<float>( 3.0 * second ), k ) );
    const std::vector<float> y = renderBlocks( text, chord, 6.0, 512 );
    auto                     centre = [&]( int from, int to )
    { return heardCentre( std::vector<float>( y.begin() + from * 48000, y.begin() + to * 48000 ) ); };
    return std::max( centre( 1, 3 ), centre( 4, 6 ) );
}

/**
 * @brief PHOS_BANK_DARKS=\<Core/src/PresetDarks.inl\>: how far each pad preset is turned down, so that none is heard far
 *        over real ones (30.12.2026). The bank must be built with an empty table for it. Minutes.
 *
 * 351 pads of six trance and psytrance packs are heard at 770 Hz in the median, half of them between 460 and 1160, nine of
 * ten under 1490 (heardCentre). What lies over 700 Hz comes down on a curve that keeps the bank's order from dark to
 * bright: 1160 to 860, 2000 to 1070, 4000 to 1430. PHOS_BANK_CENTRES=\<file\> lists every preset before and after.
 * @param[in] path  the file
 */
void writePresetDarks( const char *path )
{
    section( "preset bank: where the pads are heard" );
    const std::vector<SoundPreset> &ps = factoryPresets( ModuleE::POLY, static_cast<int>( PolyInstanceE::PAD ) );
    std::vector<double>             was( ps.size() ), now( ps.size() );
    std::vector<int>                dark( ps.size(), 0 );
    auto                            turnDown = [&]( size_t i )
    {
        was[i] = now[i] = presetCentre( ps[i], 0.0f );
        const double limit = 700.0 * std::pow( was[i] / 700.0, 0.41 );
        if ( was[i] <= 700.0 ) return;
        // An octave of the knobs moves what is heard by one at most: start there and go on by what is left, four octaves
        // (in eighths) at the farthest. The lowest of the places tried stays: in a few the voices sink under their own air.
        double octaves = 0.0, at = was[i];
        for ( int step = 0; step < 4 && at > 1.06 * limit && octaves < 4.0; ++step )
        {
            octaves = std::min( 4.0, octaves + std::max( 0.25, 1.4 * std::log2( at / limit ) ) );
            const int eighths = static_cast<int>( std::lround( 8.0 * octaves ) );
            at = presetCentre( ps[i], 0.125f * static_cast<float>( eighths ) );
            if ( at >= now[i] ) continue;
            now[i] = at;
            dark[i] = eighths;
        }
    };
    std::atomic<size_t>      next{ 0 };
    std::vector<std::thread> threads;
    for ( int t = 0; t < 10; ++t )
        threads.emplace_back(
            [&]
            {
                for ( size_t i = next++; i < ps.size(); i = next++ ) turnDown( i );
            } );
    for ( std::thread &t : threads ) t.join();
    if ( const char *list = std::getenv( "PHOS_BANK_CENTRES" ) )
        if ( std::FILE *f = std::fopen( list, "wb" ) )
        {
            for ( size_t i = 0; i < ps.size(); ++i )
                std::fprintf( f, "pad\t%s\t%s\t%.0f\t%.0f\t%d\n", ps[i].m_group.c_str(), ps[i].m_name.c_str(), was[i],
                              now[i], dark[i] );
            std::fclose( f );
        }
    auto at = []( std::vector<double> v, double q )
    {
        std::sort( v.begin(), v.end() );
        return v[static_cast<size_t>( q * static_cast<double>( v.size() - 1 ) )];
    };
    check( at( now, 0.5 ) < 770.0 && at( now, 0.9 ) < 1160.0, "the pads are heard no higher than real ones",
           fmt( "quartiles %.0f %.0f %.0f, 90 %% %.0f Hz; before %.0f %.0f %.0f, %.0f Hz", at( now, 0.25 ), at( now, 0.5 ),
                at( now, 0.75 ), at( now, 0.9 ), at( was, 0.25 ), at( was, 0.5 ), at( was, 0.75 ), at( was, 0.9 ) ) );
    if ( std::FILE *f = std::fopen( path, "wb" ) )
    {
        std::fprintf( f, "// Generated by phos_selftest --only testPresetBank with PHOS_BANK_DARKS=<this file> "
                         "(Tests/selftest_modulation.cpp).\n// How far each preset is turned down (darkenPreset), in eighths of "
                         "an octave, a table a bank: kick, bass, acid, lead .. drone.\n"
                         "/** @brief How far each pad preset is turned down (darkenPreset), in eighths of an octave. */\n"
                         "static const unsigned char PadDarks[] = {" );
        for ( size_t i = 0; i < ps.size(); ++i ) std::fprintf( f, "%s%d,", i % 48 == 0 ? "\n" : "", dark[i] );
        std::fprintf( f, " };\n/** @brief The banks' tables, in the order of the modules; "
                         "an empty one leaves its bank as it is. */\n"
                         "static const Darks PresetDarks[] = { { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, "
                         "{ nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },\n"
                         "                                     { PadDarks, static_cast<int>( sizeof( PadDarks ) ) },\n"
                         "                                     { nullptr, 0 } };\n" );
        std::fclose( f );
    }
}

/** @brief How a voice's chords are heard: what heardOnNotes() plays and how much of it has to lie on the notes. */
struct HeardAs
{
    std::vector<std::vector<int>> m_chords;   ///< the notes, one chord after the other
    double                        m_held;     ///< how long each is held, seconds
    std::vector<double>           m_at;       ///< where the windows begin after the onset, seconds
    size_t                        m_window;   ///< their length, samples
    double                        m_aim;      ///< the share the anchor is set for (writePresetClear)
};

/**
 * @brief How a voice is measured.
 *
 * Held sounds late, when they stand; struck ones from the onset. A chord's partials rub against each other, a single
 * line's only colour it: the chords' aim is the higher one, just over ClearChord, a line's is that its note weighs as much
 * as all its colour. The first aims, 75 and 65 %, left a sound's own colour 3 to 7 dB behind its anchor (the trims).
 * @param[in] instance  the voice
 * @return the measurement
 */
const HeardAs &heardAs( PolyInstanceE instance )
{
    static const HeardAs voices[PolyInstances] = {
        { { { 62 }, { 69 } }, 0.7, { 0.03, 0.3 }, 16384, 0.50 },                         // lead
        { { { 67 }, { 76 } }, 0.7, { 0.03, 0.3 }, 16384, 0.50 },                         // counter
        { { { 64 }, { 73 } }, 0.5, { 0.01 }, 16384, 0.50 },                              // arp
        { { { 57, 60, 64 }, { 62, 65, 69 } }, 0.5, { 0.01 }, 16384, 0.60 },              // stab
        { { { 40, 47, 55 }, { 48, 55, 64 } }, 3.0, { 1.4, 2.25 }, 32768, 0.67 },         // pad
        { { { 40 } }, 3.0, { 1.4, 2.25 }, 32768, 0.67 },                                 // drone
    };
    return voices[static_cast<int>( instance )];
}

/**
 * @brief Renders what heardOnNotes() listens to.
 * @param[in] preset    the preset
 * @param[in] instance  its voice
 * @param[in] root      the anchor's level (poly::ROOT); under 0 the preset's own
 * @return the audio, mono
 */
std::vector<float> renderHeard( const SoundPreset &preset, PolyInstanceE instance, float root )
{
    static const PartE parts[PolyInstances] = { PartE::LEAD, PartE::COUNTER, PartE::ARP, PartE::STAB, PartE::PAD, PartE::DRONE };
    const HeardAs     &h = heardAs( instance );
    const int          voice = static_cast<int>( instance );
    const std::string  name = PolyInstanceNames[voice];
    ParamStore         p;
    const int          b = p.base( ModuleE::POLY, voice );
    for ( const std::pair<int, float> &v : preset.m_values ) p.set( b + v.first, v.second );
    if ( root >= 0.0f ) p.set( b + poly::ROOT, root );
    p.set( b + poly::DELAY_SEND, 0.0f );
    for ( const char *rate : { ".tone_rate", ".lfo1_rate", ".lfo2_rate", ".lfo3_rate", ".lfo4_rate" } )
    {
        const int id = p.find( name + rate );
        if ( id >= 0 ) p.set( id, std::max( p.get( id ), 0.6f ) );
    }
    std::string text = "mix.kick_mute=0 " + moduleText( p, ModuleE::POLY, voice );
    std::replace( text.begin(), text.end(), '\n', ' ' );
    const double           second = 145.0 / 60.0;
    std::vector<NoteEvent> notes;
    for ( size_t c = 0; c < h.m_chords.size(); ++c )
        for ( const int k : h.m_chords[c] )
            notes.push_back( note( parts[voice], h.m_held * second * static_cast<double>( c ),
                                   static_cast<float>( h.m_held * second ), k ) );
    return renderBlocks( text, notes, h.m_held * static_cast<double>( h.m_chords.size() ) + 0.2, 512 );
}

/**
 * @brief How much of what the ear gets of a sound lies on the notes it plays (02.01.2027; ClearChord).
 *
 * The worst of the voice's chords (heardAs) counts; a drone's fifth counts as its own (any string has it). Power by the A
 * curve between 50 Hz and 12 kHz, within 35 cents of a note of the chord in any octave. The slow movements are quickened,
 * as in presetCentre.
 * @param[in] y         the audio (renderHeard)
 * @param[in] instance  the voice
 * @return the share, 0..1
 */
double heardOnNotes( const std::vector<float> &y, PolyInstanceE instance )
{
    const HeardAs &h = heardAs( instance );
    const size_t   N = h.m_window;
    double         worst = 1.0;
    for ( size_t c = 0; c < h.m_chords.size(); ++c )
    {
        std::vector<int> own = h.m_chords[c];
        if ( instance == PolyInstanceE::DRONE ) own.push_back( own[0] + 7 );
        double on = 0.0, all = 1e-20;
        for ( const double at : h.m_at )
        {
            const size_t       from = static_cast<size_t>( ( h.m_held * static_cast<double>( c ) + at ) * 48000.0 );
            std::vector<float> w( N );
            for ( size_t i = 0; i < N && from + i < y.size(); ++i )
                w[i] = y[from + i] * static_cast<float>( 0.5 - 0.5 * std::cos( 2.0 * PiD * static_cast<double>( i ) /
                                                                               static_cast<double>( N ) ) );
            const std::vector<double> power = powerSpectrum( w.data(), N );
            for ( size_t k = 1; k < N / 2; ++k )
            {
                const double bin = 48000.0 / static_cast<double>( N ), f = static_cast<double>( k ) * bin, f2 = f * f;
                if ( f < 50.0 || f > 12000.0 ) continue;
                const double a = 12194.0 * 12194.0 * f2 * f2 /
                                 ( ( f2 + 424.36 ) * std::sqrt( ( f2 + 11599.29 ) * ( f2 + 544496.41 ) ) * ( f2 + 148693636.0 ) );
                const double e = power[k] * a * a, semi = 69.0 + 12.0 * std::log2( f / 440.0 );
                // The window's lobe is wider than 35 cents low down: there its own width.
                const double width = std::max( 0.35, 6.15 * bin / f * 1.46 );
                bool         mine = false;
                for ( const int n : own ) mine = mine || std::fabs( std::remainder( semi - n, 12.0 ) ) < width;
                all += e;
                on += mine ? e : 0.0;
            }
        }
        worst = std::min( worst, on / all );
    }
    return worst;
}

/**
 * @brief PHOS_BANK_CLEAR=\<Core/src/PresetClear.inl\>: the anchor (poly::ROOT) each preset of the six polyphonic voices
 *        needs for its notes to be what is heard, and how much of it then lies on them (02.01.2027). Minutes.
 *
 * The anchor is added to the sound, so two renders, without it and with all of it, give every level between them; the
 * smallest that reaches the voice's aim is taken. Every sixteenth preset is played once more with what was found.
 * @param[in] path  the file
 */
void writePresetClear( const char *path )
{
    section( "preset bank: the root anchor every preset needs" );
    std::string tables, rows;
    for ( int voice = 0; voice < PolyInstances; ++voice )
    {
        const PolyInstanceE             instance = static_cast<PolyInstanceE>( voice );
        const double                    aim = heardAs( instance ).m_aim;
        const std::vector<SoundPreset> &ps = factoryPresets( ModuleE::POLY, voice );
        std::vector<int>                percent( ps.size(), 0 ), root( ps.size(), 0 ), before( ps.size(), 0 );
        std::vector<double>             off( ps.size(), 0.0 );
        std::atomic<size_t>             next{ 0 };
        std::vector<std::thread>        threads;
        auto                            work = [&]
        {
            for ( size_t i = next++; i < ps.size(); i = next++ )
            {
                const std::vector<float> none = renderHeard( ps[i], instance, 0.0f );
                double                   share = heardOnNotes( none, instance );
                before[i] = static_cast<int>( 100.0 * share );
                if ( share < aim )
                {
                    const std::vector<float> full = renderHeard( ps[i], instance, 1.0f );
                    std::vector<float>       mixed( none.size() );
                    auto                     with = [&]( int level )
                    {
                        for ( size_t k = 0; k < none.size(); ++k )
                            mixed[k] = none[k] + 0.01f * static_cast<float>( level ) * ( full[k] - none[k] );
                        return heardOnNotes( mixed, instance );
                    };
                    int lo = 0, hi = 100;
                    share = with( hi );
                    while ( share >= aim && hi - lo > 2 )
                    {
                        const int    mid = ( lo + hi ) / 2;
                        const double s = with( mid );
                        ( s >= aim ? hi : lo ) = mid;
                        if ( s >= aim ) share = s;
                    }
                    root[i] = hi;
                    if ( i % 16 == 0 )
                        off[i] = std::fabs( heardOnNotes( renderHeard( ps[i], instance, 0.01f * static_cast<float>( hi ) ),
                                                          instance ) -
                                            share );
                }
                percent[i] = static_cast<int>( std::floor( 100.0 * share ) );
            }
        };
        for ( int t = 0; t < 16; ++t ) threads.emplace_back( work );
        for ( std::thread &t : threads ) t.join();
        const std::string name = PolyInstanceNames[voice];
        auto              table = [&]( const char *what, const char *brief, const std::vector<int> &v )
        {
            tables += std::string( "/** @brief " ) + brief + " */\nstatic const unsigned char " + name + what + "[] = {";
            for ( size_t i = 0; i < v.size(); ++i ) tables += fmt( "%s%d,", i % 32 == 0 ? "\n" : "", v[i] );
            tables += " };\n";
        };
        table( "Clear", "How much of what is heard of each preset lies on the notes played, per cent.", percent );
        table( "Root", "The anchor each preset needs for it (poly::ROOT), per cent.", root );
        rows += fmt( "    { %sClear, %sRoot, static_cast<int>( sizeof( %sClear ) ) },\n", name.c_str(), name.c_str(), name.c_str() );
        const int limit = static_cast<int>( 100.0 * std::min( aim, static_cast<double>( ClearChord ) ) );
        int       good = 0, was = 0, most = 0, anchored = 0;
        for ( size_t i = 0; i < ps.size(); ++i )
        {
            good += percent[i] >= limit - 1 ? 1 : 0;
            was += before[i] >= limit ? 1 : 0;
            anchored += root[i] > 0 ? 1 : 0;
            most += root[i] == 100 ? 1 : 0;
        }
        check( good * 100 > static_cast<int>( ps.size() ) * 85, "all but a few presets let their notes be heard",
               fmt( "%s: %d of %d, without the anchor %d; %d anchored, %d of them fully", name.c_str(), good,
                    static_cast<int>( ps.size() ), was, anchored, most ) );
        check( *std::max_element( off.begin(), off.end() ) < 0.15, "played with its anchor a preset gives what was worked out",
               fmt( "%s: %.3f off at most", name.c_str(), *std::max_element( off.begin(), off.end() ) ) );
    }
    if ( std::FILE *f = std::fopen( path, "wb" ) )
    {
        std::fprintf( f,
                      "// Generated by phos_selftest --only testPresetBank with PHOS_BANK_CLEAR=<this file> "
                      "(Tests/selftest_modulation.cpp, writePresetClear).\n%s/** @brief The banks' tables, in the order of the "
                      "modules; an empty one counts as clear. */\n"
                      "static const Clear PresetClear[] = {\n    { nullptr, nullptr, 0 },\n    { nullptr, nullptr, 0 },\n"
                      "    { nullptr, nullptr, 0 },\n%s};\n",
                      tables.c_str(), rows.c_str() );
        std::fclose( f );
    }
}

/**
 * @brief The root anchor (02.01.2027; Poly::anchorRoot): it adds the note and its octaves and nothing else, does not
 *        depend on the host's blocks, yields under the High Pass Floor, and a sample of every voice's bank lets its notes
 *        be heard.
 */
void testRootAnchor()
{
    section( "root anchor: the note itself under every sound" );
    const std::string            base = "mix.kick_mute=0 pad.osc=VA pad.wave=0 pad.osc2_mix=0 pad.width=0 pad.slow_mod=0 "
                                        "pad.lfo_amp=0 pad.plate_send=0 pad.distance=0 pad.drift=0 ";
    const std::vector<NoteEvent> one{ note( PartE::PAD, 0.0, 8.0f, 57 ) };
    // At the voice itself: behind the master its saturation would add partials to any tone.
    auto added = [&]( float floorHz )
    {
        std::vector<float> y[2];
        for ( int with = 0; with < 2; ++with )
        {
            ParamStore p;
            p.parseText( base );
            const int b = p.base( ModuleE::POLY, static_cast<int>( PolyInstanceE::PAD ) );
            p.set( b + poly::ROOT, 0.5f * static_cast<float>( with ) );
            p.set( b + poly::HP_FLOOR, floorHz );
            const std::vector<float> v = moduleValues( p, ModuleE::POLY, static_cast<int>( PolyInstanceE::PAD ) );
            auto                     voice = std::make_unique<Poly>();
            voice->prepare( 48000.0 );
            voice->update( v.data(), 145.0 );
            voice->noteOn( 57, 1.0f, 8.0, 1 << 24, 0.0 );
            y[with] = renderMono( [&]( float *L, float *R, int k ) { voice->process( L, R, k ); }, 3 * 48000 );
        }
        for ( size_t k = 0; k < y[0].size(); ++k ) y[1][k] -= y[0][k];
        return y[1];
    };
    const std::vector<float> d = added( 100.0f );
    {
        constexpr size_t   N = 32768;
        std::vector<float> w( N );
        for ( size_t i = 0; i < N; ++i )
            w[i] = d[72000 + i] * static_cast<float>( 0.5 - 0.5 * std::cos( 2.0 * PiD * static_cast<double>( i ) / N ) );
        const std::vector<double> power = powerSpectrum( w.data(), N );
        double                    on = 0.0, all = 1e-30;
        for ( size_t k = 1; k < N / 2; ++k )
        {
            const double f = static_cast<double>( k ) * 48000.0 / N;
            bool         mine = false;
            for ( const double h : { 220.0, 440.0, 880.0 } ) mine = mine || std::fabs( f - h ) < 6.0;
            all += power[k];
            on += mine ? power[k] : 0.0;
        }
        check( on / all > 0.999, "the anchor is the played note and its octaves, no other partial",
               fmt( "%.2f %% of what it adds to an A3", 100.0 * on / all ) );
    }
    {
        const std::vector<float> a = renderBlocks( base + "pad.root=0.5", one, 2.0, 512 ),
                                 b = renderBlocks( base + "pad.root=0.5", one, 2.0, 37 );
        size_t                   off = 0;
        for ( size_t i = 0; i < std::min( a.size(), b.size() ); ++i ) off += a[i] != b[i] ? 1 : 0;
        check( off == 0, "the anchor does not depend on the block size", fmt( "%d samples differ", static_cast<int>( off ) ) );
    }
    {
        const double open = rmsDb( d, 48000.0, 72000.0 ), shut = rmsDb( added( 400.0f ), 48000.0, 72000.0 );
        check( shut < open - 2.0, "under the High Pass Floor, the kick's and the bass's room, the anchor yields",
               fmt( "A3 with the floor at 400 Hz %.1f dB against %.1f dB", shut, open ) );
    }
    std::string worst;
    int         played = 0, clear = 0;
    for ( int voice = 0; voice < PolyInstances; ++voice )
    {
        const PolyInstanceE             instance = static_cast<PolyInstanceE>( voice );
        const std::vector<SoundPreset> &ps = factoryPresets( ModuleE::POLY, voice );
        for ( size_t i = 61; i < ps.size(); i += 512 )
        {
            const double share = heardOnNotes( renderHeard( ps[i], instance, -1.0f ), instance );
            ++played;
            const bool good = share >= heardAs( instance ).m_aim - 0.05 || share >= static_cast<double>( ps[i].m_clear ) - 0.03;
            clear += good ? 1 : 0;
            if ( !good )
                worst += fmt( " %s '%s' %.0f %%, the table says %.0f;", PolyInstanceNames[voice], ps[i].m_name.c_str(),
                              100.0 * share, 100.0 * static_cast<double>( ps[i].m_clear ) );
        }
    }
    check( clear == played, "a sample of every voice's bank lets its notes be heard as the table says",
           fmt( "%d of %d;", clear, played ) + worst );
}

/**
 * @brief A change of the second body's motion while it sounds (02.01.2027): every pair, at every place between two control
 *        points, stays finite and bounded.
 *
 * In "Galactic Flight" the pad went from Dimension to the Phaser at the second track's beginning. The states were emptied,
 * but until the next control point the old motion's numbers stood: a delay of 340 samples as an all-pass coefficient. It
 * blew up, and pad, returns and mix were not a number from there to the end of the set.
 */
void testMotionChange()
{
    section( "second body: the motion changes while the pad sounds" );
    int         pairs = 0, bad = 0;
    float       peak = 0.0f;
    std::string first;
    auto        layer = std::make_unique<PadLayer>();
    for ( int from = 0; from < PadMotionCount; ++from )
        for ( int to = 0; to < PadMotionCount; ++to )
            for ( const int at : { 16, 48, 4801, 4815 } )
            {
                layer->prepare( 48000.0, 7 );
                PadLayerSettings s;
                s.m_motion = from;
                s.m_depth = s.m_tint = 1.0f;
                layer->set( s );
                std::vector<float> l( 9600 ), r( l.size() );
                for ( size_t i = 0; i < l.size(); ++i )
                    l[i] = r[i] = 0.5f * static_cast<float>( std::sin( 2.0 * PiD * 220.0 * static_cast<double>( i ) / 48000.0 ) );
                layer->process( l.data(), r.data(), at );
                s.m_motion = to;
                layer->set( s );
                layer->process( l.data() + at, r.data() + at, static_cast<int>( l.size() ) - at );
                float top = 0.0f;
                bool  ok = true;
                for ( size_t i = 0; i < l.size(); ++i )
                {
                    ok = ok && std::isfinite( l[i] ) && std::isfinite( r[i] );
                    top = std::max( top, std::max( std::fabs( l[i] ), std::fabs( r[i] ) ) );
                }
                ++pairs;
                if ( ok ) peak = std::max( peak, top );
                if ( ok && top < 8.0f ) continue;
                if ( bad++ == 0 )
                    first = fmt( "; first %s to %s after %d samples: %s", PadMotionNames[from], PadMotionNames[to], at,
                                 ok ? fmt( "peak %.1f", static_cast<double>( top ) ).c_str() : "not a number" );
            }
    check( bad == 0, "from every motion to every other the pad stays finite and bounded",
           fmt( "%d of %d changes bad, highest peak %.2f", bad, pairs, static_cast<double>( peak ) ) + first );
}

/**
 * @brief The preset bank (26.09.2026; PresetBank.cpp): 1024 presets at least for each of nine synths in whole groups, names
 *        unique within a synth, every key of the table a real knob, the counter never on the lead's oscillator or
 *        wavetable; with PHOS_BANK_FULL every preset sounds: finite, audible, without a runaway peak (PHOS_BANK_TRIMS also
 *        writes PresetTrims.inl).
 *
 * With these the presets PHOS_BANK_FROM names and the ones behind it only are played (a bank's new groups), with
 * PHOS_BANK_ONLY one bank (0 kick, 1 bass, 2 acid, 3 lead .. 8 drone), with PHOS_BANK_STEP every so many-th; the others
 * keep their correction. PHOS_BANK_FEATURES=\<file\> writes what each one sounds like (Tools/presets/variety.py).
 */
void testPresetBank()
{
    if ( const char *path = std::getenv( "POOL_FILE" ) ) return writePresetPool( path );
    if ( const char *path = std::getenv( "PHOS_BANK_DARKS" ) ) return writePresetDarks( path );
    if ( const char *path = std::getenv( "PHOS_BANK_CLEAR" ) ) return writePresetClear( path );
    section( "preset bank: 1024 per synth at least, unique names, every group sounds" );
    std::string unknown;
    const int   bad = bankUnknownKeys( &unknown );
    struct S
    {
        ModuleE     m_m;
        int         m_inst;
        PartE       m_part;
        int         m_pitch;
        const char *m_key;
    };
    const S synths[] = {
        { ModuleE::POLY, 0, PartE::LEAD, 67, "lead" }, { ModuleE::POLY, 1, PartE::COUNTER, 72, "counter" },
        { ModuleE::POLY, 2, PartE::ARP, 64, "arp" },   { ModuleE::POLY, 3, PartE::STAB, 60, "stab" },
        { ModuleE::POLY, 4, PartE::PAD, 57, "pad" },   { ModuleE::POLY, 5, PartE::DRONE, 45, "drone" },
        { ModuleE::BASS, 0, PartE::BASS, 38, "bass" }, { ModuleE::ACID, 0, PartE::ACID, 50, "acid" },
        { ModuleE::KICK, 0, PartE::KICK, 36, "kick" }
    };
    int         wrongCount = 0, dupNames = 0, silent = 0, loud = 0, nonFinite = 0, rendered = 0;
    std::string detail;
    // PHOS_BANK_TRIMS=<Core/src/PresetTrims.inl> (26.09.2026) renders every preset and writes that table: each preset's
    // K-weighted level (kick and bass: their low band) against the synth's default knobs, the correction the composer
    // rides on the synth's Level.
    const char                   *trimsPath = std::getenv( "PHOS_BANK_TRIMS" );
    std::vector<std::vector<int>> trims( SoundSynths );
    auto                          number = []( const char *name, int otherwise )
    {
        const char *t = std::getenv( name );
        return t != nullptr && t[0] != 0 ? std::atoi( t ) : otherwise;
    };
    const int   only = number( "PHOS_BANK_ONLY", -1 ), from = number( "PHOS_BANK_FROM", 0 );
    const int   step = std::max( 1, number( "PHOS_BANK_STEP", 1 ) );
    const char *featuresPath = std::getenv( "PHOS_BANK_FEATURES" );
    std::FILE  *features = featuresPath != nullptr ? std::fopen( featuresPath, "wb" ) : nullptr;
    // K-weighted RMS (BS.1770's weighting, ungated: a note pattern, not a programme), dB.
    auto kLevel = []( const std::vector<float> &y )
    {
        KFilter kf;
        kf.prepare( 48000.0 );
        double acc = 0.0;
        for ( float x : y )
        {
            const double v = kf.process( x );
            acc += v * v;
        }
        return 10.0 * std::log10( std::max( acc / static_cast<double>( std::max<size_t>( y.size(), 1 ) ), 1e-30 ) );
    };
    // The low band (under 140 Hz, two Butterworth low passes in a row), dB: what kick and bass are matched on. K-weighting
    // all but ignores the sub, so a bright bass matched on it lost its low end -- the drops' presence against 40 .. 140 Hz
    // rose by 1.9 dB (testPresence, 26.09.2026).
    auto lowLevel = []( const std::vector<float> &y )
    {
        const double w = 2.0 * 3.14159265358979 * 140.0 / 48000.0, alpha = std::sin( w ) / ( 2.0 * 0.70710678 );
        const double a0 = 1.0 + alpha, b0 = ( 1.0 - std::cos( w ) ) / 2.0 / a0, b1 = ( 1.0 - std::cos( w ) ) / a0,
                     a1 = -2.0 * std::cos( w ) / a0, a2 = ( 1.0 - alpha ) / a0;
        double       z[2][2] = {}, acc = 0.0;
        for ( float x : y )
        {
            double v = x;
            for ( auto &s : z )
            {
                const double out = b0 * v + s[0];
                s[0] = b1 * v - a1 * out + s[1];
                s[1] = b0 * v - a2 * out;
                v = out;
            }
            acc += v * v;
        }
        return 10.0 * std::log10( std::max( acc / static_cast<double>( std::max<size_t>( y.size(), 1 ) ), 1e-30 ) );
    };
    for ( const S &sy : synths )
    {
        const bool low = sy.m_m == ModuleE::KICK || sy.m_m == ModuleE::BASS;
        // The pad unweighted (26.09.2026): the bed is judged by its body, and K-weighting pulled the bright supersaw pads
        // down until their wide mids went missing from the mix (testStereoWidth, mid band 0.55 dB narrower).
        const bool flat = sy.m_m == ModuleE::POLY && sy.m_inst == static_cast<int>( PolyInstanceE::PAD );
        auto       level = [&]( const std::vector<float> &y )
        {
            // Kick and bass half way between their low band and what the ear weighs (27.12.2026): the drafts reach from dull
            // to bright, and on the low band alone a bright bass stood up to 8 dB over a dull one, 3.6 dB over the kick.
            return low    ? 0.5 * ( lowLevel( y ) + kLevel( y ) )
                   : flat ? rmsDb( y, 0.0, static_cast<double>( y.size() ) )
                          : kLevel( y );
        };
        const std::vector<SoundPreset> &ps = factoryPresets( sy.m_m, sy.m_inst );
        const int                       bank = sy.m_m == ModuleE::KICK   ? 0
                                               : sy.m_m == ModuleE::BASS ? 1
                                               : sy.m_m == ModuleE::ACID ? 2
                                                                         : 3 + sy.m_inst;
        if ( ps.size() < 1024 || ps.size() % PresetsPerGroup != 0 )
        {
            ++wrongCount;
            detail += fmt( " %s has %d;", sy.m_key, static_cast<int>( ps.size() ) );
        }
        std::set<std::string> names;
        for ( const SoundPreset &x : ps )
            if ( !names.insert( x.m_name ).second ) ++dupNames;
        std::vector<NoteEvent> notes;
        for ( int b = 0; b < 8; ++b )
            notes.push_back( note( sy.m_part, b * 0.5,
                                   sy.m_part == PartE::PAD || sy.m_part == PartE::DRONE ? 3.0f : 0.25f,
                                   sy.m_pitch + ( b % 3 ) * 2 ) );
        // Pad and drone are measured for the level correction as they play: a triad held for twelve beats, read from 2.5 s
        // to 4.5 s, past every attack of the bank (26.09.2026: eight staggered notes in 3 s under-read the slow attacks, and
        // the Dark Forest breakdown stood 0.2 dB too far under its drop, mix_audit drop_break_db).
        const bool bed = sy.m_part == PartE::PAD || sy.m_part == PartE::DRONE;
        // The drone as it plays: its low root and the fifth (Melody.cpp, D2 .. C#3), not the pad's triad.
        std::vector<NoteEvent> held;
        if ( sy.m_part == PartE::DRONE )
        {
            for ( int iv : { 0, 7 } ) held.push_back( note( sy.m_part, 0.0, 12.0f, 40 + iv ) );
        }
        else
        {
            for ( int iv : { 0, 4, 7 } ) held.push_back( note( sy.m_part, 0.0, 12.0f, sy.m_pitch + iv ) );
        }
        // Lead and counter as a phrase: four sixteenths, a quarter, an eighth and a held half (26.09.2026). The counter's
        // stage is the breakdown, where it plays long notes alone; matched on sixteenths only, its sustained presets came
        // out 7 dB under the default counter there (mix_audit p90_p10_db).
        const bool             line = sy.m_part == PartE::LEAD || sy.m_part == PartE::COUNTER;
        std::vector<NoteEvent> phrase;
        for ( int q = 0; q < 4; ++q ) phrase.push_back( note( sy.m_part, q * 0.5, 0.25f, sy.m_pitch + ( q % 3 ) * 2 ) );
        phrase.push_back( note( sy.m_part, 2.0, 1.0f, sy.m_pitch + 3 ) );
        phrase.push_back( note( sy.m_part, 3.0, 0.5f, sy.m_pitch + 5 ) );
        phrase.push_back( note( sy.m_part, 3.5, 2.0f, sy.m_pitch ) );
        auto trimLevel = [&]( const std::string &text )
        {
            if ( line ) return level( renderBlocks( text, phrase, 3.0, 512 ) );
            if ( !bed ) return level( renderBlocks( text, notes, 3.0, 512 ) );
            const std::vector<float> y = renderBlocks( text, held, 4.5, 512 );
            return level( std::vector<float>( y.begin() + static_cast<std::ptrdiff_t>( 2.5 * 48000.0 ), y.end() ) );
        };
        // Every sixteenth preset under ctest; every one with PHOS_BANK_FULL set (on eight threads).
        // Rendered only on request (26.09.2026: the user, "Wir müssen doch nicht in jedem ctest die gesamte Preset-Bank
        // testen?"): PHOS_BANK_FULL renders every preset, PHOS_BANK_TRIMS every one and writes the corrections; a plain
        // run checks the table's structure only, in seconds -- every preset was rendered when the table was generated.
        const bool          full = std::getenv( "PHOS_BANK_FULL" ) != nullptr || trimsPath != nullptr;
        // PHOS_BANK_ANCHORED (02.01.2027): only the presets a root anchor lies under, the ones a new PresetClear.inl moves.
        auto anchored = [&]( const SoundPreset &sp )
        {
            return sy.m_m == ModuleE::POLY &&
                   std::any_of( sp.m_values.begin(), sp.m_values.end(),
                                []( const std::pair<int, float> &v ) { return v.first == poly::ROOT && v.second > 0.0f; } );
        };
        std::vector<size_t> which;
        for ( size_t i = static_cast<size_t>( from ); full && ( only < 0 || only == bank ) && i < ps.size();
              i += static_cast<size_t>( step ) )
            if ( std::getenv( "PHOS_BANK_ANCHORED" ) == nullptr || anchored( ps[i] ) ) which.push_back( i );
        struct R
        {
            double              m_rms = 0.0, m_peak = 0.0, m_k = 0.0, m_bright = 0.0;
            bool                m_finite = true;
            std::vector<double> m_features;
        };
        std::vector<R>      res( which.size() );
        std::atomic<size_t> nextJob{ 0 };
        auto                work = [&]
        {
            for ( size_t j = nextJob++; j < which.size(); j = nextJob++ )
            {
                std::string oneLine;
                for ( char c : ps[which[j]].m_text ) oneLine += c == '\n' ? ' ' : c;
                const std::vector<float> y = renderBlocks( "mix.kick_mute=0 " + oneLine, notes,
                                                             std::getenv( "PHOS_BANK_ANCHORED" ) != nullptr ? 1.0 : full ? 3.0 : 5.0, 512 );
                R                       &r = res[j];
                for ( float x : y )
                {
                    r.m_finite = r.m_finite && std::isfinite( x );
                    r.m_peak = std::max( r.m_peak, static_cast<double>( std::fabs( x ) ) );
                }
                r.m_rms = rmsDb( y, 0.0, static_cast<double>( y.size() ) );
                if ( trimsPath != nullptr )
                    r.m_k = bed || line ? trimLevel( "mix.kick_mute=0 " + oneLine ) : level( y );
                if ( trimsPath != nullptr && low ) r.m_bright = kLevel( y ) - lowLevel( y );
                if ( features != nullptr ) r.m_features = soundFeatures( y );
            }
        };
        std::vector<std::thread> pool;
        for ( unsigned t = 0; t < ( full ? std::clamp( std::thread::hardware_concurrency(), 1u, 16u ) : 1u ); ++t )
            pool.emplace_back( work );
        for ( std::thread &t : pool ) t.join();
        std::vector<double> levels;
        for ( size_t j = 0; j < which.size(); ++j )
        {
            const R           &r = res[j];
            const std::string &nm = ps[which[j]].m_name;
            ++rendered;
            if ( !r.m_finite )
            {
                ++nonFinite;
                detail += fmt( " %s '%s' not finite;", sy.m_key, nm.c_str() );
            }
            else if ( r.m_rms < -60.0 )
            {
                ++silent;
                detail += fmt( " %s '%s' %.1f dB;", sy.m_key, nm.c_str(), r.m_rms );
            }
            else if ( r.m_peak > 4.0 )
            {
                ++loud;
                detail += fmt( " %s '%s' peak %.1f;", sy.m_key, nm.c_str(), r.m_peak );
            }
            if ( r.m_finite && r.m_rms > -60.0 ) levels.push_back( r.m_rms );
        }
        if ( trimsPath != nullptr )
        {
            std::vector<int> &t = trims[static_cast<size_t>( bank )];   // the ones not played keep theirs
            for ( const SoundPreset &sp : ps ) t.push_back( static_cast<int>( std::lround( 10.0f * sp.m_trimDb ) ) );
            const double ref = which.empty() ? 0.0 : trimLevel( "mix.kick_mute=0" );
            if ( low && !which.empty() )
            {
                std::vector<double> over;
                for ( const R &r : res ) over.push_back( r.m_bright );
                std::sort( over.begin(), over.end() );
                const std::vector<float> y = renderBlocks( "mix.kick_mute=0", notes, 3.0, 512 );
                std::printf(
                    "    %-8s K-weighted over the low band: %.1f / %.1f / %.1f / %.1f / %.1f dB (5th, 25th, median, "
                    "75th, 95th percentile), the default sound %.1f\n",
                    sy.m_key, over[over.size() / 20], over[over.size() / 4], over[over.size() / 2],
                    over[over.size() * 3 / 4], over[over.size() * 19 / 20], kLevel( y ) - lowLevel( y ) );
            }
            for ( size_t j = 0; j < which.size(); ++j )
                t[which[j]] = static_cast<int>( std::lround( 10.0 * std::clamp( ref - res[j].m_k, -20.0, 20.0 ) ) );
        }
        for ( size_t j = 0; features != nullptr && j < which.size(); ++j )
        {
            std::fprintf( features, "%d,%d,%s", bank, static_cast<int>( which[j] ), ps[which[j]].m_group.c_str() );
            for ( double v : res[j].m_features ) std::fprintf( features, ",%.1f", v );
            std::fprintf( features, "\n" );
        }
        std::sort( levels.begin(), levels.end() );
        if ( !levels.empty() )
            std::printf( "    %-8s %4d rendered, level %.1f / %.1f / %.1f dB (10th / median / 90th percentile)\n",
                         sy.m_key, static_cast<int>( which.size() ), levels[levels.size() / 10],
                         levels[levels.size() / 2], levels[levels.size() * 9 / 10] );
    }
    if ( trimsPath != nullptr )
    {
        if ( FILE *f = std::fopen( trimsPath, "wb" ) )
        {
            std::fprintf( f, "// Generated by phos_selftest --only testPresetBank with PHOS_BANK_TRIMS=<this file> "
                             "(Tests/selftest_modulation.cpp).\n"
                             "// Each preset's level correction in tenths of a dB, a table a bank: kick, bass, acid, "
                             "lead .. drone.\n" );
            for ( size_t k = 0; k < trims.size(); ++k )
            {
                const std::vector<int> &t = trims[k];
                std::fprintf( f, "static const short PresetTrims%zu[] = {\n", k );
                for ( size_t i = 0; i < t.size(); ++i )
                    std::fprintf( f, "%d%s%s", t[i], i + 1 < t.size() ? "," : "",
                                  i % 32 == 31 || i + 1 == t.size() ? "\n" : "" );
                std::fprintf( f, "};   ///< bank %zu\n", k );
            }
            std::fprintf( f, "/// The tables of every bank.\nstatic const Trims PresetTrims[] = { " );
            for ( size_t k = 0; k < trims.size(); ++k )
                std::fprintf( f, "{ PresetTrims%zu, %zu }%s", k, trims[k].size(),
                              k + 1 < trims.size() ? ", " : " };\n" );
            std::fclose( f );
            std::printf( "    wrote %s\n", trimsPath );
        }
    }
    if ( features != nullptr ) std::fclose( features );
    // A soft preset's trim goes past the top of its fader (Engine.cpp, applyParams): 97 leads and 6 arps need more than
    // the fader has left and played up to 12 dB too softly (25.12.2026).
    {
        const ParamStore             ps;
        const int                    id = ps.base( ModuleE::POLY, 0 ) + poly::LEVEL;
        const std::vector<NoteEvent> one{ note( PartE::LEAD, 0.0, 4.0f, 62 ) };
        const auto                   played = [&]( float db )
        {
            ControlEvent c;
            c.m_param = static_cast<int16_t>( id );
            c.m_value = db / ( ps.desc( id ).m_maxValue - ps.desc( id ).m_minValue );
            const std::vector<float> y = renderBlocks( "", one, 1.5, 512, { c } );
            return rmsDb( y, 0.0, static_cast<double>( y.size() ) );
        };
        const double most = played( 17.0f ) - played( 0.0f ), least = played( -17.0f ) - played( 0.0f );
        check( std::fabs( most - 17.0 ) < 0.5 && std::fabs( least + 17.0 ) < 0.5,
               "a preset's trim reaches past the top of its fader",
               fmt( "17 dB up: %+.1f, 17 dB down: %+.1f", most, least ) );
    }
    // The composer's draw keeps the counter off the lead's oscillator (26.09.2026, Composer.cpp walkAt), as the recipes do.
    {
        ParamStore ps;
        ps.parseText( "compose.level_match=Off master.auto_gain=Off master.auto_tone=Off" );   // the plans only, no probe renders
        int same = 0, seen = 0;
        for ( uint64_t seed : { 864566672ull, 7ull, 42ull } )
        {
            Composer c( seed );
            for ( int t = 0; t < 8; ++t )
            {
                const TrackPlan    tp = c.track( ps, t );
                const SoundPreset *lead = Composer::presetOf( ps, tp, 3 );
                const SoundPreset *counter = Composer::presetOf( ps, tp, 4 );
                if ( lead == nullptr || counter == nullptr ) continue;
                ++seen;
                if ( presetSource( *lead ) == presetSource( *counter ) ) ++same;
            }
        }
        check( seen >= 20 && same == 0,
               "the composer's counter preset never plays the lead preset's oscillator, nor its wavetable",
               fmt( "%d tracks, %d with the same one", seen, same ) );
    }
    check( bad == 0, "every key of the preset table is a knob of its synth",
           bad == 0 ? std::string( "all found" ) : fmt( "%d unknown, first %s", bad, unknown.c_str() ) );
    check( wrongCount == 0 && dupNames == 0,
           "nine synths with 1024 presets at least, in whole groups, no name twice within a synth",
           fmt( "%d synths off the count, %d repeated names;%s", wrongCount, dupNames, detail.c_str() ) );
    if ( rendered > 0 )
        check( nonFinite == 0 && silent == 0 && loud == 0,
               "every preset sounds: finite, over -60 dB, peaks under +12 dB",
               fmt( "%d rendered: %d not finite, %d silent, %d too loud;%s", rendered, nonFinite, silent, loud,
                    detail.c_str() ) );
}

}   // namespace phostest
