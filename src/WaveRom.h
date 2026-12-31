#pragma once
// 32 DWGS waves, 8 octave tables each. Filled from the ROM images the user supplies;
// until then from a simple additive substitute set so the plug-in always makes sound.
#include <vector>
#include <array>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace dw {

struct WaveRom
{
    static constexpr int romSize = 32768, waveSize = 8192;
    static constexpr std::array<int, 8> len { 2048, 2048, 1024, 1024, 512, 512, 512, 512 };
    static constexpr std::array<int, 8> off { 0, 2048, 4096, 5120, 6144, 6656, 7168, 7680 };

    std::vector<float> data;                 // 32 * 8 * (len+1), flattened with fixed stride
    std::array<bool, 8> loaded {};           // one flag per ROM chip
    static constexpr int stride = 2049;

    WaveRom() : data (32 * 8 * stride, 0.0f) { for (int w = 0; w < 32; ++w) substitute (w); }

    const float* table (int wave, int oct) const { return data.data() + (size_t) ((wave * 8 + oct) * stride); }
    float* table (int wave, int oct)             { return data.data() + (size_t) ((wave * 8 + oct) * stride); }

    static uint32_t fnv (const uint8_t* p, size_t n)
    { uint32_t h = 2166136261u; for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 16777619u; } return h; }

    // Identifies a ROM by content, so file names do not matter. Slot 0..7 or -1.
    static int identify (const uint8_t* p, size_t n)
    {
        static constexpr uint32_t sig[8] = { 0x0a44b228u, 0x15f0e94fu, 0x3e5867b3u, 0xa6f0496du, 0x4335708du, 0x889de7aeu, 0x19456d8au, 0x6415b981u };
        if (n != romSize) return -1;
        auto h = fnv (p, n);
        for (int i = 0; i < 8; ++i) if (sig[i] == h) return i;
        return -1;
    }

    void load (int slot, const uint8_t* p)
    {
        for (int k = 0; k < 4; ++k)
            for (int o = 0; o < 8; ++o)
            {
                auto* d = table (slot * 4 + k, o);
                auto* s = p + k * waveSize + off[(size_t) o];
                const int n = len[(size_t) o];
                for (int i = 0; i < n; ++i) d[i] = ((float) s[i] - 127.0f) / 127.0f;
                d[n] = d[0];
            }
        loaded[(size_t) slot] = true;
    }

    bool standardComplete() const  { return loaded[0] && loaded[1] && loaded[2] && loaded[3]; }
    bool expansionComplete() const { return loaded[4] && loaded[5] && loaded[6] && loaded[7]; }

private:
    void substitute (int w)
    {
        static constexpr int maxH[8] = { 127, 127, 80, 40, 20, 10, 5, 2 };
        const int s = w % 16; const double skew = w >= 16 ? 0.7 : 1.0;
        for (int o = 0; o < 8; ++o)
        {
            auto* d = table (w, o); const int n = len[(size_t) o]; double pk = 1e-9;
            std::vector<double> t ((size_t) n, 0.0);
            for (int h = 1; h <= maxH[o]; ++h)
            {
                double a;
                switch (s)
                {
                    case 0:  a = 1.0 / h; break;
                    case 1:  a = std::exp (-0.12 * h); break;
                    case 2:  a = std::exp (-0.5 * std::abs (h - 3)); break;
                    case 3:  a = h <= 15 ? 1.0 / (h * h) + (h == 7 ? 0.2 : 0) : 0; break;
                    case 4:  a = (h == 1 || h == 4 || h == 13) ? 1.0 / std::sqrt (h) : 0; break;
                    case 5:  a = std::exp (-0.08 * h) * (h % 3 ? 1 : 0.3); break;
                    case 6:  a = (h & (h - 1)) == 0 ? 0.6 : 0; break;
                    case 7:  a = std::exp (-0.02 * (h - 8) * (h - 8)) + 0.4 / h; break;
                    case 8:  a = (h & 1) ? 1.0 / h : 0; break;
                    case 9:  a = std::abs (std::sin (0.25 * M_PI_ * h)) / h; break;
                    case 10: a = std::abs (std::sin (0.125 * M_PI_ * h)) / h; break;
                    case 11: a = 1.0 / std::sqrt (h) * std::exp (-0.03 * h); break;
                    case 12: a = h <= 21 ? 0.4 / h + (h == 5 || h == 11 ? 0.5 : 0) : 0; break;
                    case 13: a = std::exp (-0.2 * h) * (h % 2 ? 1 : 0.5); break;
                    case 14: a = std::exp (-0.05 * std::abs (h - 12)) * 0.4 + (h == 1); break;
                    default: a = h == 1; break;
                }
                a *= std::pow (skew, h * 0.25);
                const double ph = s == 11 ? 0.1 * h * h : 0.0;
                if (a > 1e-5) for (int i = 0; i < n; ++i) t[(size_t) i] += a * std::sin (2 * M_PI_ * h * i / n + ph);
            }
            for (auto x : t) pk = std::max (pk, std::abs (x));
            for (int i = 0; i < n; ++i) d[i] = (float) (t[(size_t) i] / pk * 0.65);     // peak level of the ROM sine
            d[n] = d[0];
        }
    }
    static constexpr double M_PI_ = 3.14159265358979323846;
};

} // namespace dw
