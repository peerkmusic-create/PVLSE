#pragma once

bool Main::performCatalogCommand(int index) {
    using namespace pvlseVoice::catalog;
    if(index<0||std::size_t(index)>=std::size(entries)||!edit)return false;
    const auto& entry=entries[index];
    const unsigned r=entry.required;
    auto unavailable=[&](const char* es,const char* en){
        setStatus(String::fromUTF8(voiceEnglish()?en:es));return false;
    };
    if((r&needsTrack)&&(!track()||masterSelected))return unavailable("Selecciona una pista","Select a track");
    if((r&needsClip)&&selected.isEmpty())return unavailable("Selecciona un clip","Select a clip");
    if((r&needsWave)&&!audioClip())return unavailable("Selecciona un clip de audio","Select an audio clip");
    if((r&(needsMidi|needsNote))&&!midiClip())return unavailable("Selecciona un clip MIDI","Select a MIDI clip");
    if((r&needsNote)&&piano.selection.isEmpty())return unavailable("Selecciona notas en el piano roll","Select notes in the piano roll");
    if((r&needsPlugin)&&!isPositiveAndBelow(chain.getSelectedItemIndex(),currentPlugins().size()))return unavailable("Selecciona un dispositivo","Select a device");
    if((r&needsAuto)&&(!automation||!autoParam))return unavailable("Selecciona un parámetro de automatización","Select an automation parameter");
    if((r&needsTake)&&(masterSelected||!track()||activeTakeKey.isEmpty()))return unavailable("Selecciona una toma","Select a take");
    if(r&needsArrange)focus=arrangement;
    if(r&needsNotes)focus=notes;
    const int ctrl=ModifierKeys::ctrlModifier,shift=ModifierKeys::shiftModifier,alt=ModifierKeys::altModifier;
    auto shortcut=[&](int key,int modifiers=0){
        auto* target=focus==notes?static_cast<Component*>(&piano):static_cast<Component*>(&timeline);
        return keyPressed(KeyPress(key,ModifierKeys(modifiers),0),target);
    };
    auto dispatch=[&]() -> bool {
        switch(entry.id) {
            case Id::voiceGuide: { showVoiceGuide(); break; }
            case Id::projectMenu: { fileMenu(); break; }
            case Id::newProject: { if(!confirmDiscard())return false;newProject(); break; }
            case Id::openProject: { open(); break; }
            case Id::saveProject: { return save(); }
            case Id::saveAs: { return save(true); }
            case Id::importMedia: { chooseImport(); break; }
            case Id::exportAudio: { exportAudio(); break; }
            case Id::exportMidi: { exportSelectedMidi(); break; }
            case Id::mediaHealth: { showMediaHealth(); break; }
            case Id::settings: { audioSettings(); break; }
            case Id::redo: { if(!edit->getUndoManager().canRedo())return false;history(true); break; }
            case Id::historyPanel: { toggleUndoHistory(); break; }
            case Id::resume: { if(!edit->getTransport().isPlaying())togglePlay(true); break; }
            case Id::playSelection: { return shortcut(KeyPress::spaceKey,ctrl); }
            case Id::beginning: { return shortcut(KeyPress::homeKey); }
            case Id::loopOn: { edit->getTransport().looping=true; break; }
            case Id::loopOff: { edit->getTransport().looping=false; break; }
            case Id::loopSelection: { setLoop(); break; }
            case Id::halfLoop: { loopCommand(5); break; }
            case Id::doubleLoop: { loopCommand(6); break; }
            case Id::previousLoop: { loopCommand(3); break; }
            case Id::nextLoop: { loopCommand(4); break; }
            case Id::selectLoop: { loopCommand(9); break; }
            case Id::metronomeOn: { edit->clickTrackEnabled=true; break; }
            case Id::metronomeOff: { edit->clickTrackEnabled=false; break; }
            case Id::followOn: { follow=true;followPaused=false; break; }
            case Id::followOff: { follow=false;followPaused=false; break; }
            case Id::addLocator: { addLocator("Locator",edit->getTransport().isPlaying()?beats(edit->getTransport().getPosition()):marker); break; }
            case Id::prevLocator: { stepLocator(-1); break; }
            case Id::nextLocator: { stepLocator(1); break; }
            case Id::locators: { locatorMenu(); break; }
            case Id::recordingSettings: { recordSettings(); break; }
            case Id::loopStart: { return shortcut(KeyPress::F10Key,ctrl); }
            case Id::loopEnd: { return shortcut(KeyPress::F11Key,ctrl); }
            case Id::audioTrack: { addTrack(false); break; }
            case Id::midiTrack: { addTrack(true); break; }
            case Id::returnTrack: { createReturn(); break; }
            case Id::bus: { createBus(false); break; }
            case Id::group: { createBus(true); break; }
            case Id::ungroup: { ungroup(); break; }
            case Id::duplicateTrack: { duplicateTracks(); break; }
            case Id::deleteTrack: { deleteTracks(); break; }
            case Id::trackRename: { focus=tracks;rename(); break; }
            case Id::upTrack: { selectHeader(jmax(0,trackIndex-1),{}); break; }
            case Id::downTrack: { selectHeader(jmin(tracksList().size()-1,trackIndex+1),{}); break; }
            case Id::master: { selectMaster(); break; }
            case Id::moveTrackUp: { if(trackIndex<=0)return false;moveSelectedTracks(trackIndex-2); break; }
            case Id::moveTrackDown: { if(trackIndex+1>=tracksList().size())return false;moveSelectedTracks(trackIndex+1); break; }
            case Id::armTrack: { if(!bool(track()->state["pvlseArmed"]))arm(); break; }
            case Id::disarmTrack: { if(bool(track()->state["pvlseArmed"]))arm(); break; }
            case Id::freeze: { return freezeTrack(*track()); }
            case Id::unfreeze: { return unfreezeTrack(*track()); }
            case Id::flatten: { if(!isFrozen(track()))return false;return flattenTrack(*track()); break; }
            case Id::bounce: { return bounceTrackInPlace(*track()); }
            case Id::bounceNew: { return bounceTrack(*track()); }
            case Id::input: { chooseInput(); break; }
            case Id::output: { channelOutputMenu(); break; }
            case Id::sends: { sendMenu(); break; }
            case Id::trackMenu: { trackMenu(trackIndex); break; }
            case Id::increaseHeight: { setTrackBaseHeight(trackIndex,trackBaseHeight(trackIndex)+16);resized(); break; }
            case Id::decreaseHeight: { setTrackBaseHeight(trackIndex,trackBaseHeight(trackIndex)-16);resized(); break; }
            case Id::muteTrack: { transaction();for(auto* t:selectedTrackObjects())t->setMute(true); break; }
            case Id::unmuteTrack: { transaction();for(auto* t:selectedTrackObjects())t->setMute(false); break; }
            case Id::soloTrack: { transaction();for(auto* t:selectedTrackObjects())t->setSolo(true); break; }
            case Id::unsoloTrack: { transaction();for(auto* t:selectedTrackObjects())t->setSolo(false); break; }
            case Id::copy: { return shortcut('C',ctrl); }
            case Id::cut: { return shortcut('X',ctrl); }
            case Id::paste: { return shortcut('V',ctrl); }
            case Id::duplicate: { return shortcut('D',ctrl); }
            case Id::erase: { return shortcut(KeyPress::deleteKey); }
            case Id::selectAll: { return shortcut('A',ctrl); }
            case Id::clearSelection: { return shortcut(KeyPress::escapeKey); }
            case Id::createClip: { createMidi(selectionIsRange?jmin(selA,selB):marker,selectionIsRange&&selA!=selB?jmax(selA,selB):marker+4); break; }
            case Id::duplicateClip: { duplicate(); break; }
            case Id::splitClip: { split(); break; }
            case Id::consolidate: { consolidate(); break; }
            case Id::clipRename: { rename(); break; }
            case Id::clipMenu: { clipMenu(); break; }
            case Id::clipMute: { if(!clipsEditable())return false;transaction();for(auto& c:selected)c->setMuted(true); break; }
            case Id::clipUnmute: { if(!clipsEditable())return false;transaction();for(auto& c:selected)c->setMuted(false); break; }
            case Id::clipLeft: { return shortcut(KeyPress::leftKey); }
            case Id::clipRight: { return shortcut(KeyPress::rightKey); }
            case Id::reverse: { if(!clipsEditable())return false;transaction();for(auto& c:selected)if(auto* a=dynamic_cast<te::WaveAudioClip*>(c.get()))a->setIsReversed(!a->getIsReversed()); break; }
            case Id::warp: { openWarp(); break; }
            case Id::fade: { return arrangementKeys::fadeKey(*this,false); }
            case Id::clearFade: { return arrangementKeys::fadeKey(*this,true); }
            case Id::crossfade: { return crossfadeSelection(); }
            case Id::audioTools: { audioToolsMenu(); break; }
            case Id::insertTime: { return shortcut('I',ctrl); }
            case Id::duplicateTime: { return shortcut('D',ctrl|shift); }
            case Id::copyTime: { return shortcut('C',ctrl|shift); }
            case Id::pasteTime: { return shortcut('V',ctrl|shift); }
            case Id::cutTime: { return shortcut('X',ctrl|shift); }
            case Id::deleteTime: { return shortcut(KeyPress::deleteKey,ctrl|shift); }
            case Id::drawOn: { draw=true; break; }
            case Id::drawOff: { draw=false; break; }
            case Id::grid: { gridMenu(focus==notes); break; }
            case Id::finerGrid: { activeGrid().narrower();saveUI(); break; }
            case Id::widerGrid: { activeGrid().wider();saveUI(); break; }
            case Id::snapOn: { activeGrid().snap=true;saveUI(); break; }
            case Id::snapOff: { activeGrid().snap=false;saveUI(); break; }
            case Id::tripletOn: { activeGrid().triplet=true;saveUI(); break; }
            case Id::tripletOff: { activeGrid().triplet=false;saveUI(); break; }
            case Id::gridAuto: { activeGrid().adaptive=true;saveUI(); break; }
            case Id::gridFixed: { activeGrid().adaptive=false;saveUI(); break; }
            case Id::zoomIn: { if(focus==notes)piano.zoomBy(1.25);else zoomBy(1.25); break; }
            case Id::zoomOut: { if(focus==notes)piano.zoomBy(.8);else zoomBy(.8); break; }
            case Id::zoomSelected: { if(focus==notes)piano.zoomSelection();else zoomSelection(); break; }
            case Id::zoomBack: { if(focus==notes)piano.zoomBack();else zoomBack(); break; }
            case Id::fitWidth: { if(focus==notes)piano.zoomFit(false);else fitWidth(); break; }
            case Id::fitHeight: { if(focus==notes)piano.zoomFit(true);else fitHeight(); break; }
            case Id::fullScreen: { if(onToggleFullscreen)onToggleFullscreen(); break; }
            case Id::piano: { arrangementKeys::showDetail(*this,true,false); break; }
            case Id::quantize: { quantizeNotes(); break; }
            case Id::quantizeSettings: { quantizeSettings(); break; }
            case Id::selectNotes: { return shortcut('A',ctrl); }
            case Id::duplicateNotes: { duplicate(); break; }
            case Id::splitNotes: { split(); break; }
            case Id::joinNotes: { consolidate(); break; }
            case Id::deleteNotes: { erase(); break; }
            case Id::semitoneUp: { return shortcut(KeyPress::upKey); }
            case Id::semitoneDown: { return shortcut(KeyPress::downKey); }
            case Id::octaveUp: { return shortcut(KeyPress::upKey,shift); }
            case Id::octaveDown: { return shortcut(KeyPress::downKey,shift); }
            case Id::noteLeft: { return shortcut(KeyPress::leftKey); }
            case Id::noteRight: { return shortcut(KeyPress::rightKey); }
            case Id::longerNotes: { return shortcut(KeyPress::rightKey,shift); }
            case Id::shorterNotes: { return shortcut(KeyPress::leftKey,shift); }
            case Id::velocityUp: { return shortcut(KeyPress::upKey,ctrl); }
            case Id::velocityDown: { return shortcut(KeyPress::downKey,ctrl); }
            case Id::humanize: { advancedMidiTools(1); break; }
            case Id::ramp: { advancedMidiTools(2); break; }
            case Id::legato: { advancedMidiTools(3); break; }
            case Id::overlaps: { advancedMidiTools(4); break; }
            case Id::halveNotes: { advancedMidiTools(5); break; }
            case Id::doubleNotes: { advancedMidiTools(6); break; }
            case Id::reverseNotes: { advancedMidiTools(7); break; }
            case Id::pianoPreviewOn: { piano.setPreviewEnabled(true); break; }
            case Id::pianoPreviewOff: { piano.setPreviewEnabled(false); break; }
            case Id::pianoMenu: { pianoMenu(); break; }
            case Id::pianoScale: { piano.scaleMenu(); break; }
            case Id::noteFold: { piano.setSetting("pvlseFold",true); break; }
            case Id::noteUnfold: { piano.setSetting("pvlseFold",false); break; }
            case Id::scaleOnly: { piano.setSetting("pvlseScaleOnly",true); break; }
            case Id::chromatic: { piano.setSetting("pvlseScaleOnly",false); break; }
            case Id::snapScale: { piano.setSetting("pvlseSnapScale",true); break; }
            case Id::scaleFree: { piano.setSetting("pvlseSnapScale",false); break; }
            case Id::quantScale: { piano.harmonicTool(1); break; }
            case Id::instruments: { openInstrument(); break; }
            case Id::devices: { arrangementKeys::showDetail(*this,false,false); break; }
            case Id::editor: { openDevice(); break; }
            case Id::duplicateDevice: { duplicateDevice(); break; }
            case Id::removeDevice: { removeDevice(chain.getSelectedItemIndex()); break; }
            case Id::moveDeviceUp: { moveDevice(chain.getSelectedItemIndex(),-1); break; }
            case Id::moveDeviceDown: { moveDevice(chain.getSelectedItemIndex(),1); break; }
            case Id::plugMenu: { pluginMenu(chain.getSelectedItemIndex()); break; }
            case Id::plugManager: { managePlugins(); break; }
            case Id::scan: { scan(); break; }
            case Id::scanPlugins: { if(!discovery||discovery->running())return false;discovery->start(false,{},true); break; }
            case Id::folder: { if(!rightLibrary)return false;rightLibrary->chooseFolders(); break; }
            case Id::browser: { showBrowser=true;resized(); break; }
            case Id::hideBrowser: { showBrowser=false;resized(); break; }
            case Id::sampleFolders: { showRightLibrary=true;resized();saveUI(); break; }
            case Id::hideSampleFolders: { showRightLibrary=false;resized();saveUI(); break; }
            case Id::search: { return shortcut('F',ctrl); }
            case Id::preview: { if(voiceLibrarySide==2&&rightLibrary)return arrangementKeys::browserItemKey(*this,&rightLibrary->tree,KeyPress(KeyPress::rightKey));return arrangementKeys::browserItemKey(*this,&browser.tree,KeyPress(KeyPress::rightKey)); break; }
            case Id::previewStop: { if(preview)preview->stop(); break; }
            case Id::importOptions: { importOptions(); break; }
            case Id::activatePlugin: { auto p=currentPlugins()[chain.getSelectedItemIndex()];if(!p->canBeDisabled())return false;if(!p->isEnabled()||bool(p->state["recoveryParked"]))bypassFx.onClick(); break; }
            case Id::deactivatePlugin: { auto p=currentPlugins()[chain.getSelectedItemIndex()];if(!p->canBeDisabled())return false;if(p->isEnabled()&&!bool(p->state["recoveryParked"]))bypassFx.onClick(); break; }
            case Id::autoWarpOn: { warpLoops=true;saveUI(); break; }
            case Id::autoWarpOff: { warpLoops=false;saveUI(); break; }
            case Id::quantizeImportOn: { quantizeImport=true;saveUI(); break; }
            case Id::quantizeImportOff: { quantizeImport=false;saveUI(); break; }
            case Id::autoOff: { setAutomationVisible(false); break; }
            case Id::autoMenu: { automationMenu(masterSelected?-1:trackIndex); break; }
            case Id::autoCopy: { automationEdit(1); break; }
            case Id::autoCut: { automationEdit(2); break; }
            case Id::autoPaste: { automationEdit(3); break; }
            case Id::autoDuplicate: { automationEdit(4); break; }
            case Id::autoDelete: { automationEdit(5); break; }
            case Id::takes: { toggleTakes(); break; }
            case Id::takeNew: { addTakeLane(); break; }
            case Id::captureTakes: { captureTrackTakes(); break; }
            case Id::comp: { takeCommand(1); break; }
            case Id::duplicateTake: { takeCommand(3); break; }
            case Id::renameTake: { takeCommand(5); break; }
            case Id::readAutomationOn: { edit->getAutomationRecordManager().setReadingAutomation(true); break; }
            case Id::readAutomationOff: { edit->getAutomationRecordManager().setReadingAutomation(false); break; }
            case Id::writeAutomationOn: { edit->getAutomationRecordManager().setWritingAutomation(true); break; }
            case Id::writeAutomationOff: { edit->getAutomationRecordManager().setWritingAutomation(false); break; }
            case Id::paramLane: { if(autoParam->getTrack()!=track())return false;transaction();addAutomationLane(trackIndex,autoParam); break; }
            case Id::arrange: { focus=arrangement;loopFocused=false;timeline.grabKeyboardFocus(); break; }
            case Id::overview: { return shortcut('O',ctrl|alt); }
            case Id::returns: { return shortcut('R',ctrl|alt); }
            case Id::showIO: { return shortcut('I',ctrl|alt); }
            case Id::showSends: { return shortcut('S',ctrl|alt); }
            case Id::collapseDetail: { showDetail=false;focus=arrangement;resized(); break; }
        }
        return true;
    };
    const bool success=dispatch();
    timeline.repaint();piano.repaint();navigator.repaint();
    return success;
}
