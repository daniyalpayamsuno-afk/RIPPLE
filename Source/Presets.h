#pragma once
#include <array>
namespace ripple
{
struct Preset { const char* name; float spread, rate, decay; };
inline constexpr std::array<const char*, 5> categories {
    "Impact", "Vocals", "Drums & Percussion", "Melody", "Transitions"
};
inline constexpr std::array<Preset, 50> presets {{
    {"IMPACT", 62, 57, 56},
    {"First Ring", 28, 70, 32},
    {"Blue Radius", 72, 62, 49},
    {"Still Centre", 0, 66, 47},
    {"Double Ring", 38, 75, 19},
    {"Dark Basin", 51, 25, 68},
    {"Wide Pool", 88, 45, 61},
    {"Glass Drops", 75, 84, 29},
    {"Slow Current", 57, 13, 70},
    {"Last Ripple", 95, 28, 91},

    {"Vocal Trace", 55, 43, 42},
    {"Adlib Orbit", 86, 49, 63},
    {"Close Echo", 17, 68, 31},
    {"Tail Call", 68, 31, 44},
    {"Quiet Answer", 32, 49, 36},
    {"Wide Whisper", 93, 67, 48},
    {"Vowel Mist", 75, 40, 81},
    {"Spoken Edge", 36, 83, 24},
    {"Soft Double", 21, 91, 43},
    {"After the Line", 71, 23, 65},

    {"Snare Rings", 64, 72, 46},
    {"Hat Scatter", 84, 94, 28},
    {"Short Claps", 78, 88, 19},
    {"Kick Wake", 13, 72, 23},
    {"Percussion Pool", 89, 61, 62},
    {"Broken Beat", 49, 52, 47},
    {"Glass Rim", 73, 82, 56},
    {"Ghost Roll", 42, 93, 67},
    {"Side Shaker", 97, 78, 38},
    {"Heavy Drop", 33, 35, 58},

    {"Pluck Lake", 71, 59, 71},
    {"Near Keys", 31, 63, 42},
    {"Guitar Circles", 87, 51, 72},
    {"Cold Mallets", 67, 71, 51},
    {"Crystal Arp", 78, 85, 50},
    {"Drifting Chords", 77, 19, 88},
    {"Distant Bells", 96, 28, 85},
    {"Slow Piano", 59, 24, 73},
    {"Marimba Wake", 66, 79, 38},
    {"Soft Glass", 54, 47, 69},

    {"Into the Drop", 82, 30, 74},
    {"End of Verse", 69, 37, 60},
    {"Wide Exit", 100, 17, 93},
    {"Long Wake", 87, 0, 98},
    {"Flicker Cut", 71, 100, 19},
    {"Scatter Cut", 100, 87, 36},
    {"Hollow Return", 40, 16, 83},
    {"Outward Spiral", 98, 52, 100},
    {"Far Edge", 92, 11, 92},
    {"Floodline", 100, 26, 100},
}};
static_assert(presets.size() == categories.size() * 10);
}
