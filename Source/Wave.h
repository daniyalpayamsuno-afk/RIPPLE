#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace ripple
{
class Wave
{
public:
    void prepare(double rate)
    {
        sampleRate = static_cast<float>(std::max(1000.0, rate));
        ring.assign(static_cast<std::size_t>(std::ceil(sampleRate * 1.5f)) + 4, 0.0f);
        write = 0;
        fast = slow = send = 0.0f;
        attack = 1.0f - pole(0.0015f);
        average = 1.0f - pole(0.024f);
        fall = pole(0.045f);
    }

    static float interval(float rate) noexcept { return 0.360f * std::pow(1.0f / 12.0f, rate); }

    void process(float* const* audio, int channels, int i, float spread, float intervalSeconds,
                 float decay, float engaged) noexcept
    {
        const auto left = audio[0][i];
        const auto right = channels == 2 ? audio[1][i] : left;
        const auto peak = std::max(std::abs(left), std::abs(right));
        fast += attack * (peak - fast);
        slow += average * (peak - slow);
        send = std::max(send * fall, std::clamp((fast - slow) * 3.2f, 0.0f, 1.0f));
        const auto centre = 0.5f * (left + right);
        const auto seed = std::abs(centre) < peak * 0.25f
            ? 0.25f * (std::abs(left) >= std::abs(right) ? left : right) : centre;
        ring[static_cast<std::size_t>(write)] = seed * send;

        const auto spacing = intervalSeconds * sampleRate;
        const auto reduction = 0.12f + decay * 0.72f;
        float gain = 0.28f, mid = 0, side = 0;
        for (int tap = 1; tap <= 4; ++tap)
        {
            const auto radius = static_cast<float>(tap) * 0.25f;
            const auto echo = read(static_cast<float>(tap) * spacing) * gain;
            mid += echo;
            side += echo * radius * (tap % 2 == 0 ? 1.0f : -1.0f);
            gain *= reduction;
        }

        if (++write == static_cast<int>(ring.size()))
            write = 0;
        const auto divergence = channels == 2 ? spread * side : 0.0f;
        audio[0][i] += engaged * (mid + divergence);
        if (channels == 2)
            audio[1][i] += engaged * (mid - divergence);
    }

private:
    float pole(float seconds) const noexcept { return std::exp(-1.0f / (sampleRate * seconds)); }

    float read(float offset) const noexcept
    {
        const auto length = static_cast<int>(ring.size());
        const int whole = static_cast<int>(offset);
        const auto fraction = offset - static_cast<float>(whole);
        const auto newer = (write + length - whole) % length;
        const auto older = (newer + length - 1) % length;
        const auto a = ring[static_cast<std::size_t>(newer)];
        return a + fraction * (ring[static_cast<std::size_t>(older)] - a);
    }

    std::vector<float> ring;
    float sampleRate = 48000.0f;
    float fast = 0, slow = 0, send = 0;
    float attack = 0, average = 0, fall = 0;
    int write = 0;
};
}
