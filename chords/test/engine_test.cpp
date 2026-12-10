// Offline test: synthesize a piano-like chord progression and check what the engine hears.
// Build: g++ -O2 -std=c++17 chords/test/engine_test.cpp -o /tmp/ct && /tmp/ct
#include "../Source/ChordEngine.h"
#include <cstdio>
#include <random>
#include <map>

struct Step { const char* expect; std::vector<int> notes; double secs; };

int main()
{
    std::vector<Step> prog = {
        { "C",     { 48, 60, 64, 67 },     2.0 },
        { "Am",    { 45, 57, 60, 64 },     2.0 },
        { "F",     { 41, 57, 60, 65 },     2.0 },
        { "G7",    { 43, 59, 62, 65, 67 }, 2.0 },
        { "Dm7",   { 38, 57, 60, 62, 65 }, 2.0 },
        { "C/E",   { 40, 60, 64, 67 },     2.0 },
        { "Ebmaj7",{ 39, 58, 62, 63, 67 }, 2.0 },
        { "Bdim",  { 47, 59, 62, 65 },     2.0 },
    };
    int failures = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        dkc::AudioToChords eng;
        eng.prepare (sr);
        dkc::ChordSettings s;
        long long pos = 0;
        std::vector<std::pair<std::string, double>> chords;
        std::map<int,int> noteOns;
        eng.onChord = [&] (const dkc::Chord& c, int off) { chords.push_back ({ c.name(), (pos + off) / sr }); };
        eng.onEvent = [&] (const dkc::AudioToChords::Event& e) { if (e.type == dkc::AudioToChords::EventType::noteOn && ! e.chordVoice) noteOns[e.note]++; };

        std::mt19937 rng (7);
        std::normal_distribution<float> noise (0.0f, 0.003f);
        std::vector<float> buf;
        std::vector<double> starts;
        for (auto& st : prog)
        {
            starts.push_back (buf.size() / sr);
            const int len = (int) (st.secs * sr);
            for (int i = 0; i < len; ++i)
            {
                const double t = i / sr;
                double x = 0;
                for (int m : st.notes)
                {
                    const double f0 = 440.0 * std::pow (2.0, (m - 69) / 12.0);
                    const double env = std::exp (-t * 1.2) * std::min (1.0, t / 0.005);
                    for (int h = 1; h <= 10; ++h)
                    {
                        const double fh = f0 * h * std::sqrt (1 + 0.0002 * h * h);   // slight piano inharmonicity
                        if (fh > sr * 0.45) break;
                        x += env * std::sin (2 * dkc::kPi * fh * t) * std::pow (0.6, h - 1) * std::exp (-t * 0.4 * h);
                    }
                }
                buf.push_back ((float) (0.08 * x) + noise (rng));
            }
        }
        for (size_t i = 0; i < buf.size(); i += 512)
        {
            const int n = (int) std::min<size_t> (512, buf.size() - i);
            eng.process (buf.data() + i, n, s);
            pos += n;
        }
        printf ("sr=%.0f  key=%s\n  chords: ", sr, dkc::keyName (eng.currentKey).c_str());
        for (auto& c : chords) printf ("%s@%.2f  ", c.first.c_str(), c.second);
        printf ("\n  expect: ");
        for (size_t i = 0; i < prog.size(); ++i) printf ("%s@%.2f  ", prog[i].expect, starts[i]);
        // check: for each step the chord active at mid-step
        printf ("\n  at mid-step: ");
        for (size_t i = 0; i < prog.size(); ++i)
        {
            const double t = starts[i] + 0.6;
            std::string cur = "N.C.";
            for (auto& c : chords) if (c.second <= t) cur = c.first;
            const bool ok = cur == prog[i].expect;
            failures += ! ok;
            printf ("%s%s ", cur.c_str(), ok ? "" : "(X)");
        }
        printf ("\n  notes detected: ");
        for (auto& [n, c] : noteOns) printf ("%d:%d ", n, c);
        printf ("\n");
    }
    printf ("%d chord errors\n", failures);
    return failures == 0 ? 0 : 1;
}
