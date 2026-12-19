#pragma once
void Main::runVoiceControlsTests(const File&,std::function<void(bool,String)> check) {
    auto oldID=voiceLanguage.getSelectedId();
    auto oldStatus=status;
    Component fixture;
    addAndMakeVisible(fixture);
    fixture.setBounds(0,0,320,160);
    TextButton first("QA Motor"),second("QA Motor"),cancel("QA Salir");
    ComboBox box, other;
    int a=0,b=0,cancels=0,changes=0;
    first.onClick=[&]{++a;};
    second.onClick=[&]{++b;};
    cancel.onClick=[&]{++cancels;};
    for(auto* c:{static_cast<Component*>(&first),static_cast<Component*>(&second),static_cast<Component*>(&cancel),
                 static_cast<Component*>(&box),static_cast<Component*>(&other)})fixture.addAndMakeVisible(*c);
    first.setBounds(0,0,80,24);second.setBounds(80,0,80,24);cancel.setBounds(160,0,80,24);
    box.setBounds(0,32,100,24);other.setBounds(110,32,100,24);
    box.setName("QA Fuente");other.setName("QA Salida");
    box.addItem("Canal QA",2);other.addItem("Canal QA",5);
    box.onChange=[&]{++changes;};
    voiceLanguage.setSelectedId(1,dontSendNotification);
    const auto command=[&](const char* text) {return tryVoiceControl(String::fromUTF8(text));};
    auto pump=[] {MessageManager::getInstance()->runDispatchLoopUntil(140);};
    auto ok=[](std::optional<bool> result) {return result.value_or(false);};
    auto rejected=[](std::optional<bool> result) {return result.has_value()&&!*result;};
    auto ambiguous=command("pulsa QA Motor");
    pump();
    check(rejected(ambiguous)&&a==0&&b==0,"Los botones visibles con igual nombre requieren desambiguacion");
    second.setVisible(false);
    check(ok(command("por favor pulsa el botón QA Motor")),"El nombre hablado acepta mayusculas y acentos");
    pump();
    check(a==1&&b==0,"El boton visible recibe su callback real y el oculto no");
    first.setEnabled(false);second.setVisible(true);second.setTopLeftPosition(400,0);
    check(rejected(command("pulsa QA Motor")),"Quedan fuera los controles desactivados o recortados por el contenedor");
    check(rejected(command("elige la opción canal QA")),"Una opcion compartida entre dos listas no modifica ninguna de ellas");
    check(ok(command("elige la opción Canal QA en QA Fuente"))&&box.getSelectedId()==2&&other.getSelectedId()==0&&changes==1,
          "Elegir una opcion en la lista indicada invoca su cambio una sola vez");
    voiceLanguage.setSelectedId(2,dontSendNotification);
    check(!command("pulsa QA Salir").has_value()&&!command("set tempo to 140").has_value(),"El idioma y las ordenes musicales conservan su propio contexto");
    check(ok(command("click on QA Salir")),"El prefijo de pulsacion en ingles resuelve el control");
    pump();
    check(cancels==1,"Una orden final de pulsacion genera un solo clic");
    Component modal;
    TextButton modalButton("QA Modal");
    modal.setBounds(0,70,230,60);
    modalButton.setBounds(0,0,130,24);
    int modalClicks=0; modalButton.onClick=[&]{++modalClicks;};
    fixture.addAndMakeVisible(modal);modal.addAndMakeVisible(modalButton);
    modal.enterModalState(false);
    auto background=command("press QA Salir"),inModal=command("press QA Modal");
    pump();
    modal.exitModalState(0);
    check(rejected(background)&&ok(inModal)&&modalClicks==1&&cancels==1,
          "Una ventana modal recibe el clic sin activar elementos del Arrangement");
    voiceLanguage.setSelectedId(oldID,dontSendNotification);setStatus(oldStatus);
}
