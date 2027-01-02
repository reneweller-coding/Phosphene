/**
 * @file SoundPresets.h
 * @brief Sound presets for every synth, in groups (23.09.2026, round "Presets"; the bank since 26.09.2026).
 *
 * Since 26.09.2026 the factory presets are a bank (PresetBank.cpp, from Tools/presets/bank_spec.py and, since
 * 25.12.2026, bank_more.py): groups of sixty-four for each of nine synths -- kick, bass, acid and the six voices -- on
 * the BerlinSchoolGenerator's scheme, a group an eight by eight grid of the synth's adjectives (dark to bright) and the
 * group's nouns, each
 * preset with its filter model and its modulation drawn from the group's recipes. The composer plays them: a track
 * chooses one per synth by its style (Composer::presetOf) and sends it absolute (ControlEvent::Kind::Base). Until
 * then the presets were the composer's own recipes laid out on purpose (24.09.2026).
 *
 * A preset is the text of the module's knobs that differ from their defaults (ParamStore::parseText form), so a
 * user preset is the same thing saved from the knobs as they stand (moduleText).
 * @author Rene Weller
 */
#pragma once

#include "phos/Params.h"

#include <string>
#include <utility>
#include <vector>

namespace phos
{

constexpr int PresetsPerGroup = 64;   ///< a group's presets: eight adjectives by eight nouns

/** @brief One preset: where it is listed and what it sets. */
struct SoundPreset
{
    std::string m_group;   ///< the submenu ("FM", "Wavetables: Ambient", "Resonant", "Liquid", ...)
    std::string m_name;    ///< the entry
    std::string m_text;    ///< `key=value` lines of the module's knobs that differ from their defaults
    /** @name A bank preset's place and sound (26.09.2026; empty for a user preset)
     *  @{ */
    int   m_groupIndex = -1;                               ///< its group within the synth's
    float m_style[5] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };   ///< its group's weight in each style (StyleId order)
    std::vector<std::pair<int, float>>
          m_values;   ///< every knob the preset sets (all but presetLeaves), by index in the module
    float m_trimDb =
        0.0f;   ///< what brings it to the loudness of the synth's default knobs (PresetTrims.inl), the composer's offset on Level
    float m_clear =
        1.0f;   ///< the six polyphonic voices: how much of what is heard lies on the notes played (PresetClear.inl, 02.01.2027), 0..1
    /** @} */
};

/**
 * @brief How much of a pad's or a drone's heard energy must lie on the notes it plays for the composer to take it (02.01.2027).
 *
 * The user: every piece begins with "ein komplett schief klingendes Pad". The notes were right and every check of notes
 * passed; but in "Cosmic Gathering" 30 % of what the ear got of the pad lay on the chord, in "Vortex Mantra" 41 %: the
 * loudest partial was the third one of the chord's major third, a semitone beside the drone, held for sixteen bars. A plain
 * saw through a soft low pass at 600 Hz has 72 to 82 %, at 1200 Hz 61. The other presets stay in the browser.
 */
constexpr float ClearChord = 0.65f;

/**
 * @brief The factory presets of a synth: Module::Kick, Module::Bass, Module::Acid, or Module::Poly with the
 *        instance (PolyInstance order). Built once per synth, thread-safe; empty for any other module.
 * @param[in] module    the module
 * @param[in] instance  its instance
 * @return the presets, empty without a bank
 */
const std::vector<SoundPreset> &factoryPresets( ModuleE module, int instance = 0 );

/**
 * @brief Turns a voice's preset down: the filter with its envelope and resonance, the second body's colour, breath and dust.
 *
 * Written notes say little about where a pad is heard: on 30.12.2026 one written from E2 to B3 had its strongest partials
 * at B5, B6 and B7. The bank's table says how far each preset is turned down (PresetDarks.inl; testPresetBank writes it).
 * @param[in,out] p         the knobs
 * @param[in]     instance  the voice (PolyInstance order)
 * @param[in]     octaves   how far
 */
void darkenPreset( ParamStore &p, int instance, float octaves );

/**
 * @brief The bank's presets of a synth, built afresh (PresetBank.cpp; 26.09.2026): its groups x 64, the names adjective +
 *        noun. factoryPresets() caches them; empty for a module without a bank.
 * @param[in] module    the module
 * @param[in] instance  its instance
 * @return the presets, empty without a bank
 */
std::vector<SoundPreset> bankPresets( ModuleE module, int instance = 0 );
/**
 * @brief A sound of the bank as it is drawn, chosen for a place or not (27.12.2026; PresetWiden.h, Tools/preset_select.py).
 * @param[in] module    the synth
 * @param[in] instance  the instance of the polyphonic voices
 * @param[in] group     the synth's group, from 0
 * @param[in] draw      the draw's number; -1 .. -64 a place of the grid the bank was
 * @return the sound, its name that of the group's first place
 */
SoundPreset presetCandidate( ModuleE module, int instance, int group, int draw );
constexpr int FirstTableSource = 100;   ///< presetSource() of wavetable 0

/**
 * @brief What a polyphonic voice's preset makes its sound from, the measure by which the counter differs from the lead.
 * @param[in] preset  the preset
 * @return its first oscillator's engine (poly.osc), a wavetable as FirstTableSource + its table; -1 without one
 */
int presetSource( const SoundPreset &preset );
/**
 * @brief How many keys the bank's table names that no module has (tests); @p first gets the first.
 * @param[out] first  receives the first unknown key, or null
 * @return the number of unknown keys
 */
int bankUnknownKeys( std::string *first = nullptr );

/**
 * @brief Whether a preset leaves knob @p k of @p module alone: the level, the ducking and, on a polyphonic voice,
 *        the high pass and the trance gate -- where the mix and the form put the synth, not what it sounds like.
 * @param[in] module  the module
 * @param[in] k       the knob's index within the module
 * @return true when presets leave it alone
 */
bool presetLeaves( ModuleE module, int k );

/**
 * @brief Puts the module's knobs to their defaults and applies @p text (a preset's); presetLeaves() knobs stay.
 * @param[in,out] params    the parameters
 * @param[in]     module    the module
 * @param[in]     instance  its instance
 * @param[in]     text      the preset's text
 * @return false when a line of the text cannot be read
 */
bool applySoundPreset( ParamStore &params, ModuleE module, int instance, const std::string &text );

/**
 * @brief The module's knobs that differ from their defaults, as `key=value` lines (a user preset); presetLeaves() knobs
 *        are left out.
 * @param[in] params    the parameters
 * @param[in] module    the module
 * @param[in] instance  its instance
 * @return the key=value lines
 */
std::string moduleText( const ParamStore &params, ModuleE module, int instance = 0 );

}   // namespace phos
