#pragma once
#include "Engine.h"
#include <filesystem>
#include <string>

namespace pae {
enum class GenerationResult { fresh, used, exhausted, unavailable };

// A key encodes time, sounding pitch and rests exactly. Hidden pitches on rests,
// accents and slides do not turn an old melodic phrase into a new one.
inline std::string phraseKey(const Pattern& pattern, int length) {
    constexpr char hex[] = "0123456789abcdef";
    std::string key;
    for (int i = 0; i < length; ++i) {
        const int pitch = pattern[i].gate ? pattern[i].note : 128;
        key += hex[pitch >> 4];
        key += hex[pitch & 15];
    }
    return key;
}

class PhraseHistory {
public:
    explicit PhraseHistory(std::filesystem::path root) : directory(std::move(root)) {}

    GenerationResult reserve(const std::string& key) const {
        // Directory creation is an atomic claim shared by plugin and standalone
        // processes. Sharding limits entries per folder; identity is the full key.
        uint32_t hash = 2166136261u;
        for (auto c : key) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
        std::error_code error;
        auto bucket = directory / std::to_string(hash & 255);
        std::filesystem::create_directories(bucket, error);
        if (error) return GenerationResult::unavailable;
        if (std::filesystem::create_directory(bucket / key, error)) return GenerationResult::fresh;
        return error ? GenerationResult::unavailable : GenerationResult::used;
    }
private:
    std::filesystem::path directory;
};

template<class Random>
GenerationResult generatePhrase(Pattern& output, const Params& settings, Random random, const PhraseHistory& history) {
    const int mask = settings.scaleEnabled ? resolvedScaleMask(settings.scaleMask, settings.genScale) : 4095;
    const auto notes = scaleCandidates(settings.genRoot, settings.genRange, mask);
    const int length = clamp(settings.length, 1, 64);
    const std::string current = phraseKey(output, length);
    const bool mayRest = settings.genDensity < 1.f;
    const int pitches = settings.genDensity > 0.f ? static_cast<int>(notes.size()) : 0;
    const int radix = pitches + int(mayRest);
    std::array<int, 64> digits{};
    Pattern candidate = output;
    auto tryPhrase = [&](bool allowCurrent) {
        for (int i = 0; i < length; ++i) {
            auto& step = candidate[i];
            step.gate = digits[i] < pitches ? 1 : 0;
            step.scaleGenerated = settings.scaleEnabled != 0;
            step.note = step.gate ? notes[digits[i]] : notes.front();
            step.accent = random(10000) < settings.genAccent * 10000;
            step.slide = random(10000) < settings.genSlide * 10000;
        }
        auto key = phraseKey(candidate, length);
        if (!allowCurrent && key == current) return GenerationResult::used;
        auto result = history.reserve(key);
        if (result == GenerationResult::fresh) output = candidate;
        return result;
    };
    for (int attempt = 0; attempt < 32; ++attempt) {
        for (int i = 0; i < length; ++i) {
            const bool sound = random(10000) < settings.genDensity * 10000;
            digits[i] = sound ? random(static_cast<int>(notes.size())) : pitches;
        }
        auto result = tryPhrase(radix == 1);
        if (result != GenerationResult::used) return result;
    }
    // Walk the finite space from a random start if random retries collide.
    const auto start = digits;
    do {
        for (int i = 0; i < length; ++i) {
            if (++digits[i] < radix) break;
            digits[i] = 0;
        }
        auto result = tryPhrase(false);
        if (result != GenerationResult::used) return result;
    } while (digits != start);
    // The current pattern may originate from a preset and never have been generated.
    // Leave it unchanged when it is the only remaining option.
    return GenerationResult::exhausted;
}
}
