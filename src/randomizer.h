#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace hydra {

// A cautious sound randomizer, applied over a stored patch as MIDI CCs (channel
// 1). Only tone-shaping controls move, each within a range that keeps a held
// note audible: tuning, master volume, panning, macros and filter types are left
// alone, the main oscillator stays up, and the amp envelope (ENV 2) keeps a
// quick attack and a high sustain. Nothing is saved.
inline std::vector<std::uint8_t> randomVariation(std::mt19937& rng) {
    struct Range {
        std::uint8_t cc, low, high;
    };
    static constexpr Range kRanges[] = {
        // oscillators and mixer
        {24, 0, 127}, {26, 0, 127}, {44, 100, 120}, {46, 0, 100}, {48, 0, 90}, {95, 0, 45}, {3, 0, 25}, {9, 0, 30},
        // mutators: ratio, depth, dry/wet
        {29, 0, 127}, {30, 0, 90}, {31, 0, 100}, {33, 0, 127}, {34, 0, 90}, {35, 0, 100},
        {36, 0, 127}, {37, 0, 90}, {39, 0, 100}, {40, 0, 127}, {41, 0, 90}, {42, 0, 100},
        // filter 1: cutoff, resonance, drive, envelope and LFO amounts
        {74, 68, 115}, {71, 0, 75}, {50, 0, 60}, {54, 64, 100}, {52, 54, 74},
        // amp envelope
        {85, 0, 30}, {86, 50, 127}, {87, 90, 127}, {88, 15, 75},
        // filter envelope
        {81, 0, 70}, {82, 25, 110}, {83, 20, 127}, {84, 20, 90},
        // LFO rates
        {72, 20, 100}, {73, 20, 100},
        // delay and reverb
        {92, 0, 50}, {14, 10, 75}, {15, 20, 100}, {91, 0, 60}, {65, 20, 100},
    };
    std::vector<std::uint8_t> bytes;
    for (const Range& r : kRanges) {
        const int value = std::uniform_int_distribution<int>(r.low, r.high)(rng);
        bytes.insert(bytes.end(), {0xB0, r.cc, static_cast<std::uint8_t>(value)});
    }
    return bytes;
}

}  // namespace hydra
