namespace clipmidi {
static bool write(te::MidiClip& clip, const File& destination)
{
    constexpr int ticksPerBeat = 960;
    const double endBeat = clip.getLengthInBeats().inBeats();
    // Tracktion returns timestamps relative to the clip, including its offset,
    // audible loop repetitions and note-offs trimmed to its end.
    auto events = clip.getSequenceLooped().exportToPlaybackMidiSequence(
        clip, te::MidiList::TimeBase::beats, clip.getMPEMode());
    MidiMessageSequence track;
    for (int i=0; i<events.getNumEvents(); ++i) {
        auto message=events.getEventPointer(i)->message;
        const double beat=message.getTimeStamp();
        if (beat>endBeat || (message.isNoteOn() && beat>=endBeat) || message.isEndOfTrackMetaEvent())
            continue;
        message.setTimeStamp(std::round(jmax(0.,beat)*ticksPerBeat));
        track.addEvent(message);
    }
    track.addEvent(MidiMessage::endOfTrack(), std::round(endBeat*ticksPerBeat));
    MidiFile file;
    file.setTicksPerQuarterNote(ticksPerBeat);
    file.addTrack(track);
    TemporaryFile temporary(destination);
    {
        auto output=temporary.getFile().createOutputStream();
        if (!output || !file.writeTo(*output,0)) return false;
        output->flush();
        if (output->getStatus().failed()) return false;
    }
    return temporary.overwriteTargetFileWithTemporary();
}
}

void Main::exportSelectedMidi()
{
    te::MidiClip::Ptr clip=midiClip();
    if (!clip || selected.size()!=1) { setStatus("Selecciona un clip MIDI para exportar"); return; }
    auto initial=project.getSiblingFile(File::createLegalFileName(clip->getName())+".mid");
    FileChooser chooser("Exportar clip MIDI",initial,"*.mid;*.midi");
    if (!chooser.browseForFileToSave(true)) return;
    auto destination=chooser.getResult();
    if (!destination.hasFileExtension("mid;midi")) destination=destination.withFileExtension(".mid");
    setStatus(clipmidi::write(*clip,destination) ? "MIDI exportado / "+destination.getFileName() : "Error al escribir el archivo MIDI");
}
