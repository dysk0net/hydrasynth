// randomtest <firmware.dat> <bank.hydra> <bank2.hydra> [trials]
// Loads some patches of both banks, then repeatedly does what the RANDOM button
// does (a random stored patch plus randomVariation) and measures a held note.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <thread>

#include "emulator.h"
#include "patch_bank.h"
#include "randomizer.h"

using namespace hydra;

int main(int argc, char** argv) {
    if (argc < 4)
        return 2;
    const int trials = argc > 4 ? std::atoi(argv[4]) : 30;
    Emulator emulator;
    Emulator::Config config;
    config.firmwarePath = argv[1];
    config.systemSettings = {{{5, 1}, static_cast<std::int16_t>(std::getenv("PRX") ? std::atoi(std::getenv("PRX")) : 2)}, {{5, 7}, 1}};  // Param RX, program change on
    emulator.start(config);
    while (emulator.state() == Emulator::State::Booting)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (emulator.state() != Emulator::State::Running) {
        std::printf("%s\n", emulator.status().c_str());
        return 1;
    }
    float l[256], r[256];
    // Takes `seconds` of audio as fast as it is made; returns the RMS.
    const auto pull = [&](double seconds) {
        double sum = 0;
        const long blocks = static_cast<long>(seconds * Emulator::kSampleRate / 256);
        for (long b = 0; b < blocks; ++b) {
            while (emulator.bufferedFrames() < 256)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            emulator.readAudio(l, r, 256);
            for (int i = 0; i < 256; ++i)
                sum += 0.5 * (double(l[i]) * l[i] + double(r[i]) * r[i]);
        }
        return std::sqrt(sum / (256.0 * static_cast<double>(std::max(1L, blocks))));
    };
    std::vector<Patch> mix;
    for (int bank = 2; bank <= 3; ++bank) {
        const std::vector<Patch> patches = loadPatches(argv[bank]);
        const std::size_t step = std::max<std::size_t>(1, patches.size() / 12);
        for (std::size_t i = 0; i < patches.size() && mix.size() < 12u * static_cast<std::size_t>(bank - 1); i += step) {
            mix.push_back(patches[i]);
            mix.back().slot = static_cast<int>(mix.size()) - 1;
        }
    }
    emulator.uploadPatches(mix, 0);
    while (emulator.uploading())
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    pull(1.0);

    const auto note = [&](bool random, std::mt19937& rng, int slot) {
        emulator.selectPatch(0, slot);
        pull(0.6);
        if (random) {
            emulator.queueMidi(randomVariation(rng));
            pull(0.3);
        }
        const std::uint8_t on[] = {0x90, 60, 100}, off[] = {0x80, 60, 0}, allOff[] = {0xB0, 123, 0};
        emulator.sendMidi(on, 3);
        const double level = pull(1.5);
        emulator.sendMidi(off, 3);
        emulator.sendMidi(allOff, 3);
        pull(0.5);
        return 20 * std::log10(level + 1e-12);
    };
    std::mt19937 rng(12345);

    // Do the CCs reach the sound at all? All sources off must be quiet.
    for (int slot : {3, 5}) {
        const double before = note(false, rng, slot);
        emulator.queueMidi({0xB0, 44, 0, 0xB0, 46, 0, 0xB0, 48, 0, 0xB0, 3, 0, 0xB0, 9, 0, 0xB0, 92, 0, 0xB0, 91, 0});
        pull(2.0);
        const std::uint8_t on[] = {0x90, 60, 100}, off[] = {0x80, 60, 0};
        emulator.sendMidi(on, 3);
        const double muted = 20 * std::log10(pull(1.5) + 1e-12);
        emulator.sendMidi(off, 3);
        pull(1.0);
        std::printf("CC check '%s': stored %.1f dB, sources off by CC %.1f dB\n", mix[static_cast<std::size_t>(slot)].name.c_str(), before, muted);
        std::fflush(stdout);
    }

    int quiet = 0;
    for (int t = 0; t < trials; ++t) {
        const int slot = std::uniform_int_distribution<int>(0, static_cast<int>(mix.size()) - 1)(rng);
        const double level = note(true, rng, slot);
        if (level < -50) {
            ++quiet;
            std::printf("QUIET: trial %d, '%s' %.1f dB (unchanged: %.1f dB)\n", t, mix[static_cast<std::size_t>(slot)].name.c_str(), level,
                        note(false, rng, slot));
        } else {
            std::printf("trial %d, '%s' %.1f dB\n", t, mix[static_cast<std::size_t>(slot)].name.c_str(), level);
        }
        std::fflush(stdout);
    }
    std::printf("%d of %d quieter than -50 dB\n", quiet, trials);
    emulator.stop();
    return 0;
}
