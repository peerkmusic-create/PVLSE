#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
namespace peerkui {
inline juce::String utf8(const char* text){return juce::String::fromUTF8(text);}
struct Palette { juce::Colour bg,panel,border,acid,ink,muted,screen; };
inline Palette palette(bool light,bool metal=false) {
    if(!metal) {
        if(light)return {juce::Colour(0xffc9cdd1),juce::Colour(0xffe0e3e5),juce::Colour(0xff9ba3ab),juce::Colour(0xffa94c13),juce::Colour(0xff182029),juce::Colour(0xff4c5965),juce::Colour(0xffeef0f1)};
        return {juce::Colour(0xff121519),juce::Colour(0xff24292f),juce::Colour(0xff454d57),juce::Colour(0xfff29a54),juce::Colour(0xffe4e8ec),juce::Colour(0xffa4adb7),juce::Colour(0xff15191e)};
    }
    if(light)return {juce::Colour(0xffbcbfbc),juce::Colour(0xffd2d4d1),juce::Colour(0xff90948f),juce::Colour(0xffa94c13),juce::Colour(0xff182029),juce::Colour(0xff4c5965),juce::Colour(0xffeef0f1)};
    return {juce::Colour(0xff202322),juce::Colour(0xff373b39),juce::Colour(0xff666d68),juce::Colour(0xfff29a54),juce::Colour(0xffe4e8ec),juce::Colour(0xffa4adb7),juce::Colour(0xff15191e)};
}
struct Entry { const char *en,*es,*helpEn,*helpEs; };
inline const std::map<std::string,Entry>& parameters() {
    static const std::map<std::string,Entry> data={
{"sub",{"SUB LEVEL","NIVEL SUB","Amount of sub oscillator. Adds weight in the lowest register.","Cantidad del oscilador subgrave. Refuerza el peso en la zona baja."}},
{"tune",{"TUNE","AFINACIÓN","Fundamental frequency of the kick in Hz. Lower values deepen the body.","Frecuencia fundamental del bombo en Hz. Un valor menor hace el cuerpo más grave."}},
{"decay",{"DECAY","CAÍDA","Length of the amplitude envelope. Controls the kick tail.","Duración de la envolvente de amplitud. Controla la cola del bombo."}},
{"transient",{"TRANSIENT","TRANSITORIO","Attack intensity of the punch and click layers. The transient is the initial impact of the kick.","Intensidad inicial de las capas golpe y clic. El transitorio es el impacto inicial del bombo."}},
{"wave",{"WAVEFORM","FORMA DE ONDA","Body oscillator shape: sine is smooth; triangle, saw, square and harmonic table add harmonics. All are synthesised.","Forma del oscilador principal: seno suave; triángulo, sierra, cuadrada y tabla armónica añaden armónicos. Todo se sintetiza."}},
{"phase",{"START PHASE","FASE INICIAL","Starting oscillator phase. Changes the first cycles and the attack without changing tuning.","Fase inicial del oscilador. Cambia los primeros ciclos y el ataque sin modificar la afinación."}},
{"drift",{"PITCH DRIFT","DERIVA TONAL","Small pitch variations in cents. Adds variation between strikes.","Pequeñas variaciones de afinación en cents. Añade diferencias entre golpes."}},
{"pitchDepth",{"PITCH DEPTH","RECORRIDO TONAL","Starting pitch sweep in semitones above the fundamental. More depth produces a sharper descending attack.","Recorrido tonal en semitonos por encima de la fundamental. Más recorrido produce un ataque descendente más marcado."}},
{"pitchTime",{"PITCH TIME","TIEMPO TONAL","Duration of the pitch envelope in milliseconds. Short values give a fast knock; longer values reveal the pitch drop.","Duración de la envolvente tonal en milisegundos. Corto: golpe rápido. Largo: caída de tono más audible."}},
{"attack",{"AMP ATTACK","ATAQUE AMPL.","Fade-in time of the amplitude envelope. Increase it to soften the initial click.","Tiempo de entrada de la envolvente de amplitud. Súbelo para suavizar el clic inicial."}},
{"sustain",{"SUSTAIN","SOSTENIDO","Minimum held amplitude while a MIDI note remains active in gated mode.","Nivel sostenido mientras la nota MIDI sigue activa en modo de puerta."}},
{"release",{"AMP RELEASE","SALIDA AMPL.","Fade-out after MIDI note-off when One shot is disabled.","Desvanecimiento al soltar la nota MIDI con Disparo único desactivado."}},
{"oneShot",{"ONE SHOT","DISPARO ÚNICO","Plays the complete kick after each note-on, regardless of note length.","Reproduce el bombo completo al recibir una nota, independientemente de su duración."}},
{"poly",{"VOICES","VOCES","Maximum simultaneous voices. A new note replaces the oldest voice when the limit is reached.","Máximo de voces simultáneas. Una nueva nota sustituye a la más antigua al alcanzar el límite."}},
{"tracking",{"MIDI PITCH","TONO MIDI","Makes MIDI notes transpose the kick relative to the root note.","Hace que las notas MIDI transpongan el bombo respecto a la nota raíz."}},
{"root",{"ROOT NOTE","NOTA RAÍZ","MIDI note number that plays the original tuning. Used for audition too.","Número de nota MIDI que reproduce la afinación original. También se usa al escuchar el bombo."}},
{"oversample",{"QUALITY","CALIDAD","Internal oversampling reduces aliasing from distortion. Higher settings use more CPU and take effect when the engine is idle.","El sobremuestreo reduce el aliasing de la distorsión. Los valores altos consumen más CPU y se aplican cuando el motor queda en reposo."}},
{"input",{"INPUT GAIN","GANANCIA ENTR.","Gain before processing. Raises the signal entering distortion and compression.","Ganancia antes del procesado. Aumenta la señal que entra en distorsión y compresión."}},
{"output",{"OUTPUT GAIN","GANANCIA SALIDA","Final gain from -36 to +24 dB. Raises level before the safety ceiling; excessive gain increases clipping.","Ganancia final de -36 a +24 dB. Aumenta el nivel antes del techo de seguridad; un exceso añade recorte."}},
{"polarity",{"INVERT POLARITY","INVERTIR POL.","Inverts both channels. Useful when checking phase interaction with other sounds.","Invierte ambos canales. Útil para comprobar la relación de fase con otros sonidos."}},
{"threshold",{"THRESHOLD","UMBRAL COMP.","Compression begins above this level. Lower values compress more of the kick.","La compresión actúa por encima de este nivel. Un valor más bajo comprime más parte del bombo."}},
{"ratio",{"RATIO","RELACIÓN","Compression ratio above threshold. A higher ratio reduces peaks more strongly.","Relación de compresión por encima del umbral. Una relación alta reduce más los picos."}},
{"compAttack",{"COMP. ATTACK","ATAQUE COMP.","Compressor reaction time. A slower attack lets more of the initial impact pass.","Tiempo de reacción del compresor. Un ataque más lento deja pasar más impacto inicial."}},
{"compRelease",{"COMP. RELEASE","SALIDA COMP.","Time taken for compression to recover after a peak.","Tiempo que tarda el compresor en recuperar la ganancia después de un pico."}},
{"knee",{"KNEE","CODO COMP.","Width of the transition into compression. A larger knee makes the onset more gradual.","Anchura de la transición a la compresión. Un codo mayor suaviza su entrada."}},
{"makeup",{"MAKEUP GAIN","COMPENSACIÓN","Gain after compression. Restores level lost through gain reduction.","Ganancia posterior a la compresión. Recupera el nivel perdido por la reducción de ganancia."}},
{"detector",{"DETECTOR","DETECTOR","Peak responds to instantaneous peaks; RMS follows average energy.","Pico responde a máximos instantáneos; RMS sigue la energía media."}},
{"compMix",{"COMP. MIX","MEZCLA COMP.","Dry/wet compression blend. Zero is dry; one is fully compressed.","Mezcla de señal original y comprimida. Cero: original. Uno: totalmente comprimida."}},
{"algorithm",{"DISTORTION TYPE","TIPO DISTORSIÓN","Chooses the waveshaper: clipping, analog, tape, tube, wavefold, bitcrush, diode, asymmetric or multiband. Adds harmonics and changes density.","Elige el proceso: recorte, analógico, cinta, válvula, plegado, reducción de bits, diodo, asimétrico o multibanda. Añade armónicos y cambia la densidad."}},
{"drive",{"DRIVE","SATURACIÓN","Gain into the distortion circuit. Higher values create more harmonics and flatten peaks.","Ganancia que entra en el circuito de distorsión. Un valor alto genera más armónicos y aplana los picos."}},
{"driveMix",{"DISTORTION MIX","MEZCLA DIST.","Blends the original and distorted signal. Zero bypasses the audible distortion branch.","Mezcla señal original y distorsionada. Cero elimina la aportación de la rama de distorsión."}},
{"driveHP",{"DIST. LOW CUT","CORTE GRAVE DIST.","Removes low frequencies from the distortion branch before waveshaping. The dry branch keeps its bass.","Filtra graves de la rama de distorsión antes del procesado. La rama original conserva sus graves."}},
{"driveLP",{"DIST. HIGH CUT","CORTE AGUDO DIST.","Filters high frequencies after distortion. Lower it to reduce harsh upper harmonics.","Filtra agudos después de la distorsión. Bájalo para reducir armónicos superiores ásperos."}},
{"gate",{"GATE THRESHOLD","UMBRAL PUERTA","Attenuates signal below this level. -90 dB disables the gate; higher values shorten quiet tails.","Atenúa la señal por debajo del umbral. -90 dB desactiva la puerta; un valor mayor acorta las colas débiles."}},
{"expander",{"EXPANDER RATIO","REL. EXPANSOR","Attenuates quiet signal below the gate threshold. One is neutral; higher values reduce tails more.","Atenúa la señal débil bajo el umbral de puerta. Uno es neutro; valores mayores reducen más las colas."}},
{"snap",{"TRANSIENT SHAPE","FORMA TRANS.","Boosts or cuts the detected onset in dB before effects. Positive adds punch; negative softens it.","Realza o reduce en dB el ataque detectado antes de los efectos. Positivo: más golpe. Negativo: más suave."}},
{"clip",{"PRE-CLIP CEILING","TECHO PREVIO","Hard clipping ceiling before rumble and output gain. Lower values flatten the waveform earlier.","Techo de recorte antes del retumbe y la ganancia de salida. Un valor menor aplana antes la onda."}},
{"limit",{"OUTPUT CEILING","TECHO SALIDA","Final sample-peak clipping ceiling in dBFS. This is a safety clipper, not a true-peak limiter.","Techo final de recorte de picos de muestra en dBFS. Es un recortador de seguridad, no un limitador de pico real."}},
{"rumble",{"RUMBLE MIX","MEZCLA RETUMBE","Adds a filtered delay tail for low-frequency rumble.","Añade una cola de retardo filtrada para crear retumbe grave."}},
{"bpm",{"TEMPO","TEMPO","Fallback tempo when host sync is off or the host provides no tempo.","Tempo usado si la sincronía está desactivada o el programa anfitrión no proporciona tempo."}},
{"sync",{"HOST SYNC","SINCRONÍA DAW","Uses the host tempo for the rumble delay when available.","Usa el tempo del programa anfitrión para el retardo del retumbe cuando está disponible."}},
{"rumbleTime",{"RUMBLE TIME","TIEMPO RETUMBE","Delay time in beats. Follows the host or fallback tempo.","Tiempo de retardo en pulsos. Sigue el tempo del programa anfitrión o el tempo interno."}},
{"rumbleFeedback",{"RUMBLE FEEDBACK","REALIM. RETUMBE","Amount fed back into the rumble delay. Higher values extend its tail.","Cantidad que vuelve a entrar en el retardo del retumbe. Un valor alto prolonga la cola."}},
{"modDepth",{"PITCH LFO DEPTH","CANTIDAD LFO","Pitch modulation depth in cents. Zero disables pitch modulation.","Profundidad de modulación tonal en cents. Cero desactiva la modulación."}},
{"modRate",{"LFO RATE","FRECUENCIA LFO","Speed of the pitch modulation oscillator in Hz.","Velocidad del oscilador de modulación tonal en Hz."}},
{"width",{"TEXTURE WIDTH","ANCHURA TEXTURA","Stereo width of the texture layer. The main kick stays centred; no width is produced without texture.","Anchura estéreo de la capa de textura. El bombo principal permanece centrado; sin textura no se genera anchura."}},
{"multiComp",{"MULTIBAND MIX","MEZCLA MULTIB.","Blends three-band compression with the unprocessed signal.","Mezcla la compresión en tres bandas con la señal sin ese procesado."}},
{"followDrive",{"ENV. TO DRIVE","ENV. A SATUR.","Modulates distortion gain from the signal envelope. Positive adds drive on louder attacks; negative reduces it.","Modula la saturación con la envolvente de señal. Positivo añade saturación en ataques fuertes; negativo la reduce."}},
{"eqOn",{"EQ ENABLED","ACTIVAR EQ","Enables or bypasses all six equaliser bands.","Activa o desactiva las seis bandas del ecualizador."}},
{"mono",{"FULL MONO","MONO TOTAL","Sums left and right to their average and sends it equally to both channels. Overrides stereo width.","Promedia los canales izquierdo y derecho y envía esa suma a ambos. Anula la anchura estéreo."}},
{"bassMono",{"BASS MONO","GRAVES MONO","Reduces stereo difference below 0-500 Hz with a 12 dB/oct side high-pass. 0 Hz is off. The centre stays unchanged; the crossover is gradual.","Reduce la diferencia estéreo bajo 0-500 Hz con un filtro lateral de 12 dB/oct. 0 Hz lo desactiva. El centro no cambia; la transición es gradual."}}
};return data;
}
inline juce::String layerName(int n,bool es) {const char* en[]={"SUB","BODY","PUNCH","CLICK","TEXTURE"};const char* sp[]={"SUB","CUERPO","GOLPE","CLIC","TEXTURA"};return utf8(es?sp[n]:en[n]);}
inline juce::String paramText(const std::string&id,bool es,bool help=false) {
    auto it=parameters().find(id);if(it!=parameters().end()){auto&e=it->second;return utf8(help?(es?e.helpEs:e.helpEn):(es?e.es:e.en));}
    if(id.size()>2&&id[0]=='l'&&std::isdigit(id[1])) {
        auto n=id[1]-'0';auto suffix=id.substr(2);auto name=layerName(n,es);
        static const std::map<std::string,Entry> entries={
            {"gain",{"LEVEL","NIVEL","Layer amplitude. Zero silences this layer.","Amplitud de la capa. Cero silencia esta capa."}},
            {"tune",{"TUNE","TONO","Layer pitch offset in semitones.","Desplazamiento tonal de la capa en semitonos."}},
            {"length",{"LENGTH","DURACIÓN","Layer duration multiplier. Below one shortens it; above one lengthens it.","Multiplicador de duración. Menos de uno acorta la capa; más de uno la alarga."}},
            {"phase",{"PHASE","FASE","Initial phase offset for this layer.","Desplazamiento de fase inicial de esta capa."}},
            {"drive",{"DRIVE","SATURACIÓN","Saturation applied to this layer before mixing it with the others.","Saturación aplicada a esta capa antes de mezclarla con las demás."}},
            {"mute",{"MUTE","SILENCIAR","Silences this layer.","Silencia esta capa."}},
            {"solo",{"SOLO","SOLO","Isolates this layer. Multiple solo layers can play together.","Aísla esta capa. Varias capas en solo pueden sonar juntas."}},
            {"attack",{"ATTACK","ATAQUE","Layer fade-in time in milliseconds.","Tiempo de entrada de la capa en milisegundos."}},
            {"curve",{"ENV. CURVE","CURVA ENV.","Shapes this layer's amplitude decay.","Modifica la curva de caída de amplitud de esta capa."}}
        };auto e=entries.at(suffix);
        if(!help)return es?utf8(e.es)+" "+name:name+" "+utf8(e.en);
        auto text=name+": "+utf8(es?e.helpEs:e.helpEn);
        if(n>=3)text+=utf8(es?" Esta capa usa ruido sintetizado; silénciala o reduce su nivel si buscas un golpe limpio.":" This layer uses synthesised noise; mute it or reduce its level for a clean hit.");
        return text;
    }
    if(id.rfind("eq",0)==0&&id.size()>3&&std::isdigit(id[2])) {
        auto suffix=id.substr(3);static const std::map<std::string,Entry> entries={
            {"on",{"BAND ENABLED","ACTIVAR BANDA","Enables or bypasses this band without losing its frequency, gain, Q or filter type.","Activa o desactiva esta banda conservando su frecuencia, ganancia, Q y tipo de filtro."}},
            {"freq",{"FREQUENCY","FRECUENCIA","Centre or cutoff frequency of the selected EQ band.","Frecuencia central o de corte de la banda de EQ seleccionada."}},
            {"gain",{"GAIN","GANANCIA","Boost or cut in dB. Applies to bell and shelf filters.","Realce o reducción en dB. Se aplica a filtros de campana y estantería."}},
            {"q",{"Q / RESONANCE","Q / RESONANCIA","Bandwidth or resonance. A higher Q narrows the affected frequency range.","Anchura de banda o resonancia. Una Q mayor estrecha la zona de frecuencias afectada."}},
            {"type",{"FILTER TYPE","TIPO DE FILTRO","Bell shapes a band; cuts remove lows or highs; shelves adjust a whole range; notch rejects a narrow band.","Campana modifica una banda; los cortes eliminan graves o agudos; las estanterías ajustan una zona; muesca rechaza una banda estrecha."}},
            {"slope",{"CUT SLOPE","PENDIENTE CORTE","12, 24 or 48 dB/oct for low-cut and high-cut filters. Other types do not use this setting.","12, 24 o 48 dB/oct para filtros de corte de graves y agudos. Los demás tipos no usan este ajuste."}}
        };auto e=entries.at(suffix);return utf8(help?(es?e.helpEs:e.helpEn):(es?e.es:e.en));
    }
    return juce::String(id);
}
inline juce::String translate(const juce::String& s,bool es) {
    if(!es)return s;
    static const std::map<juce::String,const char*> words={
{"AMPLITUDE","AMPLITUD"},{"PITCH","TONO"},{"AUDITION","ESCUCHAR"},{"GENERATE","GENERAR"},{"MUTATE","VARIAR"},{"RANDOM","AZAR"},{"UNDO","DESHACER"},{"REDO","REHACER"},{"LOCK ALL","BLOQUEAR"},{"UNLOCK ALL","DESBLOQUEAR"},{"LOAD","CARGAR"},{"SAVE","GUARDAR"},{"RENAME","RENOMBRAR"},{"DELETE","BORRAR"},{"EXPORT WAV","EXPORTAR WAV"},{"BATCH x8","LOTE x8"},{"DRAG WAV","ARRASTRAR WAV"},{"Normalize","Normalizar"},{"SYNTH","SÍNTESIS"},{"LAYERS","CAPAS"},{"TRANSIENT","TRANSITORIO"},{"DISTORTION","DISTORSIÓN"},{"DYNAMICS","DINÁMICA"},{"MODULATION","MODULACIÓN"},{"ANALYZER","ANALIZADOR"},{"EXPORT","EXPORTACIÓN"},{"BODY","CUERPO"},{"PUNCH","GOLPE"},{"CLICK","CLIC"},{"TEXTURE","TEXTURA"},{"Linear","Lineal"},{"Exponential","Exponencial"},{"Hard Clip","Recorte duro"},{"Soft Clip","Recorte suave"},{"Analog","Analógico"},{"Tape","Cinta"},{"Tube","Válvula"},{"Wavefold","Plegado"},{"Bitcrush","Reducción bits"},{"Diode","Diodo"},{"Asymmetric","Asimétrico"},{"Multiband","Multibanda"},{"Sine","Seno"},{"Triangle","Triángulo"},{"Saw","Sierra"},{"Square","Cuadrada"},{"Harmonic table","Tabla armónica"},{"1x (when idle)","1x (en reposo)"},{"2x (when idle)","2x (en reposo)"},{"4x (when idle)","4x (en reposo)"},{"8x (when idle)","8x (en reposo)"},{"Bell","Campana"},{"Low Cut","Corte graves"},{"High Cut","Corte agudos"},{"Low Shelf","Estant. graves"},{"High Shelf","Estant. agudos"},{"Notch","Muesca"},{"Peak","Pico"},{"OUTPUT","SALIDA"},{"NAME","NOMBRE"},{"LAYER","CAPA"},{"EQ BAND","BANDA EQ"},{"BIT DEPTH","RESOLUCIÓN"},{"SAMPLE RATE","FREC. MUESTREO"},{"DURATION","DURACIÓN"},{"EXPORT HEADROOM","TECHO EXPORTACIÓN"},{"PURE SYNTH","SÍNTESIS PURA"},{"Render the current kick or export eight variations.","Exporta el bombo actual o un lote de ocho variaciones."},{"Export a WAV first.","Exporta primero un WAV."},{"Name already exists.","El nombre ya existe."},{"Renamed.","Nombre cambiado."},{"Delete preset?","¿Borrar preset?"},{"Delete","Borrar"},{"Cancel","Cancelar"},{"Preset write failed.","No se pudo guardar el preset."},{"Select a preset.","Selecciona un preset."},{"Invalid preset.","Preset no válido."},{"Pure synthesis: WAV import is disabled.","Síntesis pura: importación de WAV desactivada."},{"Export is busy.","Exportación en curso."},{"Export variations folder","Carpeta de variaciones"},{"Export kick WAV","Exportar bombo WAV"},{"Rendering offline...","Calculando audio..."},{"Saved: ","Guardado: "},{"Loaded ","Cargado: "},{"Export completed: ","Exportación completada: "},{"Export failed: ","Error de exportación: "},{"A active","A activo"},{"B active","B activo"},{"FUNDAMENTAL  ","FUNDAMENTAL  "},{" ms     /     CORRELATION  "," ms     /     CORRELACIÓN  "},{" Hz     /     TRANSIENT  "," Hz     /     TRANSITORIO  "},{"     /     PEAK EST.  ","     /     PICO EST.  "},{"LOW CUT","CORTE GRAVES"},{"HIGH CUT","CORTE AGUDOS"},{"BAND","BANDA"},{"LIGHT","CLARO"},{"DARK","OSCURO"}
};auto it=words.find(s);return it==words.end()?s:utf8(it->second);
}
}
