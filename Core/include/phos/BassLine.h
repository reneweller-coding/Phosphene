/**
 * @file
 * @brief The track's two-bar bass line: what a style's bass plays besides its root (25.12.2026).
 *
 * Measured on the style's MIDI packs (statistics only: 60 basses of eight bars, 250 loops of two): a psytrance bass is two
 * bars in turn that share their rhythm and differ in their tones; it has three to four pitch classes, 67 to 75 % of its
 * notes are the tonic, and one pitch follows itself in 30 to 41 % of the cases. The first note of a beat is nearly always
 * the tonic, the third hardly half the time, and the even beats move more than the odd ones. Ours stood on the root with
 * 98 % of its notes, in all five styles alike.
 *
 * The line is drawn once per track, from a stream of its own, as a role per note -- the tonic, its octave, the track's
 * first other tone, its second -- over two bars of four beats of three slots. A pattern family with fewer notes a beat
 * reads the later slots, so that every family can play every line. The rules of the harmony hold (Harmony.h, rubsTonic): no
 * flat second, no leading tone and no tritone is ever drawn; those stay the pickups of Composer.cpp.
 * @author Rene Weller
 */
#pragma once

#include "phos/Form.h"
#include "phos/Patterns.h"
#include <cstdint>

namespace phos
{

constexpr int LineBars = 2;    ///< bars of a bass line
constexpr int LineBeats = 4;   ///< beats of a bar
constexpr int LineSlots = 3;   ///< notes of a beat, at most
constexpr int LineTones = 6;   ///< the tones a line may take: third, fourth, fifth, sixth, seventh below, second

/** @brief What a style asks of its bass. */
struct BassStyle
{
    double m_pattern[NumBassPatterns] = {};   ///< weights of the pattern families (BassPatterns)
    float  m_line = 0.0f;                     ///< chance that the track has a line, at the knob's default
    float  m_elsewhere = 0.0f;                ///< chance that its second bar stands on another root
    double m_tone[LineTones] = {};            ///< weights of the tones besides the tonic
};

/**
 * @brief The bass of a style.
 * @param[in] id  the style
 * @return its weights
 */
const BassStyle &bassStyle( StyleIdE id );

/** @brief What a note of the line plays. */
enum class LineRoleE : int8_t
{
    TONIC = 0,   ///< the bar's root
    OCTAVE,      ///< the octave over it
    FIRST,       ///< the track's first other tone
    SECOND       ///< its second one
};

/** @brief The bass line of a track. */
struct BassLine
{
    float     m_draw = 1.0f;                                 ///< the track's draw against the style's chance
    LineRoleE m_role[LineBars][LineBeats][LineSlots] = {};   ///< what each note plays
    int8_t    m_tone[2] = { 0, 0 };                          ///< the two other tones, semitones over the tonic
    int8_t    m_root[LineBeats] = {};   ///< the second bar's root per beat, semitones over the tonic
    /**
     * @brief Whether the line plays, at a setting of compose.bass_variation.
     * @param[in] style      the style's bass
     * @param[in] variation  the knob, 0..1
     * @return true when the track's bass is the line and not the root with its turns
     */
    bool on( const BassStyle &style, float variation ) const;
    /**
     * @brief The interval of one note.
     * @param[in] bar     the bar within the line, 0 or 1
     * @param[in] beat    the beat, 0..3
     * @param[in] slot    the slot, 0..2 (a family of n notes a beat reads the last n)
     * @param[in] climax  the second drop: beats that stand on the tonic throughout take its octave in the middle
     * @return semitones over the bass's root on the tonic
     */
    int semitones( int bar, int beat, int slot, bool climax ) const;
};

/**
 * @brief Draws a track's bass line.
 * @param[in] seed   the stream's seed
 * @param[in] style  the style's bass
 * @param[in] scale  the track's mode
 * @return the line
 */
BassLine drawBassLine( uint64_t seed, const BassStyle &style, int scale );

}   // namespace phos
