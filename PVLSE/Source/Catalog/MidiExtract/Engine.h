#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace extract {
constexpr int rate = 22050;
enum class Mode { melody = 1, chords, drums };
struct Note {
    double start{}, end{};
    int key{}, velocity{};
};
using Notes = std::vector<Note>;
using Progress = std::function<bool(float)>; // false cancels between analysis frames
Notes transcribe(const std::vector<float>&, Mode, float sensitivity, const Progress& = {});
void quantise(Notes&, double bpm, int divisions, double duration);
std::vector<std::uint8_t> midi(const Notes&, double bpm, bool drums, double duration);
}
