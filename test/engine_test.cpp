#include "../Source/VoiceEngine.h"
#include <cstdio>
#include <random>

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        dkc::VoiceToMidi v;
        v.prepare (sr);
        std::vector<std::pair<int,int>> ons;
        long long pos = 0;
        v.onEvent = [&] (const dkc::VoiceToMidi::Event& e) {
            if (e.type == dkc::VoiceToMidi::EventType::noteOn) ons.push_back ({ e.note, (int) ((pos + e.sampleOffset) * 1000 / sr) });
        };
        dkc::EngineSettings s;
        std::mt19937 rng (1);
        std::normal_distribution<float> noise (0.0f, 0.01f);

        // notes: midi, ms on, ms gap  (voice-like: harmonics + vibrato + noise)
        int seq[][2] = { {57, 400}, {60, 300}, {64, 300}, {67, 250}, {45, 400}, {79, 300} };
        std::vector<float> buf;
        double phase = 0;
        for (auto& n : seq)
        {
            double f0 = 440.0 * std::pow (2.0, (n[0] - 69) / 12.0);
            int len = (int) (n[1] * sr / 1000), gap = (int) (0.12 * sr);
            for (int i = 0; i < len; ++i)
            {
                double f = f0 * (1.0 + 0.006 * std::sin (2 * M_PI * 5.5 * i / sr));
                phase += 2 * M_PI * f / sr;
                float x = 0.3f * (float) (std::sin (phase) + 0.6 * std::sin (2 * phase) + 0.4 * std::sin (3 * phase) + 0.2 * std::sin (4 * phase));
                buf.push_back (x + noise (rng));
            }
            for (int i = 0; i < gap; ++i) buf.push_back (noise (rng) * 0.1f);
        }
        for (size_t i = 0; i < buf.size(); i += 512)
        {
            int n = (int) std::min<size_t> (512, buf.size() - i);
            v.process (buf.data() + i, n, s);
            pos += n;
        }
        printf ("sr=%.0f: ", sr);
        for (auto& o : ons) printf ("%d@%dms ", o.first, o.second);
        printf ("\n");
    }
}
