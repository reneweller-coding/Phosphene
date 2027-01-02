/**
 * @file PresetBank.cpp
 * @brief The factory preset bank (26.09.2026; SoundPresets.h, bankPresets): groups of sixty-four presets for each of
 *        nine synths -- sixteen of them at first, 28 or 32 since 25.12.2026 --, built from the table
 *        Tools/presets/gen_bank.py writes (PresetBankData.inl).
 *
 * The user: "mindestens 1024 (sinnvolle!) Presets pro Synth ... mit ordentlichem Gebrauch der neuen
 * Modulationsfähigkeiten", named "cool ... angelehnt an die Preset-Namen im BerlinSchoolGenerator oder im AmbientSynth
 * ... sinnvoll untergliedert". The scheme is the BerlinSchoolGenerator's: a group is a submenu and an eight by eight
 * grid, its rows the synth's adjectives from dark to bright, its columns the group's nouns, so a name is two words and
 * says where on the grid the sound lies. A group's knobs each have a range and an axis -- the row's ('A'), the
 * column's ('B'), a seeded draw ('R') or a constant ('C') -- and are set in the knob's normalised space, so a
 * logarithmic range (a cutoff, a decay) spreads its eight steps evenly to the ear. A group also names the filter
 * models that suit it (one is drawn) and its modulation recipes (each with a chance; '@' becomes the next free LFO,
 * '#' the next free slot of the matrix, a source of -1 that LFO). The same index is always the same sound: new groups
 * go to the end of a bank.
 *
 * Since 27.12.2026 the grid is only where a bank came from: sixty-four neighbours a knob's turn apart were a handful of
 * sounds. A place holds a free draw of its group now (PresetWiden.h), the number of which PresetPicks.inl gives; which draws
 * those are Tools/preset_select.py decides by how they sound, as far from each other as a bank's size allows. The rows still
 * go from dark to bright, the columns from still to moving.
 * @author Rene Weller
 */
#include "phos/SoundPresets.h"
#include "phos/Dsp.h"
#include "phos/Modulation.h"
#include "phos/PresetWiden.h"
#include "phos/WaveTable.h"
#include "phos/WaveTableFile.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace phos
{

void darkenPreset( ParamStore &p, int instance, float octaves )
{
    const int b = p.base( ModuleE::POLY, instance );
    auto      less = [&]( int knob, float factor ) { p.set( b + knob, p.get( b + knob ) * factor ); };
    less( poly::CUTOFF, std::exp2( -octaves ) );
    less( poly::ENV_AMOUNT, std::exp2( -0.4f * octaves ) );
    less( poly::RESONANCE, std::exp2( -0.25f * octaves ) );
    // The second body does not pass the filter: its own colour and how far that walks, its breath and its dust.
    p.set( b + poly::TONE_COLOUR, std::max( 0.0f, p.get( b + poly::TONE_COLOUR ) - 0.25f * octaves ) );
    p.set( b + poly::MOTION_TINT, std::max( 0.0f, p.get( b + poly::MOTION_TINT ) - 0.2f * octaves ) );
    less( poly::TONE_WALK, std::exp2( -0.6f * octaves ) );
    less( poly::AIR, std::exp2( -octaves ) );
    less( poly::DUST, std::exp2( -octaves ) );
}

namespace bank
{

/** @brief One knob of a group: its key inside the module, its range, its axis; a table's spec in place of a range. */
struct Knob
{
    const char *m_key;     ///< e.g. "cutoff", "lfo@_rate", "mx#_amount"
    float       m_lo;      ///< the low end of the range (the constant for an axis of C)
    float       m_hi;      ///< the high end of the range
    char        m_axis;    ///< 'A' the row, 'B' the column, 'R' drawn, 'C' constant
    const char *m_table;   ///< for "table": "lane:\<WaveTableLane\>" or "list:\<index\>,\<index\>..."; else null
};
/** @brief A filter model a group allows, with the range of its mode. */
struct Filter
{
    int   m_model;    ///< the filter model
    float m_modeLo;   ///< the low end of its mode's range
    float m_modeHi;   ///< ... the high end
};
/** @brief A modulation recipe: its chance and its knobs. */
struct Mod
{
    float             m_chance;   ///< how often a preset of the group gets it, 0..1
    std::vector<Knob> m_knobs;    ///< the knobs it sets
};
/** @brief A group: its name, its eight nouns, its knobs, its filters and its modulation recipes. */
struct Group
{
    const char         *m_name;       ///< the group's name
    const char         *m_nouns[8];   ///< its eight nouns
    float               m_style[5];   ///< the group's weight in each style (StyleId order), for the composer's choice
    std::vector<Knob>   m_knobs;      ///< its knobs
    std::vector<Filter> m_filters;    ///< the filter models it allows
    std::vector<Mod>    m_mods;       ///< its modulation recipes
};
/** @brief A synth: its label, module and instance, its eight adjectives and its groups. */
struct Synth
{
    const char        *m_label;      ///< the bank's label: the module's key prefix
    ModuleE            m_module;     ///< the module
    int                m_instance;   ///< the instance
    const char        *m_adj[8];     ///< its eight adjectives
    std::vector<Group> m_groups;     ///< its groups
};
/** @brief A bank's level corrections (PresetTrims.inl). */
struct Trims
{
    const short *m_tenths;   ///< a preset's correction in tenths of a dB
    int          m_count;    ///< how many presets have one
};
/** @brief A bank's draws (PresetPicks.inl). */
struct Picks
{
    const short *m_draws;   ///< the number of the draw at every place
    int          m_count;   ///< how many places have one
};

/** @brief A bank's darkening (PresetDarks.inl). */
struct Darks
{
    const unsigned char *m_eighths;   ///< how far a preset is turned down, in eighths of an octave
    int                  m_count;     ///< how many presets have one
};

/** @brief A bank's clearness (PresetClear.inl). */
struct Clear
{
    const unsigned char *m_percent;   ///< how much of what is heard lies on the notes played, per cent
    const unsigned char *m_root;      ///< the anchor that takes (poly::ROOT), per cent
    int                  m_count;     ///< how many presets have one
};

#include "PresetBankData.inl"
#include "PresetTrims.inl"
#include "PresetDarks.inl"
#include "PresetClear.inl"
#include "PresetPicks.inl"

namespace
{

/**
 * @brief Replaces every @p from in @p s with @p to.
 * @param[in] s     the text
 * @param[in] from  the character replaced
 * @param[in] to    the number
 * @return the text replaced
 */
std::string replaceAll( std::string s, char from, int to )
{
    std::string out;
    for ( char c : s )
    {
        if ( c == from )
            out += std::to_string( to );
        else
            out += c;
    }
    return out;
}

/**
 * @brief The tables a "table" spec names (a library lane's or a list of indices).
 * @param[in] spec  the spec
 * @return the tables' parameter indices
 */
std::vector<int> tablesOf( const char *spec )
{
    std::vector<int>  out;
    const std::string s( spec != nullptr ? spec : "" );
    if ( s.rfind( "lane:", 0 ) == 0 )
    {
        const int lane = std::atoi( s.c_str() + 5 );
        if ( lane >= 0 && lane < NumWaveTableLanes ) out = waveTableLaneTables( static_cast<WaveTableLaneE>( lane ) );
    }
    else if ( s.rfind( "list:", 0 ) == 0 )
    {
        size_t i = 5;
        while ( i < s.size() )
        {
            out.push_back( std::atoi( s.c_str() + i ) );
            const size_t comma = s.find( ',', i );
            if ( comma == std::string::npos ) break;
            i = comma + 1;
        }
    }
    if ( out.empty() ) out.push_back( 0 );
    return out;
}

/**
 * @brief Sets knob @p key of the synth to the value its range and axis give at row @p row, column @p col.
 * @param[in,out] p     the parameters written to
 * @param[in]     s     the synth
 * @param[in]     key   the knob's key
 * @param[in]     lo    the range's low end
 * @param[in]     hi    its high end
 * @param[in]     axis  the axis
 * @param[in]     row   the grid's row, -1: a free draw, the axes are drawn too
 * @param[in]     col   the grid's column
 * @param[in,out] rng   the random stream
 * @return false when the key is unknown
 */
bool setKnob( ParamStore &p, const Synth &s, const std::string &key, float lo, float hi, char axis, int row, int col,
              Rng &rng )
{
    const std::string full =
        ( s.m_module == ModuleE::POLY ? std::string( PolyInstanceNames[s.m_instance] ) : std::string( s.m_label ) ) +
        "." + key;
    const int id = p.find( full );
    if ( id < 0 ) return false;
    float t = 0.0f;
    switch ( axis )
    {
    case 'A': t = row < 0 ? rng.uniform() : static_cast<float>( row ) / 7.0f; break;
    case 'B': t = col < 0 ? rng.uniform() : static_cast<float>( col ) / 7.0f; break;
    case 'R': t = rng.uniform(); break;
    default: t = 0.0f; break;
    }
    const ParamDesc &d = p.desc( id );
    if ( d.m_curve == CurveE::CHOICE || d.m_curve == CurveE::INT || d.m_curve == CurveE::TOGGLE )
    {
        p.set( id, std::round( lo + t * ( hi - lo ) ) );
    }
    else if ( axis == 'C' || lo == hi )
    {
        p.set( id, lo );
    }
    else
    {
        // A free draw goes a little beyond the group's range at both ends.
        if ( row < 0 ) t = 1.3f * t - 0.15f;
        const float a = p.toNormalised( id, lo ), b = p.toNormalised( id, hi );
        p.setNormalised( id, std::clamp( a + t * ( b - a ), 0.0f, 1.0f ) );
    }
    return true;
}

}   // namespace

/**
 * @brief A synth's place in the tables of trims and picks.
 * @param[in] s  the synth
 * @return 0 kick, 1 bass, 2 acid, 3 lead .. 8 drone
 */
int tableOf( const Synth &s )
{
    return s.m_module == ModuleE::KICK
               ? 0
               : ( s.m_module == ModuleE::BASS ? 1 : ( s.m_module == ModuleE::ACID ? 2 : 3 + s.m_instance ) );
}

/**
 * @brief One preset.
 * @param[in,out] p     a store to work in
 * @param[in]     s     the synth
 * @param[in]     g     the group
 * @param[in]     row   its row: the adjective, on the grid the axis A
 * @param[in]     col   its column: the noun, on the grid the axis B
 * @param[in]     draw  the number of a free draw, -1 the grid
 * @param[in]     dark  how far it is turned down (darkenPreset), octaves
 * @param[in]     root  the anchor under it (poly::ROOT; a polyphonic voice only)
 * @return the preset, its level not yet corrected
 */
SoundPreset one( ParamStore &p, const Synth &s, size_t g, int row, int col, int draw, float dark = 0.0f, float root = 0.0f )
{
    const int base = p.base( s.m_module, s.m_instance ), count = ParamStore::moduleCount( s.m_module );
    uint64_t  salt = 0x50524553'45544231ull;   // "PRESETB1"
    for ( const char *c = s.m_label; *c != 0; ++c ) salt = mixSeed( salt, static_cast<uint64_t>( *c ) );
    const Group &grp = s.m_groups[g];
    const int    nameRow = row, nameCol = col;
    for ( int k = 0; k < count; ++k ) p.set( base + k, p.defaultValue( base + k ) );
    Rng rng;
    rng.seed( mixSeed( salt, static_cast<uint64_t>( g * 64 ) +
                                 ( draw >= 0 ? 0x100000000ull * static_cast<uint64_t>( draw + 1 )
                                             : static_cast<uint64_t>( row * 8 + col ) ) ) );
    if ( draw >= 0 ) row = col = -1;   // every knob by itself (setKnob)
    for ( const Knob &k : grp.m_knobs )
    {
        if ( k.m_table != nullptr )
        {
            const std::vector<int> t = tablesOf( k.m_table );
            setKnob( p, s, "table",
                     static_cast<float>( t[static_cast<size_t>( rng.below( static_cast<int>( t.size() ) ) )] ), 0.0f,
                     'C', row, col, rng );
            continue;
        }
        setKnob( p, s, k.m_key, k.m_lo, k.m_hi, k.m_axis, row, col, rng );
    }
                if ( !grp.m_filters.empty() )
                {
                    const Filter &f =
                        grp.m_filters[static_cast<size_t>( rng.below( static_cast<int>( grp.m_filters.size() ) ) )];
                    setKnob( p, s, "filter_model", static_cast<float>( f.m_model ), 0.0f, 'C', row, col, rng );
                    setKnob( p, s, "filter_mode", f.m_modeLo, f.m_modeHi, 'R', row, col, rng );
                }
                int lfoNext = 1, slotNext = 1;
                for ( const Mod &m : grp.m_mods )
                {
                    const float roll = rng.uniform();
                    if ( roll >= m.m_chance || slotNext > ModSlots ) continue;
                    bool usesLfo = false;
                    for ( const Knob &k : m.m_knobs )
                        usesLfo = usesLfo || std::string( k.m_key ).find( '@' ) != std::string::npos;
                    if ( usesLfo && lfoNext > Lfos ) continue;
                    for ( const Knob &k : m.m_knobs )
                    {
                        const std::string key = replaceAll( replaceAll( k.m_key, '@', lfoNext ), '#', slotNext );
                        // A source of -1 is the LFO this recipe took (ModSource: LFO n is n).
                        const bool theLfo = key.find( "_src" ) != std::string::npos && k.m_lo < 0.0f;
                        if ( theLfo )
                            setKnob( p, s, key, static_cast<float>( lfoNext ), 0.0f, 'C', row, col, rng );
                        else
                            setKnob( p, s, key, k.m_lo, k.m_hi, k.m_axis, row, col, rng );
                    }
                    if ( usesLfo ) ++lfoNext;
                    ++slotNext;
                }
                if ( draw >= 0 )
                {
                    const std::string voice = s.m_module == ModuleE::POLY ? PolyInstanceNames[s.m_instance] : s.m_label;
                    PresetDraw        d( p, voice, rng );
                    if ( s.m_module == ModuleE::POLY )
                    {
                        widenPoly( d, voice, grp.m_name );
                        if ( draw >= SwellDraws && ( voice == "pad" || voice == "drone" ) )
                            widenSwell( d, voice == "drone" );
                    }
                    else if ( s.m_module == ModuleE::KICK )
                        widenKick( d );
                    else
                        widenMono( d, voice );
                    landSweep( d, 140.0f );   // (inside a sixteenth: testHarmonyAuditBank)
                }
                if ( dark > 0.0f ) darkenPreset( p, s.m_instance, dark );
                if ( root > 0.0f ) p.set( base + poly::ROOT, root );
                SoundPreset sp;
                sp.m_group = grp.m_name;
                sp.m_name = std::string( s.m_adj[nameRow] ) + " " + grp.m_nouns[nameCol];
                sp.m_text = moduleText( p, s.m_module, s.m_instance );
                sp.m_groupIndex = static_cast<int>( g );
                for ( int k = 0; k < 5; ++k ) sp.m_style[k] = grp.m_style[k];
                for ( int k = 0; k < count; ++k )
                    if ( !presetLeaves( s.m_module, k ) ) sp.m_values.emplace_back( k, p.get( base + k ) );
                return sp;
}

/**
 * @brief The presets of one synth of the bank.
 * @param[in] s  the synth
 * @return its presets
 */
std::vector<SoundPreset> build( const Synth &s )
{
    std::vector<SoundPreset> out;
    ParamStore               p;
    const int                synth = tableOf( s );
    out.reserve( s.m_groups.size() * static_cast<size_t>( PresetsPerGroup ) );
    for ( size_t g = 0; g < s.m_groups.size(); ++g )
        for ( int at = 0; at < PresetsPerGroup; ++at )
        {
            const int   i = static_cast<int>( out.size() );
            SoundPreset sp =
                one( p, s, g, at / 8, at % 8, i < PresetPicks[synth].m_count ? PresetPicks[synth].m_draws[i] : -1,
                     i < PresetDarks[synth].m_count ? 0.125f * static_cast<float>( PresetDarks[synth].m_eighths[i] ) : 0.0f,
                     i < PresetClear[synth].m_count ? 0.01f * static_cast<float>( PresetClear[synth].m_root[i] ) : 0.0f );
            if ( i < PresetTrims[synth].m_count )
                sp.m_trimDb = 0.1f * static_cast<float>( PresetTrims[synth].m_tenths[i] );
            if ( i < PresetClear[synth].m_count )
                sp.m_clear = 0.01f * static_cast<float>( PresetClear[synth].m_percent[i] );
            out.push_back( std::move( sp ) );
        }
    return out;
}

}   // namespace bank

int bankUnknownKeys( std::string *first )
{
    ParamStore p;
    int        bad = 0;
    for ( const bank::Synth &s : bank::synths() )
    {
        const std::string prefix =
            s.m_module == ModuleE::POLY ? std::string( PolyInstanceNames[s.m_instance] ) : std::string( s.m_label );
        auto check = [&]( const std::string &key )
        {
            if ( p.find( prefix + "." + key ) >= 0 ) return;
            if ( bad++ == 0 && first != nullptr ) *first = prefix + "." + key;
        };
        for ( const bank::Group &g : s.m_groups )
        {
            for ( const bank::Knob &k : g.m_knobs ) check( k.m_key );
            if ( !g.m_filters.empty() )
            {
                check( "filter_model" );
                check( "filter_mode" );
            }
            for ( const bank::Mod &m : g.m_mods )
                for ( const bank::Knob &k : m.m_knobs )
                {
                    std::string key = k.m_key;
                    for ( char &c : key )
                        if ( c == '@' || c == '#' ) c = '1';
                    check( key );
                }
        }
    }
    return bad;
}

std::vector<SoundPreset> bankPresets( ModuleE module, int instance )
{
    for ( const bank::Synth &s : bank::synths() )
        if ( s.m_module == module && ( module != ModuleE::POLY || s.m_instance == instance ) ) return bank::build( s );
    return {};
}

SoundPreset presetCandidate( ModuleE module, int instance, int group, int draw )
{
    ParamStore p;
    for ( const bank::Synth &s : bank::synths() )
        if ( s.m_module == module && ( module != ModuleE::POLY || s.m_instance == instance ) && group >= 0 &&
             group < static_cast<int>( s.m_groups.size() ) )
            return draw >= 0
                       ? bank::one( p, s, static_cast<size_t>( group ), 0, 0, draw )
                       : bank::one( p, s, static_cast<size_t>( group ), ( -1 - draw ) / 8 % 8, ( -1 - draw ) % 8, -1 );
    return {};
}

}   // namespace phos
