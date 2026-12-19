#include <juce_gui_basics/juce_gui_basics.h>
#if JUCE_WINDOWS
#include <windows.h>
#include <wincrypt.h>
#include <array>

namespace voxSpan {
using namespace juce;
namespace {
constexpr auto home="https://www.voxengo.com/product/span/";
constexpr auto source="https://www.voxengo.com/files/VoxengoSPAN_324_Win32_64_VST_VST3_AAX_setup.exe";
constexpr auto hash="dc62221a8f0784165ae0ff1482c6a96f9911b5dc9e6afeada67b3d46f4385ec2";
constexpr size_t bytes=9278200;
using Callback=std::function<void()>;
void retryDialog(Callback retry){
    AlertWindow::showAsync(MessageBoxOptions().withTitle("Voxengo SPAN")
      .withMessage(String::fromUTF8("Termina la instalación de SPAN en formato VST3 de 64 bits. Después pulsa Insertar para cargarlo en el canal seleccionado."))
      .withButton("Insertar").withButton("Cancelar"),[retry](int result){if(result==1)retry();});
}
void fallback(Callback retry){
    AlertWindow::showAsync(MessageBoxOptions().withTitle("Voxengo SPAN")
      .withMessage(String::fromUTF8("No se pudo descargar, verificar o abrir el instalador de Voxengo. Puedes obtener la versión VST3 de 64 bits en su web."))
      .withButton("Abrir Voxengo").withButton("Cancelar"),[retry](int result){
        if(result==1 && URL(home).launchInDefaultBrowser())retryDialog(retry);
    });
}
// Download only after the user opts in. Allow exactly the original installer
// reviewed for this release. Keep all licence and component choices interactive.
class Download final:public ThreadWithProgressWindow{
    Callback retry;
    File folder,exe;
    bool ok=false;
public:
    explicit Download(Callback cb):ThreadWithProgressWindow("Voxengo SPAN 3.24",true,true,20000,"Cancelar"),retry(std::move(cb)){
        folder=File::getSpecialLocation(File::tempDirectory).getChildFile("PVLSE-"+Uuid().toString());
        exe=folder.getChildFile("VoxengoSPAN_324_Win32_64_VST_VST3_AAX_setup.exe");
        setStatusMessage("Descargando desde www.voxengo.com");
    }
    void run() override{
        int code=0;
        auto input=URL(source).createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs(12000).withNumRedirectsToFollow(0).withStatusCode(&code));
        if(!input || code!=200 || threadShouldExit())return;
        MemoryBlock data(bytes);size_t pos=0;
        while(pos<bytes&&!threadShouldExit()){
            int n=input->read(static_cast<char*>(data.getData())+pos,int(jmin<size_t>(bytes-pos,65536)));
            if(n<=0)return;
            pos+=size_t(n);setProgress(double(pos)/bytes);
        }
        if(pos!=bytes||threadShouldExit())return;
        std::array<BYTE,32> digest{};DWORD len=DWORD(digest.size());
        if(!CryptHashCertificate2(L"SHA256",0,nullptr,static_cast<const BYTE*>(data.getData()),DWORD(bytes),digest.data(),&len)
           ||len!=32||String::toHexString(digest.data(),int(len),0)!=hash)return;
        if(!folder.createDirectory().wasOk()||!exe.replaceWithData(data.getData(),data.getSize()))return;
        ok=true;
    }
    void threadComplete(bool cancelled) override{
        auto next=retry;
        if(!cancelled && ok && exe.startAsProcess())retryDialog(next);
        else {
            if(folder.isDirectory())folder.deleteRecursively();
            if(!cancelled)fallback(next);
        }
        delete this;
    }
};
}
void offerInstaller(std::function<void()> retry){
    AlertWindow::showAsync(MessageBoxOptions().withTitle("Voxengo SPAN")
      .withMessage(String::fromUTF8("PVLSE no encuentra el VST3 de Voxengo SPAN. Puedes descargar y abrir el instalador original de Voxengo (3.24, 9,3 MB). Selecciona VST3 de 64 bits. Si ya lo tienes en otra carpeta, añádela al buscador de plugins."))
      .withButton("Descargar e instalar").withButton("Web de Voxengo").withButton("Cancelar"),
      [retry](int result){
        if(result==1)(new Download(retry))->launchThread();
        else if(result==2 && URL(home).launchInDefaultBrowser())retryDialog(retry);
      });
}
}
#endif
