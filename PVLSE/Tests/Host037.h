// Exercise the complete project save, mixer and offline render path.
{
 newProject(false,false);stopTimer();selectTrack(0);edit->getTransport().looping=false;
 auto& sourceTrack=*track();
 auto input=sourceTrack.insertWaveClip("Audio 037",sample37,{{TP(0),TP(2)},TD(0)},false);
 if(input)input->setAutoTempo(false);
 check(input!=nullptr,"Clip de prueba para exportar");
 te::EditItemID firstID;
 for(const auto& def:pvfx::list()){
  if(def.kind==pvfx::Tuner||def.kind==pvfx::Spectrum||def.kind==pvfx::AutoFilter||def.kind==pvfx::Compressor||def.kind==pvfx::Echo||def.kind==pvfx::Utility){
   addDevice({def.title,def.id});
   auto* f=dynamic_cast<pvfx::Effect*>(devicePanel?devicePanel->plugin():nullptr);
   if(!f){check(false,String(def.title)+" / pista");continue;}
   if(def.kind==pvfx::AutoFilter){
    firstID=f->itemID;auto p=f->params[0]->parameter;auto& c=p->getCurve();
    c.clear();c.addPoint(TP(0),820.f,0);c.addPoint(TP(1),7200.f,0);c.addPoint(TP(1.9),540.f,0);
   }
  }
 }
 edit->dispatchPendingUpdatesSynchronously();
 auto saved=dir.getChildFile("Prueba37.pvlse");check(te::EditFileOperations(*edit).saveAs(saved,true),"Guardar proyecto con efectos");
 load(saved);selectTrack(0);auto* restored=dynamic_cast<pvfx::Effect*>(te::findPluginForID(*edit,firstID).get());
 check(restored&&restored->params[0]->parameter->getCurve().getNumPoints()==3,"Recuperar curva de Auto Filter tras abrir proyecto");
 auto& transport=edit->getTransport();transport.looping=false;transport.ensureContextAllocated();pump37(70);
 AudioBuffer<float> block(2,256);MidiBuffer midi;float peak37=0;
 for(int i=0;i<10;++i){block.clear();midi.clear();device.processBlock(block,midi);}
 transport.setPosition(TP(0));transport.play(false);
 for(int i=0;i<375;++i){block.clear();midi.clear();device.processBlock(block,midi);peak37=jmax(peak37,block.getMagnitude(0,256));}
 transport.stop(false,false);check(peak37>.0001f&&std::isfinite(peak37),"Cadena con seis efectos y automatización en reproducción");
 audioExport::Settings out;out.rate=48000;out.bits=32;out.dither=audioExport::Dither::none;String status;auto file=dir.getChildFile("Mix.wav");
 auto ok=writeAudioExport(out,{TP(0),TP(2)},{nullptr},file,status);
 std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(file));AudioBuffer<float> result(2,96000);
 bool passed=ok.wasOk()&&reader&&reader->lengthInSamples==96000&&reader->read(&result,0,96000,0,true,true)&&result.getMagnitude(0,96000)>.0001f;
 check(passed,"WAV procesado a 48 kHz y 32 bits");
 if(passed){result.addFrom(0,0,sig,0,0,96000,-1);check(result.getMagnitude(0,96000)>.02f,"La exportación difiere de la entrada");}
}
