#pragma once

// DKC CHORDS engine: polyphonic audio -> MIDI notes + chord recognition + key detection.
// No framework dependency (plain C++17) so it can be unit-tested offline.
//
// Pipeline (every hop of ~21 ms):
//   Hann-windowed FFT (~186 ms window) -> spectral peaks (parabolic interpolation)
//   -> iterative harmonic-sum multi-pitch estimation with spectral-smoothness subtraction
//   -> per-note on/off state machine (min length, release, re-strike detection)
//   -> pitch-class chroma -> chord-template matching (+ bass for slash chords) with hold time
//   -> long-term chroma vs Krumhansl-Kessler profiles for the song key.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace dkc
{

constexpr double kPi = 3.14159265358979323846;   // M_PI is not defined by MSVC

//==============================================================================
struct ChordQuality
{
    const char* suffix;
    int tones[5];
    int numTones;
    int level;      // 0 = triads/power, 1 = 7ths & 6ths, 2 = extended (9ths, add9)
};

inline const std::vector<ChordQuality>& chordQualities()
{
    static const std::vector<ChordQuality> q = {
        { "",      { 0, 4, 7 },          3, 0 },
        { "m",     { 0, 3, 7 },          3, 0 },
        { "dim",   { 0, 3, 6 },          3, 0 },
        { "aug",   { 0, 4, 8 },          3, 0 },
        { "sus2",  { 0, 2, 7 },          3, 0 },
        { "sus4",  { 0, 5, 7 },          3, 0 },
        { "5",     { 0, 7 },             2, 0 },
        { "7",     { 0, 4, 7, 10 },      4, 1 },
        { "maj7",  { 0, 4, 7, 11 },      4, 1 },
        { "m7",    { 0, 3, 7, 10 },      4, 1 },
        { "m7b5",  { 0, 3, 6, 10 },      4, 1 },
        { "dim7",  { 0, 3, 6, 9 },       4, 1 },
        { "6",     { 0, 4, 7, 9 },       4, 1 },
        { "m6",    { 0, 3, 7, 9 },       4, 1 },
        { "7sus4", { 0, 5, 7, 10 },      4, 1 },
        { "mMaj7", { 0, 3, 7, 11 },      4, 2 },
        { "add9",  { 0, 4, 7, 14 },      4, 2 },
        { "madd9", { 0, 3, 7, 14 },      4, 2 },
        { "9",     { 0, 4, 7, 10, 14 },  5, 2 },
        { "maj9",  { 0, 4, 7, 11, 14 },  5, 2 },
        { "m9",    { 0, 3, 7, 10, 14 },  5, 2 },
    };
    return q;
}

enum class Spelling { common, sharps, flats };

inline const char* pitchClassName (int pc, Spelling sp)
{
    static const char* sharps[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flatsN[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    static const char* common[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    pc = ((pc % 12) + 12) % 12;
    return sp == Spelling::sharps ? sharps[pc] : sp == Spelling::flats ? flatsN[pc] : common[pc];
}

/** Keys 0-11 = C..B major, 12-23 = C..B minor. Returns how chord roots should be spelled in that key. */
inline Spelling spellingForKey (int key)
{
    if (key < 0) return Spelling::common;
    const int major = key < 12 ? key : (key + 3) % 12;          // relative major
    switch (major)
    {
        case 0:                         return Spelling::common;   // C / Am
        case 7: case 2: case 9: case 4: case 11: case 6:
                                        return Spelling::sharps;   // G D A E B F#
        default:                        return Spelling::flats;    // F Bb Eb Ab Db
    }
}

inline std::string keyName (int key)
{
    if (key < 0) return "--";
    const int pc = key % 12;
    Spelling sp = spellingForKey (key);
    if (sp == Spelling::common) sp = Spelling::sharps;
    if (key < 12 && pc == 6) sp = Spelling::sharps;               // F# major rather than Gb
    return std::string (pitchClassName (pc, sp)) + (key < 12 ? " major" : " minor");
}

struct Chord
{
    int root = -1;     // -1 = no chord (N.C.)
    int quality = 0;   // index into chordQualities()
    int bass = -1;     // pitch class of a slash bass, -1 = root position

    bool isNone() const { return root < 0; }
    bool operator== (const Chord& o) const
    {
        if (root < 0 || o.root < 0) return root < 0 && o.root < 0;
        return root == o.root && quality == o.quality && bass == o.bass;
    }
    bool operator!= (const Chord& o) const { return ! (*this == o); }

    /** Packs into one int so it can live in a std::atomic<int>. */
    int pack() const { return (root + 1) | (quality << 5) | ((bass + 1) << 11); }
    static Chord unpack (int v) { Chord c; c.root = (v & 31) - 1; c.quality = (v >> 5) & 63; c.bass = ((v >> 11) & 31) - 1; return c; }

    std::string name (Spelling sp = Spelling::common) const
    {
        if (root < 0) return "N.C.";
        std::string s = pitchClassName (root, sp);
        s += chordQualities()[(size_t) quality].suffix;
        if (bass >= 0) { s += "/"; s += pitchClassName (bass, sp); }
        return s;
    }
};

//==============================================================================
struct ChordSettings
{
    float gateDb        = -50.0f;   // input level below which nothing is detected
    float sensitivity   = 0.5f;     // 0..1, higher = finds quieter notes inside chords
    float minNoteMs     = 60.0f;
    float releaseMs     = 80.0f;
    float chordHoldMs   = 150.0f;   // a new chord must be stable this long before it is shown/sent
    int   maxPoly       = 6;
    int   lowNote       = 36;
    int   highNote      = 96;
    int   transpose     = 0;
    bool  dynamicVel    = true;
    int   fixedVelocity = 100;
    int   mode          = 2;        // 0 = notes, 1 = chords, 2 = notes + chords
    int   complexity    = 1;        // 0 triads, 1 sevenths, 2 extended
    int   chordOctave   = 3;        // chord root placed at C<oct> (C3 = MIDI 48)
    bool  chordBass     = true;     // add a bass note one octave below the chord
};

//==============================================================================
class SimpleFFT
{
public:
    void prepare (int n)
    {
        size = n;
        levels = 0;
        while ((1 << levels) < n) ++levels;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            twiddle[(size_t) i] = std::polar (1.0f, -2.0f * (float) kPi * (float) i / (float) n);
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < levels; ++b) r |= ((i >> b) & 1) << (levels - 1 - b);
            rev[(size_t) i] = r;
        }
    }

    void forward (std::vector<std::complex<float>>& x) const
    {
        for (int i = 0; i < size; ++i)
            if (i < rev[(size_t) i]) std::swap (x[(size_t) i], x[(size_t) rev[(size_t) i]]);
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len / 2, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const auto t = x[(size_t) (i + j + half)] * twiddle[(size_t) (j * step)];
                    x[(size_t) (i + j + half)] = x[(size_t) (i + j)] - t;
                    x[(size_t) (i + j)] += t;
                }
        }
    }

private:
    int size = 0, levels = 0;
    std::vector<std::complex<float>> twiddle;
    std::vector<int> rev;
};

//==============================================================================
class AudioToChords
{
public:
    enum class EventType { noteOn, noteOff };
    struct Event { EventType type; int note; int velocity; int sampleOffset; bool chordVoice; };

    std::function<void (const Event&)> onEvent;
    std::function<void (const Chord&, int sampleOffset)> onChord;

    //==== display state (read by UI via the processor) =========================
    float lastLevelDb = -100.0f;
    std::array<float, 12> chromaDisplay {};       // 0..1
    std::array<bool, 128> detected {};            // pitches found in the latest frame
    std::array<bool, 128> sounding {};            // notes currently held by the tracker
    Chord currentChord;
    int currentKey = -1;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        fftSize = sr <= 50000.0 ? 8192 : (sr <= 100000.0 ? 16384 : 32768);
        hop = fftSize / 8;
        fft.prepare (fftSize);
        window.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * (float) kPi * (float) i / (float) fftSize);
        ring.assign ((size_t) fftSize, 0.0f);
        spec.resize ((size_t) fftSize);
        db.resize ((size_t) fftSize / 2 + 1);
        kMax = std::min (fftSize / 2 - 2, (int) (maxFreq * fftSize / sr));
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        writePos = 0;
        hopCounter = 0;
        for (auto& t : tracks) t = NoteTrack();
        emitted.fill (-1);
        chordVoice.clear();
        chroma.fill (0.0f);
        bassChroma.fill (0.0f);
        keyAcc.fill (0.0f);
        keyFrames = 0;
        silentFrames = 1000;
        pending = currentChord = Chord();
        pendingCount = 0;
        detected.fill (false);
        sounding.fill (false);
        currentKey = -1;
    }

    double getHopSeconds() const { return hop / sr; }

    /** Roughly how late a note is reported after it actually starts (used to line up recorded takes). */
    int detectionDelaySamples (const ChordSettings& s) const
    {
        return (int) (0.30 * fftSize) + (framesFor (s.minNoteMs) - 1) * hop;
    }

    void process (const float* x, int n, const ChordSettings& s)
    {
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) writePos] = x[i];
            if (++writePos >= fftSize) writePos = 0;
            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                analyse (s, i);
            }
        }
        lastSettings = s;
    }

    /** Sends note-offs for everything this engine has sent (notes + chord voicing). */
    void allNotesOff (int offset)
    {
        for (int m = 0; m < 128; ++m)
            if (emitted[(size_t) m] >= 0)
            {
                send ({ EventType::noteOff, emitted[(size_t) m], 0, offset, false });
                emitted[(size_t) m] = -1;
            }
        releaseChordVoice (offset);
    }

private:
    struct Peak { float midi; float amp; };
    struct NoteTrack
    {
        bool active = false;
        int on = 0, off = 0, sinceStart = 0;
        float level = -100.0f;
        std::array<float, 3> recent { -100.0f, -100.0f, -100.0f };
    };
    struct Found { int midi; float sal; };

    static constexpr float maxFreq = 5000.0f;
    static constexpr int maxHarm = 8;

    double sr = 44100.0;
    int fftSize = 8192, hop = 1024, kMax = 0;
    SimpleFFT fft;
    std::vector<float> window, ring, db;
    std::vector<std::complex<float>> spec;
    int writePos = 0, hopCounter = 0;

    std::vector<Peak> peaks;
    std::vector<float> rem;
    std::vector<Found> found;

    std::array<NoteTrack, 128> tracks;
    std::array<int, 128> emitted {};
    std::vector<int> chordVoice;

    std::array<float, 12> chroma {}, bassChroma {}, keyAcc {};
    int keyFrames = 0, frameCounter = 0, silentFrames = 1000;
    Chord pending;
    int pendingCount = 0;
    ChordSettings lastSettings;

    int framesFor (float ms) const { return std::max (1, (int) std::lround (ms / 1000.0 / getHopSeconds())); }
    static double midiToHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

    void send (const Event& e) { if (onEvent) onEvent (e); }

    //==========================================================================
    void analyse (const ChordSettings& s, int offset)
    {
        const int N = fftSize;
        double sumSq = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const float v = ring[(size_t) ((writePos + i) % N)];
            spec[(size_t) i] = { v * window[(size_t) i], 0.0f };
            if (i >= N - 2 * hop) sumSq += (double) v * v;
        }
        lastLevelDb = (float) (10.0 * std::log10 (sumSq / (2.0 * hop) + 1e-12) + 3.01);

        found.clear();
        if (lastLevelDb > s.gateDb)
        {
            fft.forward (spec);
            findPeaks (s);
            multiPitch (s);
        }

        detected.fill (false);
        for (auto& f : found) detected[(size_t) f.midi] = true;

        trackNotes (s, offset);
        updateChord (s, offset);
        updateKey();
    }

    void findPeaks (const ChordSettings& s)
    {
        const float norm = 4.0f / (float) fftSize;
        float maxDb = -200.0f;
        for (int k = 1; k <= kMax + 1; ++k)
        {
            const float d = 20.0f * std::log10 (std::abs (spec[(size_t) k]) * norm + 1e-9f);
            db[(size_t) k] = d;
            maxDb = std::max (maxDb, d);
        }
        const float floorDb = std::max (s.gateDb - 12.0f, maxDb - (35.0f + 25.0f * s.sensitivity));
        const int kMin = std::max (2, (int) (30.0 * fftSize / sr));

        peaks.clear();
        for (int k = kMin; k <= kMax; ++k)
        {
            const float a = db[(size_t) k - 1], b = db[(size_t) k], c = db[(size_t) k + 1];
            if (b <= floorDb || b <= a || b < c) continue;
            const float den = a - 2.0f * b + c;
            const float p = den < 0.0f ? 0.5f * (a - c) / den : 0.0f;
            const double f = (k + p) * sr / fftSize;
            const float pdb = b - 0.25f * (a - c) * p;
            peaks.push_back ({ (float) (69.0 + 12.0 * std::log2 (f / 440.0)), std::pow (10.0f, pdb / 20.0f) });
        }
        rem.resize (peaks.size());
        for (size_t i = 0; i < peaks.size(); ++i) rem[i] = peaks[i].amp;
    }

    int findPeak (float target, float tol) const
    {
        auto it = std::lower_bound (peaks.begin(), peaks.end(), target - tol,
                                    [] (const Peak& p, float v) { return p.midi < v; });
        int best = -1;
        float bestA = 0.0f;
        for (; it != peaks.end() && it->midi <= target + tol; ++it)
        {
            const int idx = (int) (it - peaks.begin());
            if (rem[(size_t) idx] > bestA) { bestA = rem[(size_t) idx]; best = idx; }
        }
        return best;
    }

    void multiPitch (const ChordSettings& s)
    {
        if (peaks.empty()) return;
        const float relThresh = 0.30f - 0.22f * s.sensitivity;
        const float gateLin = std::pow (10.0f, s.gateDb / 20.0f);
        float firstSal = 0.0f;
        std::array<bool, 128> taken {};

        for (int iter = 0; iter < std::max (1, s.maxPoly); ++iter)
        {
            float bestSal = 0.0f;
            int bestM = -1;
            std::array<int, maxHarm + 1> bestIdx {};
            std::array<float, maxHarm + 1> bestAmp {};

            for (int m = std::max (0, s.lowNote); m <= std::min (127, s.highNote); ++m)
            {
                if (taken[(size_t) m]) continue;
                const double f0 = midiToHz (m);
                std::array<int, maxHarm + 1> idx; idx.fill (-1);
                std::array<float, maxHarm + 1> a {};
                float maxA = 0.0f, sal = 0.0f;
                for (int h = 1; h <= maxHarm; ++h)
                {
                    if (f0 * h > maxFreq) break;
                    const float tm = (float) m + 12.0f * std::log2 ((float) h);
                    const int i = findPeak (tm, h <= 6 ? 0.35f : 0.5f);
                    if (i < 0) continue;
                    idx[(size_t) h] = i;
                    a[(size_t) h] = rem[(size_t) i];
                    maxA = std::max (maxA, a[(size_t) h]);
                    sal += a[(size_t) h] / std::sqrt ((float) h);
                }
                if (a[1] <= 0.0f || a[1] < 0.05f * maxA) continue;   // needs a real fundamental
                if (sal > bestSal) { bestSal = sal; bestM = m; bestIdx = idx; bestAmp = a; }
            }

            if (bestM < 0 || bestSal < gateLin) break;
            if (iter == 0) firstSal = bestSal;
            else if (bestSal < firstSal * relThresh) break;

            taken[(size_t) bestM] = true;
            found.push_back ({ bestM, bestSal });

            // remove this note's harmonics (spectral smoothness: shared partials keep their excess)
            for (int h = 1; h <= maxHarm; ++h)
            {
                const int i = bestIdx[(size_t) h];
                if (i < 0) continue;
                float expected = bestAmp[(size_t) h];
                if (h > 1)
                {
                    const float nb = (bestAmp[(size_t) h - 1] + bestAmp[(size_t) h]
                                      + (h < maxHarm ? bestAmp[(size_t) h + 1] : 0.0f)) / 3.0f;
                    expected = std::min (expected, nb * 1.2f);
                }
                rem[(size_t) i] = std::max (0.0f, rem[(size_t) i] - expected);
            }
        }
    }

    int velocityFor (const ChordSettings& s, float levelDb) const
    {
        if (! s.dynamicVel) return std::clamp (s.fixedVelocity, 1, 127);
        const float t = (levelDb - s.gateDb) / 40.0f;
        return std::clamp ((int) std::lround (35.0f + 92.0f * t), 1, 127);
    }

    void startNote (const ChordSettings& s, int m, int vel, int offset)
    {
        sounding[(size_t) m] = true;
        if (s.mode == 1) return;
        const int out = m + s.transpose;
        if (out < 0 || out > 127) return;
        send ({ EventType::noteOn, out, vel, offset, false });
        emitted[(size_t) m] = out;
    }

    void stopNote (int m, int offset)
    {
        sounding[(size_t) m] = false;
        if (emitted[(size_t) m] >= 0)
        {
            send ({ EventType::noteOff, emitted[(size_t) m], 0, offset, false });
            emitted[(size_t) m] = -1;
        }
    }

    void trackNotes (const ChordSettings& s, int offset)
    {
        const int minFrames = framesFor (s.minNoteMs), relFrames = framesFor (s.releaseMs);
        std::array<float, 128> lvl; lvl.fill (-100.0f);
        for (auto& f : found) lvl[(size_t) f.midi] = 20.0f * std::log10 (f.sal + 1e-9f);

        for (int m = 0; m < 128; ++m)
        {
            auto& t = tracks[(size_t) m];
            const bool det = detected[(size_t) m];
            const float minRecent = std::min ({ t.recent[0], t.recent[1], t.recent[2] });

            if (det)
            {
                t.on++; t.off = 0; t.sinceStart++;
                t.level = lvl[(size_t) m];
                if (! t.active && t.on >= minFrames)
                {
                    t.active = true; t.sinceStart = 0;
                    startNote (s, m, velocityFor (s, t.level), offset);
                }
                else if (t.active && t.sinceStart > minFrames + 6 && t.level - minRecent > 6.0f)
                {
                    // re-strike of a held note
                    stopNote (m, offset);
                    t.sinceStart = 0;
                    startNote (s, m, velocityFor (s, t.level), offset);
                }
            }
            else
            {
                t.off++; t.on = 0;
                if (t.active && t.off >= relFrames) { t.active = false; stopNote (m, offset); }
            }
            t.recent = { t.recent[1], t.recent[2], det ? t.level : -100.0f };
        }
    }

    //==========================================================================
    Chord matchChord (const std::array<float, 12>& c, int bassPc, int complexity) const
    {
        float norm = 0.0f;
        for (float v : c) norm += v * v;
        norm = std::sqrt (norm);
        if (norm < 1e-6f) return {};

        const auto& Q = chordQualities();
        float bestScore = -1.0f;
        Chord best;
        for (int root = 0; root < 12; ++root)
            for (size_t q = 0; q < Q.size(); ++q)
            {
                if (Q[q].level > complexity) continue;
                float sum = 0.0f;
                for (int t = 0; t < Q[q].numTones; ++t) sum += c[(size_t) ((root + Q[q].tones[t]) % 12)];
                float score = sum / (norm * std::sqrt ((float) Q[q].numTones));
                if (Q[q].numTones > 3) score -= 0.025f * (float) (Q[q].numTones - 3);
                if (Q[q].numTones < 3) score -= 0.04f;
                if (bassPc == root) score += 0.06f;
                if (score > bestScore) { bestScore = score; best.root = root; best.quality = (int) q; }
            }
        if (bestScore < 0.55f) return {};

        best.bass = -1;
        if (bassPc >= 0 && bassPc != best.root)
            for (int t = 0; t < Q[(size_t) best.quality].numTones; ++t)
                if ((best.root + Q[(size_t) best.quality].tones[t]) % 12 == bassPc) best.bass = bassPc;
        return best;
    }

    void releaseChordVoice (int offset)
    {
        for (int n : chordVoice) send ({ EventType::noteOff, n, 0, offset, true });
        chordVoice.clear();
    }

    void sendChordVoice (const ChordSettings& s, const Chord& c, int offset)
    {
        releaseChordVoice (offset);
        if (c.isNone() || s.mode == 0) return;
        const auto& q = chordQualities()[(size_t) c.quality];
        const int base = 12 * (std::clamp (s.chordOctave, 0, 8) + 1) + c.root + s.transpose;
        float lv = -100.0f;
        for (auto& f : found) lv = std::max (lv, 20.0f * std::log10 (f.sal + 1e-9f));
        const int vel = velocityFor (s, lv > -99.0f ? lv : s.gateDb + 25.0f);

        auto add = [&] (int n)
        {
            if (n < 0 || n > 127) return;
            if (std::find (chordVoice.begin(), chordVoice.end(), n) != chordVoice.end()) return;
            send ({ EventType::noteOn, n, vel, offset, true });
            chordVoice.push_back (n);
        };
        if (s.chordBass)
            add (12 * std::clamp (s.chordOctave, 0, 8) + (c.bass >= 0 ? c.bass : c.root) + s.transpose);
        for (int t = 0; t < q.numTones; ++t) add (base + q.tones[t]);
    }

    void updateChord (const ChordSettings& s, int offset)
    {
        const float a = (float) std::exp (-getHopSeconds() / 0.15);
        const float b = (float) std::exp (-getHopSeconds() / 0.08);

        std::array<float, 12> frame {};
        int lowest = 200;
        for (auto& f : found)
        {
            frame[(size_t) (f.midi % 12)] += std::sqrt (f.sal);
            lowest = std::min (lowest, f.midi);
        }
        for (int i = 0; i < 12; ++i) chroma[(size_t) i] = a * chroma[(size_t) i] + (1.0f - a) * frame[(size_t) i];

        if (found.empty()) silentFrames++;
        else
        {
            silentFrames = 0;
            for (int i = 0; i < 12; ++i)
                bassChroma[(size_t) i] = b * bassChroma[(size_t) i] + (1.0f - b) * (i == lowest % 12 ? 1.0f : 0.0f);
            for (int i = 0; i < 12; ++i) keyAcc[(size_t) i] += frame[(size_t) i];
            keyFrames++;
        }

        float cmax = 0.0f;
        for (float v : chroma) cmax = std::max (cmax, v);
        for (int i = 0; i < 12; ++i) chromaDisplay[(size_t) i] = cmax > 0.0f ? chroma[(size_t) i] / cmax : 0.0f;

        int bassPc = -1;
        float bmax = 0.25f;
        for (int i = 0; i < 12; ++i) if (bassChroma[(size_t) i] > bmax) { bmax = bassChroma[(size_t) i]; bassPc = i; }

        Chord cand;
        if (silentFrames <= framesFor (s.releaseMs) + 2)
            cand = matchChord (chroma, bassPc, s.complexity);

        if (cand == pending) pendingCount++;
        else { pending = cand; pendingCount = 1; }

        const int hold = pending.isNone() ? framesFor (s.releaseMs) : framesFor (s.chordHoldMs);
        if (pending != currentChord && pendingCount >= hold)
        {
            currentChord = pending;
            sendChordVoice (s, currentChord, offset);
            if (onChord) onChord (currentChord, offset);
        }
        else if (s.mode != 0 && ! currentChord.isNone() && chordVoice.empty())
            sendChordVoice (s, currentChord, offset);
    }

    void updateKey()
    {
        // slowly forget old material (~40 s)
        const float d = (float) std::exp (-getHopSeconds() / 40.0);
        for (auto& v : keyAcc) v *= d;
        if (++frameCounter % 8 != 0) return;
        if (keyFrames < (int) (3.0 / getHopSeconds())) { currentKey = -1; return; }

        static const float major[] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        static const float minor[] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

        float mean = 0.0f;
        for (float v : keyAcc) mean += v;
        mean /= 12.0f;
        if (mean <= 0.0f) return;

        float best = -2.0f;
        int bestKey = -1;
        for (int k = 0; k < 24; ++k)
        {
            const float* prof = k < 12 ? major : minor;
            const int tonic = k % 12;
            float pm = 0.0f;
            for (int i = 0; i < 12; ++i) pm += prof[i];
            pm /= 12.0f;
            float num = 0.0f, dx = 0.0f, dy = 0.0f;
            for (int i = 0; i < 12; ++i)
            {
                const float x = keyAcc[(size_t) ((tonic + i) % 12)] - mean, y = prof[i] - pm;
                num += x * y; dx += x * x; dy += y * y;
            }
            const float r = num / std::sqrt (dx * dy + 1e-12f);
            if (r > best) { best = r; bestKey = k; }
        }
        currentKey = best > 0.3f ? bestKey : -1;
    }
};

} // namespace dkc
