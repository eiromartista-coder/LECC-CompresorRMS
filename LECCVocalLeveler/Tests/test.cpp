#include "../Source/VocalLeveler.h"
#include <cstdio>
int main()
{
    const double sr = 48000; const float levels[] = { -15, -22, -10, -18, -13, -24 };
    std::vector<float> s ((size_t) (0.3 * sr), 0.0f); std::vector<size_t> starts;
    for (float db : levels)
    {
        starts.push_back (s.size());
        const double amp = std::pow (10.0, db / 20.0) / std::sqrt ((1 + .25 + .11) / 2);
        for (int i = 0; i < (int) (0.4 * sr); ++i)
        {
            const double w = 2 * 3.14159265 * 200 * i / sr, fade = std::min (1.0, i / (0.01 * sr));
            s.push_back ((float) (amp * fade * (std::sin (w) + .5 * std::sin (2 * w) + .33 * std::sin (3 * w))));
        }
        s.insert (s.end(), (size_t) (0.2 * sr), 0.0f);
    }
    s.insert (s.end(), (size_t) (0.3 * sr), 0.0f);
    VocalLeveler v; v.prepare (sr);
    for (size_t p = 0; p < s.size(); p += 512)
    { float* io[] = { s.data() + p }; v.process (io, 1, (int) std::min<size_t> (512, s.size() - p)); }
    for (size_t k = 0; k < starts.size(); ++k)
    {
        auto rms = [&] (double from, double len) { double e = 0; size_t a = starts[k] + v.latency() + (size_t) (from * sr), c = (size_t) (len * sr);
            for (size_t i = a; i < a + c; ++i) e += s[i] * s[i]; return 10 * std::log10 (e / c); };
        printf ("entrada %.0f dB -> salida inicio %.2f | resto %.2f\n", levels[k], rms (0, .1), rms (.1, .3));
    }
}
