// DKC LAB - Voice to MIDI engine (framework independent, header only)
#pragma once

#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <functional>
#include <cstdint>

namespace dkc
{

//==============================================================================
// Simple RBJ biquad low-pass used as anti-alias filter before decimation
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void setLowpass (double sampleRate, double cutoff, double q = 0.7071)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * cutoff / sampleRate;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 - cw) * 0.5) / a0;
        b1 = (1.0 - cw) / a0;
        b2 = ((1.0 - cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
        z1 = z2 = 0;
    }

    inline float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void reset() { z1 = z2 = 0; }
};

//==============================================================================
// YIN pitch detector running on a decimated signal
class YinDetector
{
public:
    static constexpr int windowSize = 512;
    static constexpr int hopSize    = 64;

    void prepare (double sampleRate)
    {
        decimation = std::max (1, (int) std::floor (sampleRate / 11000.0));
        dsr = sampleRate / decimation;
        lp1.setLowpass (sampleRate, dsr * 0.21);
        lp2.setLowpass (sampleRate, dsr * 0.21);
        tauMin = std::max (2, (int) std::floor (dsr / 1400.0));   // highest pitch ~1.4 kHz
        tauMax = std::min (windowSize / 2 - 2, (int) std::ceil (dsr / 55.0)); // lowest ~55 Hz
        ring.assign (windowSize, 0.0f);
        lin.assign (windowSize, 0.0f);
        diff.assign (tauMax + 2, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        writePos = 0; decimCounter = 0; hopCounter = 0;
        lp1.reset(); lp2.reset();
    }

    /** Push one input sample. Returns true when a new analysis frame is ready. */
    inline bool push (float x)
    {
        const float f = lp2.process (lp1.process (x));
        if (++decimCounter < decimation)
            return false;
        decimCounter = 0;

        ring[(size_t) writePos] = f;
        writePos = (writePos + 1) % windowSize;

        if (++hopCounter >= hopSize)
        {
            hopCounter = 0;
            return true;
        }
        return false;
    }

    /** Analyse the current window. threshold ~0.1 (strict) .. 0.35 (loose) */
    void analyse (float threshold, float& freqOut, float& confidenceOut)
    {
        for (int i = 0; i < windowSize; ++i)
            lin[(size_t) i] = ring[(size_t) ((writePos + i) % windowSize)];

        const int integration = windowSize - tauMax - 1;

        // difference function
        diff[0] = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            const float* a = lin.data();
            const float* b = lin.data() + tau;
            for (int j = 0; j < integration; ++j)
            {
                const float d = a[j] - b[j];
                sum += d * d;
            }
            diff[(size_t) tau] = sum;
        }

        // cumulative mean normalised difference
        diff[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += diff[(size_t) tau];
            diff[(size_t) tau] = running > 0.0f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
        {
            if (diff[(size_t) tau] < threshold)
            {
                while (tau + 1 <= tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best < 0)
        {
            freqOut = 0.0f;
            confidenceOut = 0.0f;
            return;
        }

        // parabolic interpolation
        double refined = best;
        if (best > tauMin && best < tauMax)
        {
            const double s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
            const double denom = s0 - 2.0 * s1 + s2;
            if (std::abs (denom) > 1e-12)
                refined = best + 0.5 * (s0 - s2) / denom;
        }

        freqOut = (float) (dsr / refined);
        confidenceOut = std::clamp (1.0f - diff[(size_t) best], 0.0f, 1.0f);
    }

    double getHopSeconds() const { return hopSize / dsr; }
    int getHopInputSamples() const { return hopSize * decimation; }

private:
    Biquad lp1, lp2;
    int decimation = 4;
    double dsr = 11025.0;
    int tauMin = 8, tauMax = 200;
    std::vector<float> ring, lin, diff;
    int writePos = 0, decimCounter = 0, hopCounter = 0;
};

//==============================================================================
struct EngineSettings
{
    float gateDb        = -45.0f;  // input gate
    float sensitivity   = 0.5f;    // 0..1 -> YIN threshold
    float minNoteMs     = 60.0f;   // stability required before a note fires
    float releaseMs     = 60.0f;   // silence before note off
    float hysteresisCt  = 30.0f;   // extra cents needed to change note
    int   key           = 0;       // 0 = C
    int   scale         = 0;       // index into scale table
    int   transpose     = 0;       // semitones
    int   octave        = 0;       // octaves
    bool  dynamicVel    = true;
    int   fixedVelocity = 100;
    int   lowNote       = 28;      // E1
    int   highNote      = 96;      // C7
    bool  pitchBend     = false;
    int   bendRange     = 2;       // semitones, must match synth
};

inline const std::array<std::array<bool, 12>, 9>& getScaleMasks()
{
    static const std::array<std::array<bool, 12>, 9> masks {{
        {{ 1,1,1,1,1,1,1,1,1,1,1,1 }}, // Chromatic
        {{ 1,0,1,0,1,1,0,1,0,1,0,1 }}, // Major
        {{ 1,0,1,1,0,1,0,1,1,0,1,0 }}, // Natural minor
        {{ 1,0,1,1,0,1,0,1,1,0,0,1 }}, // Harmonic minor
        {{ 1,0,1,0,1,0,0,1,0,1,0,0 }}, // Major pentatonic
        {{ 1,0,0,1,0,1,0,1,0,0,1,0 }}, // Minor pentatonic
        {{ 1,0,0,1,0,1,1,1,0,0,1,0 }}, // Blues
        {{ 1,0,1,1,0,1,0,1,0,1,1,0 }}, // Dorian
        {{ 1,1,0,0,1,1,0,1,1,0,1,0 }}, // Phrygian dominant
    }};
    return masks;
}

inline const char* const* getScaleNames()
{
    static const char* const names[] = { "Chromatic", "Major", "Minor", "Harmonic Minor",
                                         "Major Penta", "Minor Penta", "Blues", "Dorian",
                                         "Phrygian Dom", nullptr };
    return names;
}

//==============================================================================
/** Converts pitch frames to MIDI note events. */
class VoiceToMidi
{
public:
    enum class EventType { noteOn, noteOff, pitchBend };
    struct Event { EventType type; int note; int value; int sampleOffset; };

    std::function<void (const Event&)> onEvent;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        detector.prepare (sampleRate);
        hopMs = (float) (detector.getHopSeconds() * 1000.0);
        reset();
    }

    void reset()
    {
        detector.reset();
        currentOut = -1; currentQ = -1;
        candQ = -1; candFrames = 0; silentFrames = 0;
        medianCount = 0;
        envelope = 0.0f;
        lastBend = 8192;
        lastRaw = -1.0f; lastConfidence = 0.0f;
    }

    /** Sends note-off for any held note. */
    void allNotesOff (int sampleOffset)
    {
        if (currentOut >= 0)
            emit ({ EventType::noteOff, currentOut, 0, sampleOffset });
        if (lastBend != 8192)
            emit ({ EventType::pitchBend, 0, 8192, sampleOffset });
        lastBend = 8192;
        currentOut = -1; currentQ = -1;
        candQ = -1; candFrames = 0;
    }

    void process (const float* mono, int numSamples, const EngineSettings& s)
    {
        settings = s;
        const float attack  = (float) std::exp (-1.0 / (0.003 * sr));
        const float release = (float) std::exp (-1.0 / (0.080 * sr));

        for (int i = 0; i < numSamples; ++i)
        {
            const float x = mono[i];
            const float a = std::abs (x);
            envelope = a > envelope ? attack * envelope + (1.0f - attack) * a
                                    : release * envelope + (1.0f - release) * a;

            if (detector.push (x))
                onFrame (i);
        }
    }

    // display info (read by UI)
    float lastRaw = -1.0f;        // fractional MIDI pitch of input (-1 = unvoiced)
    float lastConfidence = 0.0f;
    float lastLevelDb = -100.0f;
    int   currentOut = -1;        // MIDI note being sent

private:
    void emit (const Event& e) { if (onEvent) onEvent (e); }

    int quantise (float raw) const
    {
        const auto& mask = getScaleMasks()[(size_t) std::clamp (settings.scale, 0, 8)];
        const int base = (int) std::lround (raw);
        int best = base;
        float bestDist = 1e9f;
        for (int d = -6; d <= 6; ++d)
        {
            const int m = base + d;
            const int degree = ((m - settings.key) % 12 + 12) % 12;
            if (! mask[(size_t) degree])
                continue;
            const float dist = std::abs ((float) m - raw);
            if (dist < bestDist) { bestDist = dist; best = m; }
        }
        return best;
    }

    int velocityFor (float levelDb) const
    {
        if (! settings.dynamicVel)
            return std::clamp (settings.fixedVelocity, 1, 127);
        const float t = std::clamp ((levelDb - settings.gateDb) / 30.0f, 0.0f, 1.0f);
        return std::clamp ((int) std::lround (40.0f + t * 87.0f), 1, 127);
    }

    void startNote (int q, float levelDb, int offset)
    {
        const int out = std::clamp (q + settings.transpose + settings.octave * 12, 0, 127);
        if (currentOut >= 0)
            emit ({ EventType::noteOff, currentOut, 0, offset });
        currentQ = q;
        currentOut = out;
        emit ({ EventType::noteOn, out, velocityFor (levelDb), offset });
    }

    void stopNote (int offset)
    {
        if (currentOut >= 0)
            emit ({ EventType::noteOff, currentOut, 0, offset });
        currentOut = -1; currentQ = -1;
        if (lastBend != 8192)
        {
            emit ({ EventType::pitchBend, 0, 8192, offset });
            lastBend = 8192;
        }
    }

    void onFrame (int offset)
    {
        const float levelDb = 20.0f * std::log10 (envelope + 1e-9f);
        lastLevelDb = levelDb;

        // sensitivity 0..1 -> YIN threshold 0.08..0.40
        const float threshold = 0.08f + 0.32f * std::clamp (settings.sensitivity, 0.0f, 1.0f);
        float freq = 0.0f, conf = 0.0f;
        detector.analyse (threshold, freq, conf);

        bool voiced = levelDb > settings.gateDb && freq > 0.0f;
        float raw = -1.0f;

        if (voiced)
        {
            raw = 69.0f + 12.0f * std::log2 (freq / 440.0f);
            if (raw < (float) settings.lowNote - 0.5f || raw > (float) settings.highNote + 0.5f)
                voiced = false;
        }

        if (! voiced)
        {
            lastRaw = -1.0f;
            lastConfidence = 0.0f;
            medianCount = 0;
            candQ = -1; candFrames = 0;
            ++silentFrames;
            if (currentOut >= 0 && (float) silentFrames * hopMs >= settings.releaseMs)
                stopNote (offset);
            return;
        }

        silentFrames = 0;

        // 5-point median to kill octave blips
        for (int i = 4; i > 0; --i) medianBuf[(size_t) i] = medianBuf[(size_t) i - 1];
        medianBuf[0] = raw;
        medianCount = std::min (medianCount + 1, 5);
        std::array<float, 5> tmp {};
        std::copy (medianBuf.begin(), medianBuf.begin() + medianCount, tmp.begin());
        std::sort (tmp.begin(), tmp.begin() + medianCount);
        const float smooth = tmp[(size_t) (medianCount / 2)];

        lastRaw = smooth;
        lastConfidence = conf;

        const int q = quantise (smooth);

        if (currentOut < 0)
        {
            if (q == candQ) ++candFrames; else { candQ = q; candFrames = 1; }
            if ((float) candFrames * hopMs >= settings.minNoteMs)
            {
                startNote (q, levelDb, offset);
                candQ = -1; candFrames = 0;
            }
        }
        else if (q != currentQ && std::abs (smooth - (float) currentQ) > 0.5f + settings.hysteresisCt / 100.0f)
        {
            if (q == candQ) ++candFrames; else { candQ = q; candFrames = 1; }
            if ((float) candFrames * hopMs >= std::max (hopMs, settings.minNoteMs * 0.6f))
            {
                startNote (q, levelDb, offset);
                candQ = -1; candFrames = 0;
            }
        }
        else
        {
            candQ = -1; candFrames = 0;
        }

        if (settings.pitchBend && currentOut >= 0)
        {
            const float semis = std::clamp (smooth - (float) currentQ, -(float) settings.bendRange, (float) settings.bendRange);
            const int bend = std::clamp (8192 + (int) std::lround (semis / (float) settings.bendRange * 8191.0f), 0, 16383);
            if (std::abs (bend - lastBend) > 40)
            {
                lastBend = bend;
                emit ({ EventType::pitchBend, 0, bend, offset });
            }
        }
    }

    YinDetector detector;
    EngineSettings settings;
    double sr = 44100.0;
    float hopMs = 5.8f;
    float envelope = 0.0f;
    int currentQ = -1, candQ = -1, candFrames = 0, silentFrames = 0;
    std::array<float, 5> medianBuf {};
    int medianCount = 0;
    int lastBend = 8192;
};

} // namespace dkc
