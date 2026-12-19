#pragma once

namespace pianoNoteEdits {
// Source offsets are local to the original note. Tracktion stores expression events
// relative to the note-on and its three initial MPE values on the note itself.
inline juce::ValueTree slice(const te::MidiNote& original, double first, double last) {
    auto state = te::MidiNote::createNote(original, original.getStartBeat() + BD(first), BD(last - first));
    struct Lane { juce::Identifier event, initial; };
    for (const Lane lane : {Lane{te::IDs::PITCHBEND, te::IDs::bend}, Lane{te::IDs::PRESSURE, te::IDs::pres},
                            Lane{te::IDs::TIMBRE, te::IDs::timb}}) {
        double latest = -std::numeric_limits<double>::infinity();
        for (auto event : original.state) {
            if (!event.hasType(lane.event)) continue;
            const double beat = event[te::IDs::b];
            if (beat >= latest && beat < first) { latest = beat; state.setProperty(lane.initial, event[te::IDs::v], nullptr); }
        }
    }
    for (int i = state.getNumChildren(); --i >= 0;) {
        auto event = state.getChild(i);
        if (!te::MidiExpression::isExpression(event.getType())) continue;
        const double beat = event[te::IDs::b];
        if (beat < first || beat >= last) state.removeChild(i, nullptr);
        else event.setProperty(te::IDs::b, beat - first, nullptr);
    }
    return state;
}

inline void appendExpression(juce::ValueTree target, const te::MidiNote& source, double offset, juce::UndoManager& undo) {
    // A formerly separate note has its own initial pressure, timbre and pitch.
    auto reset = [&](juce::Identifier event, juce::Identifier initial, double fallback) {
        juce::ValueTree point(event);
        point.setProperty(te::IDs::b, offset, nullptr);
        point.setProperty(te::IDs::v, source.state.getProperty(initial, fallback), nullptr);
        target.addChild(point, -1, &undo);
    };
    reset(te::IDs::PITCHBEND, te::IDs::bend, te::MidiList::defaultInitialPitchBendValue);
    reset(te::IDs::PRESSURE, te::IDs::pres, te::MidiList::defaultInitialPressureValue);
    reset(te::IDs::TIMBRE, te::IDs::timb, te::MidiList::defaultInitialTimbreValue);
    for (auto child : source.state) {
        if (!te::MidiExpression::isExpression(child.getType())) continue;
        auto shifted = child.createCopy();
        shifted.setProperty(te::IDs::b, offset + double(child[te::IDs::b]), nullptr);
        target.addChild(shifted, -1, &undo);
    }
}
}
