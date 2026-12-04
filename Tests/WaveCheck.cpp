#include "../Source/Wave.h"
#include <iostream>

bool check(int rate)
{
    ripple::Wave stereo, mono, bypass;
    stereo.prepare(rate);
    mono.prepare(rate);
    bypass.prepare(rate);
    const auto spacing = ripple::Wave::interval(1.0f);
    const auto first = static_cast<int>(std::round(spacing * static_cast<float>(rate)));
    float a = 0, b = 0, c = 0, d = 0;
    float* pair[] { &a, &b };
    float* single[] { &c };
    float* direct[] { &d };
    float sidePeak = 0, latePeak = 0;
    for (int i = 0; i < rate * 2; ++i)
    {
        const float input = i < 32 ? 0.8f : 0.0f;
        a = b = c = d = input;
        stereo.process(pair, 2, 0, 1, spacing, 0.7f, 1);
        mono.process(single, 1, 0, 0, spacing, 0.7f, 1);
        bypass.process(direct, 1, 0, 1, spacing, 0.7f, 0);
        if (!std::isfinite(a) || !std::isfinite(b) || std::abs((a + b) * 0.5f - c) > 0.00001f
            || d != input || (i < first - 1 && (a != input || b != input)))
            return false;
        sidePeak = std::max(sidePeak, std::abs(a - b));
        if (i > first * 4 + 34)
            latePeak = std::max(latePeak, std::abs(c));
    }
    return sidePeak > 0.00001f && latePeak < 0.00001f;
}

int main()
{
    for (const int rate : { 44100, 48000, 96000, 192000 })
        if (!check(rate))
        {
            std::cerr << "Wave check failed at " << rate << " Hz\n";
            return 1;
        }
    return 0;
}
