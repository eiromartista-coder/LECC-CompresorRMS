// Motor DSP (sin dependencias de JUCE): nivelador de vocales por RMS con lookahead.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

struct VocalLeveler
{
    // Controles
    float target = -15.0f, speed = 1.0f, sens = 50.0f;
    bool bypass = false, learn = true;
    // Salidas
    bool captured = false;              // se capturó la referencia
    float inDb = -60.0f, outDb = -60.0f, gainDb = 0.0f;

    int latency() const { return L; }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        L = (int) (0.130 * sr);         // 100 ms de medida + 30 ms de anticipación
        W = (int) (0.100 * sr);
        for (auto& d : delay) d.assign ((size_t) L, 0.0f);
        flags.assign ((size_t) L, 0);
        pos = measureLeft = n = blockN = silent = 0;
        sinceOnset = W * 2;
        lpHi = lpLo = envF = envB = valley = inMS = outMS = 0;
        desired = gainDb = mix = 0; sum = blockSum = 0;
        fast = captured = false;
        inDb = outDb = -60.0f;
    }

    void process (float* const* io, int channels, int numSamples)
    {
        channels = std::min (channels, 2);
        const float aHi = coef (1.0 / (2 * 3.14159265 * 1500.0)), aLo = coef (1.0 / (2 * 3.14159265 * 80.0));
        const float aEnv = coef (0.010), aValley = coef (0.300), aMeter = coef (0.100), aMix = coef (0.010);
        const float aAtt = coef (0.010 / speed), aRel = coef (0.200 / speed);
        const float gate = std::pow (10.0f, (-30.0f - 0.3f * sens) / 10.0f);
        const float rise = std::pow (10.0f, (9.0f - 0.06f * sens) / 10.0f);

        for (int i = 0; i < numSamples; ++i)
        {
            float x = 0, p = 0;
            for (int c = 0; c < channels; ++c) { x += io[c][i]; p += io[c][i] * io[c][i]; }
            x /= (float) channels; p /= (float) channels;

            // Detección: banda vocal 80-1500 Hz (ignora eses, golpes y ruido agudo)
            lpHi += aHi * (x - lpHi);
            lpLo += aLo * (x - lpLo);
            const float band = lpHi - lpLo;
            envF += aEnv * (p - envF);
            envB += aEnv * (band * band - envB);
            const bool voiced = envF > gate && envB > 0.30f * envF;

            valley = envF < valley ? envF : valley + aValley * (envF - valley);
            ++sinceOnset;

            // Onset: sube la energía desde un valle y suena como vocal
            if (voiced && measureLeft == 0 && sinceOnset > (int) (0.15 * sr) && envF > valley * rise)
            {
                measureLeft = W; sum = 0; n = 0; sinceOnset = 0;
                blockSum = 0; blockN = 0;
            }

            if (measureLeft > 0)
            {
                if (voiced) { sum += p; ++n; }
                if (--measureLeft == 0 && n > (int) (0.03 * sr))
                {
                    const float rms = toDb ((float) (sum / n));
                    if (learn) { target = clamp (rms, -30.0f, -6.0f); learn = false; captured = true; }
                    desired = clamp (target - rms, -18.0f, 18.0f);
                    fast = true;        // la nueva ganancia llega antes de la vocal
                    valley = envF;
                }
            }
            else if (voiced && ! learn)
            {
                // Vocales largas: corrección lenta para que "respire"
                blockSum += p;
                if (++blockN >= W)
                {
                    const float wanted = clamp (target - toDb ((float) (blockSum / blockN)), -18.0f, 18.0f);
                    desired += 0.4f * (wanted - desired);
                    blockSum = 0; blockN = 0;
                }
            }

            // En silencios largos vuelve a 0 dB para no subir el ruido
            silent = voiced ? 0 : silent + 1;
            if (silent > (int) (0.5 * sr)) { desired = 0; blockSum = 0; blockN = 0; }

            gainDb += (fast || desired < gainDb ? aAtt : aRel) * (desired - gainDb);
            if (std::abs (desired - gainDb) < 0.1f) fast = false;

            mix += aMix * ((bypass ? 0.0f : 1.0f) - mix);
            const float g = 1.0f + mix * (std::pow (10.0f, gainDb / 20.0f) - 1.0f);

            float pin = 0, pout = 0;
            for (int c = 0; c < channels; ++c)
            {
                const float d = delay[c][(size_t) pos];
                delay[c][(size_t) pos] = io[c][i];
                float y = d * g;
                const float a = std::abs (y);
                if (mix > 0.5f && a > 0.89f)     // protección suave de picos (-1 dBFS)
                    y = std::copysign (0.89f + 0.11f * std::tanh ((a - 0.89f) / 0.11f), y);
                io[c][i] = y;
                pin += d * d; pout += y * y;
            }

            // Medidores: solo se mueven con voz, la aguja no se cae en las pausas
            const bool delayedVoiced = flags[(size_t) pos] != 0;
            flags[(size_t) pos] = voiced ? 1 : 0;
            if (delayedVoiced)
            {
                inMS  += aMeter * (pin / (float) channels - inMS);
                outMS += aMeter * (pout / (float) channels - outMS);
            }
            if (++pos >= L) pos = 0;
        }
        inDb = toDb (inMS); outDb = toDb (outMS);
    }

private:
    float coef (double seconds) const { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); }
    static float toDb (float ms) { return 10.0f * std::log10 (ms + 1.0e-12f); }
    static float clamp (float v, float lo, float hi) { return std::max (lo, std::min (hi, v)); }

    double sr = 44100, sum = 0, blockSum = 0;
    std::vector<float> delay[2];
    std::vector<char> flags;
    int L = 1, W = 1, pos = 0, measureLeft = 0, n = 0, blockN = 0, silent = 0, sinceOnset = 0;
    float lpHi = 0, lpLo = 0, envF = 0, envB = 0, valley = 0, inMS = 0, outMS = 0, desired = 0, mix = 0;
    bool fast = false;
};
