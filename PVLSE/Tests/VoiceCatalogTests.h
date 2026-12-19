#pragma once

void Main::runVoiceCatalogTests(const File&,std::function<void(bool,String)> check) {
    using namespace pvlseVoice::catalog;
    bool unique=true,consistent=true;
    for(std::size_t i=0;i<std::size(entries);++i) {
        const auto& row=entries[i];
        unique &= lookup(row.es,false)==int(i) && lookup(row.en,true)==int(i);
        for(bool en:{false,true}) {
            const auto commands=pvlseVoice::parse(en?row.en:row.es,en?pvlseVoice::Language::english:pvlseVoice::Language::spanish);
            consistent &= commands.size()==1 && commands.front().action==pvlseVoice::Action::catalog && commands.front().value==double(i);
        }
        consistent &= static_cast<std::size_t>(row.id)==i && *row.groupEs && *row.groupEn;
    }
    check(consistent&&unique,"Todas las entradas del catalogo resuelven su accion y grupo en ambos idiomas");
    check(lookup("¡Duplica la pista!",false)==lookup("duplicar pista",false)
          &&lookup("EXPORT MIDI",true)==lookup("export midi clip",true)
          &&lookup("please delete everything in the entire studio",true)==-1,
          "Voz reconoce variantes naturales y rechaza frases desconocidas sin coincidencias parciales");
    check(guide(false).find("cuantizar notas")!=std::string::npos
          &&guide(true).find("export audio (dialog)")!=std::string::npos,
          "La guia bilingue identifica los comandos que abren un dialogo");
    const auto run=[this](const char* phrase,bool en=false){return performCatalogCommand(pvlseVoice::catalog::lookup(phrase,en));};
    newProject(false);
    const int initial=tracksList().size();
    check(run("crear pista midi")&&tracksList().size()==initial+1&&bool(track()->state["pvlseMidi"]),
          "El catalogo ejecuta la creacion nativa de pistas MIDI");
    auto* created=track();
    marker=4;selectionIsRange=false;
    check(run("create midi clip",true)&&midiClip()&&beats(midiClip()->getPosition().getStart())==4,
          "Crear clip por voz utiliza el cursor de Arrangement");
    if(midiClip()) {
        auto* n=midiClip()->getSequence().addNote(48,BP(0),BD(1),100,0,nullptr);
        check(run("select all notes",true)&&piano.selection.contains(n->state)&&run("subir una octava")&&n->getNoteNumber()==60,
              "Una orden de notas dirige el foco al piano roll y transpone la seleccion");
    }
    const bool oldSnap=noteGrid.snap;
    run("disable grid snapping",true);const bool off=!noteGrid.snap;
    run("activar ajuste a rejilla");
    check(off&&noteGrid.snap,"Las ordenes de rejilla actuan sobre el editor en foco");
    noteGrid.snap=oldSnap;saveUI();
    const auto oldClick=bool(edit->clickTrackEnabled);
    run("activar metronomo");
    check(bool(edit->clickTrackEnabled)&&run("disable metronome",true)&&!edit->clickTrackEnabled,
          "Activar y desactivar el metronomo por voz es idempotente");
    edit->clickTrackEnabled=oldClick;
    check(run("add locator",true)&&locatorRoot(false).getNumChildren()==1,
          "La orden de localizador crea una referencia en el proyecto");
    check(run("create return track",true)&&track()!=created&&track()->state.hasProperty("pvlseReturn"),
          "El catalogo crea un canal de retorno real");
    run("seleccionar master");
    check(masterSelected&&!run("eliminar pista seleccionada")&&tracksList().size()==initial+2,
          "Una orden especifica de pista no borra el canal anterior desde el master");
    newProject(true);
}
