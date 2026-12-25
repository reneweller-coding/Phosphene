/**
 * @file JawariString.h
 * @brief The plucked string over the jawari: the oscillator of the sitar, the rabab and the tanpura (poly.osc "String").
 *
 * Goa trance quotes the instruments of the place it comes from, and a wavetable cannot play them: what makes a sitar is
 * that its overtones move while the note rings. So the string is a string -- a Karplus-Strong loop whose length depends
 * on its own swing:
 *
 *  - **The jawari** (Siddiq 2012; Issanchou et al. 2017; van Walstijn et al. 2016). The string lies on a broad, curved
 *    bridge, and the further it swings, the further from the bridge's edge it touches it: the vibrating length shortens
 *    with the amplitude, d = d0 (1 - beta |y|). The high partials are thrown up and swept down as the pluck decays --
 *    the buzz. poly.position sets beta, so the position's envelope, its LFO and the matrix open and close the bridge.
 *    The mean of |y| is taken off again: the buzz bends the wave, not the note.
 *  - **The pluck.** A string plucked at the fraction b of its length pushes the bridge with a pulse of the duty b
 *    (Fletcher and Rossing, "The Physics of Musical Instruments", chapter 2): partials sin(pi k b) / k, the same sum a
 *    pulse oscillator has. So poly.pulse_width is where the plectrum stands, poly.wave how hard its edge is.
 *  - **The ring.** Partial k falls (1 - s) + s k^2 times as fast as the fundamental, the law of a string with viscous
 *    and internal losses; s follows from poly.wave, the fundamental's own fall from poly.fm_decay, which means what it
 *    means for the FM's index: the time to e^-3. The loop's low pass is solved for s at every pitch, so a high note is
 *    not dull and a low one not glassy, and what the low pass delays is taken off the line, so every note is in tune.
 *  - **The tarab.** Two sympathetic strings, an octave and a twelfth above the note, driven by the string and ringing on
 *    behind it, left and right; poly.mix is their share as it is the share of a supersaw's sides.
 *
 * The glide of the voice (poly.glide) is the meend: setPitch() moves the length of the ringing string.
 *
 * @note After Skybreak's sitar (`Core/include/brk/synth/Sitar.h`, 2026) and Analemma's strings; new here are the solved
 *       loop filter, the pulse of the pluck and the compensated bridge.
 * @author Rene Weller
 */
#pragma once
#include "phos/Dsp.h"
#include <vector>

namespace phos
{

/** @brief One voice's string with its two sympathetic strings (see the file comment). */
class JawariString
{
public:
    /** @brief What tick() writes, one value per place. */
    enum OutE
    {
        MAIN = 0,      ///< the plucked string
        TARAB_LEFT,    ///< the sympathetic string at the octave
        TARAB_RIGHT,   ///< the sympathetic string at the twelfth
        SILENT,        ///< always zero: a slot without a string
        OUTS
    };

    /**
     * @brief Sets the rate, allocates the lines and silences.
     * @param[in] sr  the sample rate
     */
    void prepare( double sr );
    /** @brief Silences every loop. */
    void reset();
    /**
     * @brief Plucks the string.
     * @param[in]     hz        the pitch it starts at (a glide moves it, setPitch())
     * @param[in]     noteHz    the note's own pitch, which the sympathetic strings are tuned to
     * @param[in]     bright    0 a soft finger and a dull string, 1 a wire plectrum and a new one
     * @param[in]     place     where it is plucked, 0..1 of its length
     * @param[in]     decayMs   the fundamental's time to e^-3
     * @param[in,out] rng       the pluck's scratch
     */
    void pluck( double hz, double noteHz, float bright, float place, float decayMs, Rng &rng );
    /**
     * @brief Moves the ringing string's pitch (portamento, vibrato, the matrix).
     * @param[in] hz  the pitch
     */
    void setPitch( double hz );
    /**
     * @brief One sample.
     * @param[in]  buzz  the jawari, 0..1
     * @param[out] out   the outputs (OutE)
     */
    void tick( float buzz, float *out );

private:
    static constexpr int LineSize = 8192;   ///< every loop's line: down to 24 Hz at 192 kHz

    /** @brief One loop: a line, a low pass, a gain. */
    struct Loop
    {
        std::vector<float> m_line;             ///< the delay line
        double             m_length = 100.0;   ///< its length now, samples
        double             m_target = 100.0;   ///< the length it moves to
        float              m_damp = 0.3f;      ///< the low pass' coefficient
        float              m_gain = 0.0f;      ///< the loss per pass
        float              m_low = 0.0f;       ///< the low pass' state
        float              m_y = 0.0f;         ///< the last output
        float              m_drive = 0.0f;     ///< what it takes of the main string
    };
    /**
     * @brief Sets a loop's losses and its length for a pitch.
     * @param[in,out] l        the loop
     * @param[in]     hz       the pitch
     * @param[in]     seconds  the fundamental's time to e^-3
     * @param[in]     share    how much of its loss the low pass takes (s of the file comment)
     */
    void tune( Loop &l, double hz, double seconds, double share );
    /**
     * @brief The line's length for a pitch: the period less what the low pass delays it.
     * @param[in] hz    the pitch
     * @param[in] damp  the low pass' coefficient
     * @return the length, samples
     */
    double lengthFor( double hz, float damp ) const;
    /**
     * @brief One pass of a loop.
     * @param[in,out] l       the loop
     * @param[in]     in      what is added
     * @param[in]     length  the length it is read at
     * @return its output
     */
    float pass( Loop &l, float in, double length );

    double m_sr = 48000.0;    ///< the rate
    int    m_write = 0;       ///< the lines' write index
    Loop   m_main;            ///< the plucked string
    Loop   m_tarab[2];        ///< the sympathetic strings
    float  m_swing = 0.0f;    ///< the slow mean of the main string's |y|
    float  m_swingC = 0.0f;   ///< its coefficient
    float  m_moveC = 0.02f;   ///< how fast a length moves to its target
};

}   // namespace phos
