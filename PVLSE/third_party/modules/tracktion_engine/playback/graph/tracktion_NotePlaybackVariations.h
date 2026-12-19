#pragma once

namespace tracktion { inline namespace engine
{

// PVLSE per-note expression. Build the index while preparing the graph. The audio
// callback reads immutable rules and a pass seed. Both edges share one decision,
// including when the transport chases a sustained note after a seek.
class NotePlaybackVariations
{
public:
    static bool isUsed (const MidiList& notes)
    {
        for (auto* note : notes.getNotes())
            if (readRule (*note).enabled())
                return true;
        return false;
    }

    void prepare (const MidiClip& clip, const MidiList& notes,
                  juce::MidiMessageSequence& sequence, MidiList::TimeBase timeBase)
    {
        const auto count = sequence.getNumEvents();
        rules.assign (static_cast<size_t> (count), {});
        std::vector<bool> assigned (static_cast<size_t> (count));
        auto* groove = clip.edit.engine.getGrooveTemplateManager().getTemplateByName (clip.getGrooveTemplate());
        if (groove && groove->isEmpty()) groove = nullptr;

        // Multiple notes can share an onset and pitch. Consume each matching
        // exported note once, in the same order used by MidiList's exporter.
        for (auto* note : notes.getNotes())
        {
            if (note->isMute() || note->getLengthBeats().inBeats() <= .00001)
                continue;
            const auto time = timeBase == MidiList::TimeBase::seconds
                ? note->getPlaybackTime (MidiNote::startEdge, clip, groove).inSeconds()
                : note->getPlaybackBeats (MidiNote::startEdge, clip, groove).inBeats();
            const auto start = clip.getMPEMode() ? time : std::max (0.0, time);
            const auto first = std::lower_bound (sequence.begin(), sequence.end(), start,
                [] (const auto* event, double value) { return event->message.getTimeStamp() < value; });
            for (auto it = first; it != sequence.end() && (*it)->message.getTimeStamp() == start; ++it)
            {
                const auto index = static_cast<size_t> (it - sequence.begin());
                const auto& m = (*it)->message;
                if (assigned[index] || !m.isNoteOn() || m.getNoteNumber() != note->getNoteNumber()
                    || int (m.getVelocity()) != std::max (int (clip.getMPEMode()), note->getVelocity()))
                    continue;
                assigned[index] = true;
                auto rule = readRule (*note);
                if (rule.enabled())
                {
                    rule.key = static_cast<uint32_t> (index + 1);
                    rules[index] = rule;
                    if (auto* off = (*it)->noteOffObject)
                    {
                        const auto t = off->message.getTimeStamp();
                        auto match = std::lower_bound (it, sequence.end(), t,
                            [] (const auto* event, double v) { return event->message.getTimeStamp() < v; });
                        for (; match != sequence.end() && (*match)->message.getTimeStamp() == t; ++match)
                            if (*match == off) { rules[static_cast<size_t> (match - sequence.begin())] = rule; break; }
                    }
                }
                break;
            }
        }
    }

    bool active() const noexcept { return !rules.empty(); }

    // Only the graph constructor obtains entropy. Advancing a transport pass is O(1).
    void startPass (uint32_t seed) noexcept { pass.store (seed, std::memory_order_relaxed); }
    uint32_t getPass() const noexcept { return pass.load (std::memory_order_relaxed); }
    void nextPass() noexcept { startPass (getPass() * 1664525u + 1013904223u); }

    bool apply (int index, juce::MidiMessage& message) const noexcept
    {
        if (static_cast<size_t> (index) >= rules.size()) return true;
        const auto rule = rules[static_cast<size_t> (index)];
        if (!rule.key) return true;
        const auto random = mix (getPass() + 0x9e3779b9u * rule.key);
        if (rule.chance < 100 && random % 100u >= rule.chance) return false;
        if (rule.deviation && message.isNoteOn())
        {
            const int base = message.getVelocity();
            const int bound = juce::jlimit (1, 127, base + int (rule.deviation));
            const int width = std::abs (bound - base) + 1;
            const int value = std::min (base, bound) + int (mix (random ^ 0x85ebca6bu) % uint32_t (width));
            message.setVelocity (float (value) / 127.0f);
        }
        return true;
    }

private:
    struct Rule
    {
        uint32_t key = 0;
        uint8_t chance = 100;
        int8_t deviation = 0;
        bool enabled() const noexcept { return chance != 100 || deviation != 0; }
    };

    static Rule readRule (const MidiNote& note)
    {
        static const juce::Identifier chance ("pvlseNoteChance"), deviation ("pvlseVelocityDeviation");
        return { 0, static_cast<uint8_t> (juce::jlimit (0, 100, int (note.state.getProperty (chance, 100)))),
                    static_cast<int8_t> (juce::jlimit (-127, 127, int (note.state.getProperty (deviation, 0)))) };
    }

    static uint32_t mix (uint32_t x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        return x ^ (x >> 16);
    }

    std::vector<Rule> rules;
    std::atomic<uint32_t> pass { 0 };
};

}} // namespace tracktion::engine
