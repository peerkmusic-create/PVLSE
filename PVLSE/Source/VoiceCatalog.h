#pragma once
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>

namespace pvlseVoice::catalog {
enum class Id {
    voiceGuide,
    projectMenu,
    newProject,
    openProject,
    saveProject,
    saveAs,
    importMedia,
    exportAudio,
    exportMidi,
    mediaHealth,
    settings,
    redo,
    historyPanel,
    resume,
    playSelection,
    beginning,
    loopOn,
    loopOff,
    loopSelection,
    halfLoop,
    doubleLoop,
    previousLoop,
    nextLoop,
    selectLoop,
    metronomeOn,
    metronomeOff,
    followOn,
    followOff,
    addLocator,
    prevLocator,
    nextLocator,
    locators,
    recordingSettings,
    loopStart,
    loopEnd,
    audioTrack,
    midiTrack,
    returnTrack,
    bus,
    group,
    ungroup,
    duplicateTrack,
    deleteTrack,
    trackRename,
    upTrack,
    downTrack,
    master,
    moveTrackUp,
    moveTrackDown,
    armTrack,
    disarmTrack,
    freeze,
    unfreeze,
    flatten,
    bounce,
    bounceNew,
    input,
    output,
    sends,
    trackMenu,
    increaseHeight,
    decreaseHeight,
    muteTrack,
    unmuteTrack,
    soloTrack,
    unsoloTrack,
    copy,
    cut,
    paste,
    duplicate,
    erase,
    selectAll,
    clearSelection,
    createClip,
    duplicateClip,
    splitClip,
    consolidate,
    clipRename,
    clipMenu,
    clipMute,
    clipUnmute,
    clipLeft,
    clipRight,
    reverse,
    warp,
    fade,
    clearFade,
    crossfade,
    audioTools,
    insertTime,
    duplicateTime,
    copyTime,
    pasteTime,
    cutTime,
    deleteTime,
    drawOn,
    drawOff,
    grid,
    finerGrid,
    widerGrid,
    snapOn,
    snapOff,
    tripletOn,
    tripletOff,
    gridAuto,
    gridFixed,
    zoomIn,
    zoomOut,
    zoomSelected,
    zoomBack,
    fitWidth,
    fitHeight,
    fullScreen,
    piano,
    quantize,
    quantizeSettings,
    selectNotes,
    duplicateNotes,
    splitNotes,
    joinNotes,
    deleteNotes,
    semitoneUp,
    semitoneDown,
    octaveUp,
    octaveDown,
    noteLeft,
    noteRight,
    longerNotes,
    shorterNotes,
    velocityUp,
    velocityDown,
    humanize,
    ramp,
    legato,
    overlaps,
    halveNotes,
    doubleNotes,
    reverseNotes,
    pianoPreviewOn,
    pianoPreviewOff,
    pianoMenu,
    pianoScale,
    noteFold,
    noteUnfold,
    scaleOnly,
    chromatic,
    snapScale,
    scaleFree,
    quantScale,
    instruments,
    devices,
    editor,
    duplicateDevice,
    removeDevice,
    moveDeviceUp,
    moveDeviceDown,
    plugMenu,
    plugManager,
    scan,
    scanPlugins,
    folder,
    browser,
    hideBrowser,
    sampleFolders,
    hideSampleFolders,
    search,
    preview,
    previewStop,
    importOptions,
    activatePlugin,
    deactivatePlugin,
    autoWarpOn,
    autoWarpOff,
    quantizeImportOn,
    quantizeImportOff,
    autoOff,
    autoMenu,
    autoCopy,
    autoCut,
    autoPaste,
    autoDuplicate,
    autoDelete,
    takes,
    takeNew,
    captureTakes,
    comp,
    duplicateTake,
    renameTake,
    readAutomationOn,
    readAutomationOff,
    writeAutomationOn,
    writeAutomationOff,
    paramLane,
    arrange,
    overview,
    returns,
    showIO,
    showSends,
    collapseDetail,
};
enum Requirement {
    needsTrack = 1u << 0,
    needsClip = 1u << 1,
    needsWave = 1u << 2,
    needsMidi = 1u << 3,
    needsNote = 1u << 4,
    needsPlugin = 1u << 5,
    needsAuto = 1u << 6,
    needsTake = 1u << 7,
    needsArrange = 1u << 8,
    needsNotes = 1u << 9
};
struct Entry {
    Id id;
    const char *es, *en, *aliasEs, *aliasEn, *groupEs, *groupEn;
    unsigned required;
    bool dialog;
};
inline constexpr Entry entries[] = {
    {Id::voiceGuide, "guía de voz", "voice commands", "órdenes de voz;ayuda de voz;lista de órdenes", "voice guide;voice help;list commands", "Proyecto", "Project", 0, true},
    {Id::projectMenu, "menú de proyecto", "project menu", "", "", "Proyecto", "Project", 0, true},
    {Id::newProject, "nuevo proyecto", "new project", "crear proyecto;crea un proyecto", "create project", "Proyecto", "Project", 0, false},
    {Id::openProject, "abrir proyecto", "open project", "abre el proyecto", "load project", "Proyecto", "Project", 0, true},
    {Id::saveProject, "guardar proyecto", "save project", "guarda;guardar;guarda el proyecto", "save;save the project", "Proyecto", "Project", 0, true},
    {Id::saveAs, "guardar como", "save as", "guarda como", "save project as", "Proyecto", "Project", 0, true},
    {Id::importMedia, "importar archivo", "import file", "importar audio;importar midi;importar muestra", "import audio;import midi;import sample", "Proyecto", "Project", 0, true},
    {Id::exportAudio, "exportar audio", "export audio", "renderizar wav;exportar wav;exportar mezcla", "render wav;export wav;export mix", "Proyecto", "Project", 0, true},
    {Id::exportMidi, "exportar clip midi", "export midi clip", "exportar midi", "export midi", "Proyecto", "Project", needsMidi, true},
    {Id::mediaHealth, "revisar archivos del proyecto", "check project files", "archivos perdidos", "check missing media", "Proyecto", "Project", 0, true},
    {Id::settings, "ajustes de audio", "audio settings", "configuración de audio;preferencias de audio", "audio preferences", "Proyecto", "Project", 0, true},
    {Id::redo, "rehacer", "redo", "rehaz", "redo edit", "Proyecto", "Project", 0, false},
    {Id::historyPanel, "historial de edición", "undo history", "historial de deshacer", "edit history", "Proyecto", "Project", 0, true},
    {Id::resume, "reanudar reproducción", "resume playback", "reanuda", "resume", "Transporte", "Transport", 0, false},
    {Id::playSelection, "reproducir selección", "play selection", "escuchar selección", "play selected region", "Transporte", "Transport", needsArrange, false},
    {Id::beginning, "ir al inicio", "go to start", "volver al principio;ir al principio", "go to beginning;rewind to start", "Transporte", "Transport", needsArrange, false},
    {Id::loopOn, "activar bucle", "enable loop", "poner en bucle;activa el loop", "turn loop on;enable looping", "Transporte", "Transport", 0, false},
    {Id::loopOff, "desactivar bucle", "disable loop", "quita el loop", "turn loop off;disable looping", "Transporte", "Transport", 0, false},
    {Id::loopSelection, "bucle de selección", "loop selection", "repetir selección", "loop selected region", "Transporte", "Transport", needsArrange, false},
    {Id::halfLoop, "reducir bucle a la mitad", "halve loop length", "acortar bucle", "halve loop", "Transporte", "Transport", 0, false},
    {Id::doubleLoop, "duplicar longitud del bucle", "double loop length", "doblar bucle", "double loop", "Transporte", "Transport", 0, false},
    {Id::previousLoop, "bucle anterior", "previous loop region", "", "", "Transporte", "Transport", 0, false},
    {Id::nextLoop, "bucle siguiente", "next loop region", "", "", "Transporte", "Transport", 0, false},
    {Id::selectLoop, "seleccionar contenido del bucle", "select loop contents", "", "", "Transporte", "Transport", needsArrange, false},
    {Id::metronomeOn, "activar metrónomo", "enable metronome", "activa el metrónomo", "metronome on;click on", "Transporte", "Transport", 0, false},
    {Id::metronomeOff, "desactivar metrónomo", "disable metronome", "quita el metrónomo", "metronome off;click off", "Transporte", "Transport", 0, false},
    {Id::followOn, "activar seguimiento", "enable playhead follow", "seguir reproducción", "follow playback", "Transporte", "Transport", 0, false},
    {Id::followOff, "desactivar seguimiento", "disable playhead follow", "dejar de seguir reproducción", "stop following playback", "Transporte", "Transport", 0, false},
    {Id::addLocator, "añadir localizador", "add locator", "poner marcador;añadir marcador", "add marker;insert locator", "Transporte", "Transport", 0, false},
    {Id::prevLocator, "localizador anterior", "previous locator", "marcador anterior", "previous marker", "Transporte", "Transport", 0, false},
    {Id::nextLocator, "siguiente localizador", "next locator", "siguiente marcador", "next marker", "Transporte", "Transport", 0, false},
    {Id::locators, "menú de localizadores", "locator menu", "", "", "Transporte", "Transport", 0, true},
    {Id::recordingSettings, "ajustes de grabación", "recording settings", "ajustes de punch", "punch settings", "Transporte", "Transport", 0, true},
    {Id::loopStart, "fijar inicio del bucle", "set loop start", "marcar inicio de bucle", "set loop start here", "Transporte", "Transport", needsArrange, false},
    {Id::loopEnd, "fijar fin del bucle", "set loop end", "marcar fin de bucle", "set loop end here", "Transporte", "Transport", needsArrange, false},
    {Id::audioTrack, "crear pista de audio", "create audio track", "añadir pista de audio;nueva pista de audio", "new audio track;add audio track", "Pistas y mezcla", "Tracks and mixer", 0, false},
    {Id::midiTrack, "crear pista midi", "create midi track", "nueva pista midi;añadir pista midi", "new midi track;add midi track", "Pistas y mezcla", "Tracks and mixer", 0, false},
    {Id::returnTrack, "crear retorno", "create return track", "añadir retorno;crear pista de retorno", "add return;new return track", "Pistas y mezcla", "Tracks and mixer", 0, false},
    {Id::bus, "crear bus", "create bus", "añadir bus", "new bus;add bus", "Pistas y mezcla", "Tracks and mixer", 0, false},
    {Id::group, "agrupar pistas", "group tracks", "crear grupo", "group selected tracks", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::ungroup, "desagrupar pistas", "ungroup tracks", "deshacer grupo", "ungroup selected tracks", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::duplicateTrack, "duplicar pista", "duplicate track", "duplica la pista;duplicar canal", "duplicate channel", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::deleteTrack, "eliminar pista seleccionada", "delete selected track", "borrar pista seleccionada", "remove selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::trackRename, "renombrar pista", "rename track", "cambiar nombre de pista", "rename channel", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::upTrack, "seleccionar pista anterior", "select previous track", "pista anterior", "previous track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::downTrack, "seleccionar pista siguiente", "select next track", "siguiente pista", "next track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::master, "seleccionar máster", "select master", "ir al máster;abrir canal máster", "select master channel;go to master", "Pistas y mezcla", "Tracks and mixer", 0, false},
    {Id::moveTrackUp, "subir pista", "move track up", "", "", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::moveTrackDown, "bajar pista", "move track down", "", "", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::armTrack, "armar pista", "arm track", "preparar pista para grabar", "arm selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::disarmTrack, "desarmar pista", "disarm track", "", "", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::freeze, "congelar pista", "freeze track", "", "", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::unfreeze, "descongelar pista", "unfreeze track", "descongela el canal", "thaw track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::flatten, "aplanar pista congelada", "flatten frozen track", "", "", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::bounce, "volcar pista a audio", "bounce track in place", "convertir pista a audio;consolidar pista en audio", "render track in place;convert track to audio", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::bounceNew, "volcar a pista nueva", "bounce to new track", "exportar a nueva pista", "render to new track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::input, "seleccionar entrada", "choose track input", "entrada de pista", "track input", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::output, "seleccionar salida", "choose track output", "routing de salida", "track output", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::sends, "menú de envíos", "send menu", "ajustes de envíos", "send settings", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::trackMenu, "opciones de pista", "track options", "menú de pista", "track menu", "Pistas y mezcla", "Tracks and mixer", needsTrack, true},
    {Id::increaseHeight, "aumentar altura de pista", "increase track height", "estirar altura de pista", "make track taller", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::decreaseHeight, "reducir altura de pista", "decrease track height", "encoger altura de pista", "make track shorter", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::muteTrack, "silenciar pista", "mute track", "silencia el canal", "mute selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::unmuteTrack, "quitar silencio de pista", "unmute track", "reactivar pista", "unmute selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::soloTrack, "activar solo", "solo track", "poner pista en solo", "solo selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::unsoloTrack, "quitar solo", "unsolo track", "desactivar solo", "unsolo selected track", "Pistas y mezcla", "Tracks and mixer", needsTrack, false},
    {Id::copy, "copiar selección", "copy selection", "copiar;copia", "copy", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::cut, "cortar selección", "cut selection", "cortar;corta", "cut", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::paste, "pegar", "paste", "pega", "paste selection", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::duplicate, "duplicar selección", "duplicate selection", "duplicar;duplica", "duplicate", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::erase, "borrar selección", "delete selection", "eliminar selección", "delete selected items", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::selectAll, "seleccionar todo", "select all", "selecciona todo", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::clearSelection, "quitar selección", "clear selection", "deseleccionar todo", "deselect all", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::createClip, "crear clip midi", "create midi clip", "nuevo clip midi;insertar clip midi", "new midi clip;insert midi clip", "Edición y Arrangement", "Editing and Arrangement", needsTrack, false},
    {Id::duplicateClip, "duplicar clip", "duplicate clip", "duplica el clip", "duplicate selected clip", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, false},
    {Id::splitClip, "dividir clip", "split clip", "cortar clip por el cursor", "split selected clip", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, false},
    {Id::consolidate, "consolidar clips", "consolidate clips", "consolidar selección", "consolidate selection", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, false},
    {Id::clipRename, "renombrar clip", "rename clip", "", "", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, true},
    {Id::clipMenu, "opciones de clip", "clip options", "menú de clip", "clip menu", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, true},
    {Id::clipMute, "silenciar clip", "mute clip", "", "mute selected clip", "Edición y Arrangement", "Editing and Arrangement", needsClip, false},
    {Id::clipUnmute, "activar sonido del clip", "unmute clip", "reactivar clip", "unmute selected clip", "Edición y Arrangement", "Editing and Arrangement", needsClip, false},
    {Id::clipLeft, "mover clip a la izquierda", "move clip left", "", "", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, false},
    {Id::clipRight, "mover clip a la derecha", "move clip right", "", "", "Edición y Arrangement", "Editing and Arrangement", needsClip | needsArrange, false},
    {Id::reverse, "invertir audio", "reverse audio", "invertir clip de audio", "reverse audio clip", "Edición y Arrangement", "Editing and Arrangement", needsWave | needsArrange, false},
    {Id::warp, "abrir editor warp", "open warp editor", "editar warp", "edit warp", "Edición y Arrangement", "Editing and Arrangement", needsWave, true},
    {Id::fade, "crear fundido", "create fade", "fundido de selección", "fade selection", "Edición y Arrangement", "Editing and Arrangement", needsWave | needsArrange, false},
    {Id::clearFade, "quitar fundidos", "clear fades", "eliminar fundidos", "remove fades", "Edición y Arrangement", "Editing and Arrangement", needsWave | needsArrange, false},
    {Id::crossfade, "crear fundido cruzado", "crossfade selection", "crear crossfade", "create crossfade", "Edición y Arrangement", "Editing and Arrangement", needsWave | needsArrange, false},
    {Id::audioTools, "herramientas de audio", "audio tools", "procesamiento de audio", "audio processing tools", "Edición y Arrangement", "Editing and Arrangement", needsWave, true},
    {Id::insertTime, "insertar silencio", "insert silence", "insertar tiempo", "insert time", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::duplicateTime, "duplicar tiempo", "duplicate time", "", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::copyTime, "copiar tiempo", "copy time", "", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::pasteTime, "pegar tiempo", "paste time", "", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::cutTime, "cortar tiempo", "cut time", "", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::deleteTime, "eliminar tiempo", "delete time", "borrar tiempo", "", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::drawOn, "activar lápiz", "enable draw mode", "activar dibujo", "draw mode on", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::drawOff, "desactivar lápiz", "disable draw mode", "desactivar dibujo", "draw mode off", "Edición y Arrangement", "Editing and Arrangement", 0, false},
    {Id::grid, "opciones de rejilla", "grid options", "ajustes de rejilla", "grid settings", "Rejilla y navegación", "Grid and navigation", 0, true},
    {Id::finerGrid, "estrechar rejilla", "narrow grid", "rejilla más fina", "finer grid", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::widerGrid, "ampliar rejilla", "widen grid", "rejilla más ancha", "wider grid", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::snapOn, "activar ajuste a rejilla", "enable grid snapping", "activar imán", "snap to grid", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::snapOff, "desactivar ajuste a rejilla", "disable grid snapping", "desactivar imán", "grid snap off", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::tripletOn, "activar tresillos", "enable triplet grid", "rejilla de tresillos", "triplet grid on", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::tripletOff, "desactivar tresillos", "disable triplet grid", "", "triplet grid off", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::gridAuto, "usar rejilla adaptativa", "use adaptive grid", "", "", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::gridFixed, "usar rejilla fija", "use fixed grid", "", "", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::zoomIn, "acercar zoom", "zoom in", "ampliar zoom", "increase zoom", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::zoomOut, "alejar zoom", "zoom out", "reducir zoom", "decrease zoom", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::zoomSelected, "ampliar selección", "zoom to selection", "zoom a la selección", "zoom selection", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::zoomBack, "restaurar zoom", "restore previous zoom", "zoom anterior", "zoom back", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::fitWidth, "ajustar ancho", "fit width", "encajar ancho", "fit arrangement width", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::fitHeight, "ajustar altura", "fit height", "encajar altura", "fit arrangement height", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::fullScreen, "alternar pantalla completa", "toggle full screen", "pantalla completa", "full screen", "Rejilla y navegación", "Grid and navigation", 0, false},
    {Id::piano, "abrir piano roll", "open piano roll", "editor de notas", "open note editor", "Piano roll", "Piano roll", needsMidi, false},
    {Id::quantize, "cuantizar notas", "quantize notes", "cuantiza;cuantizar", "quantize", "Piano roll", "Piano roll", needsMidi | needsNotes, false},
    {Id::quantizeSettings, "ajustes de cuantización", "quantization settings", "", "", "Piano roll", "Piano roll", needsMidi, true},
    {Id::selectNotes, "seleccionar todas las notas", "select all notes", "", "", "Piano roll", "Piano roll", needsMidi | needsNotes, false},
    {Id::duplicateNotes, "duplicar notas", "duplicate notes", "", "", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::splitNotes, "dividir notas", "split notes", "", "chop notes", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::joinNotes, "unir notas", "join notes", "", "merge notes", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::deleteNotes, "borrar notas seleccionadas", "delete selected notes", "eliminar notas seleccionadas", "", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::semitoneUp, "subir un semitono", "transpose up one semitone", "subir nota un semitono", "move notes up one semitone", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::semitoneDown, "bajar un semitono", "transpose down one semitone", "bajar nota un semitono", "move notes down one semitone", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::octaveUp, "subir una octava", "transpose up one octave", "subir notas una octava", "octave up", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::octaveDown, "bajar una octava", "transpose down one octave", "bajar notas una octava", "octave down", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::noteLeft, "adelantar notas", "move notes earlier", "mover notas a la izquierda", "move notes left", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::noteRight, "retrasar notas", "move notes later", "mover notas a la derecha", "move notes right", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::longerNotes, "alargar notas", "lengthen notes", "estirar notas", "extend notes", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::shorterNotes, "acortar notas", "shorten notes", "encoger notas", "", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::velocityUp, "subir velocidad de notas", "increase note velocity", "", "", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::velocityDown, "bajar velocidad de notas", "decrease note velocity", "", "", "Piano roll", "Piano roll", needsNote | needsNotes, false},
    {Id::humanize, "humanizar notas", "humanize notes", "", "", "Piano roll", "Piano roll", needsMidi, true},
    {Id::ramp, "rampa de velocidad", "velocity ramp", "", "", "Piano roll", "Piano roll", needsMidi, true},
    {Id::legato, "ajustar legato", "adjust legato", "", "", "Piano roll", "Piano roll", needsMidi, true},
    {Id::overlaps, "eliminar solapamientos de notas", "remove note overlaps", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::halveNotes, "dividir duración de notas por dos", "halve note lengths", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::doubleNotes, "doblar duración de notas", "double note lengths", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::reverseNotes, "invertir orden de notas", "reverse note order", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::pianoPreviewOn, "activar preescucha de notas", "enable note preview", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::pianoPreviewOff, "desactivar preescucha de notas", "disable note preview", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::pianoMenu, "opciones del piano roll", "piano roll options", "", "", "Piano roll", "Piano roll", needsMidi, true},
    {Id::pianoScale, "menú de escalas", "scale menu", "escalas del piano", "piano scales", "Piano roll", "Piano roll", needsMidi, true},
    {Id::noteFold, "plegar notas", "fold notes", "mostrar notas usadas", "show used notes", "Piano roll", "Piano roll", needsMidi, false},
    {Id::noteUnfold, "desplegar notas", "unfold notes", "mostrar todas las alturas", "show all pitches", "Piano roll", "Piano roll", needsMidi, false},
    {Id::scaleOnly, "mostrar notas de escala", "show scale notes", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::chromatic, "mostrar escala cromática", "show chromatic scale", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::snapScale, "ajustar nuevas notas a la escala", "snap new notes to scale", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::scaleFree, "desactivar ajuste a escala", "disable scale snapping", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::quantScale, "cuantizar alturas a la escala", "quantize pitches to scale", "", "", "Piano roll", "Piano roll", needsMidi, false},
    {Id::instruments, "abrir instrumento del canal", "open track instrument", "abrir sinte del canal", "open channel synth", "Plugins y biblioteca", "Plugins and browser", needsTrack, false},
    {Id::devices, "abrir cadena de efectos", "open device chain", "mostrar plugins del canal", "show track effects", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::editor, "abrir ventana del plugin", "open plugin window", "abrir editor de plugin", "open plugin editor", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::duplicateDevice, "duplicar plugin", "duplicate plugin", "duplicar efecto", "duplicate effect", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::removeDevice, "quitar plugin seleccionado", "remove selected plugin", "eliminar efecto seleccionado", "remove selected effect", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::moveDeviceUp, "mover plugin antes", "move plugin earlier", "adelantar efecto", "move effect up", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::moveDeviceDown, "mover plugin después", "move plugin later", "retrasar efecto", "move effect down", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::plugMenu, "opciones de plugin", "plugin options", "menú del plugin", "plugin menu", "Plugins y biblioteca", "Plugins and browser", needsPlugin, true},
    {Id::plugManager, "gestionar plugins", "manage plugins", "gestor de plugins", "plugin manager", "Plugins y biblioteca", "Plugins and browser", 0, true},
    {Id::scan, "opciones de escaneo", "scan options", "escaneo de plugins", "plugin scan options", "Plugins y biblioteca", "Plugins and browser", 0, true},
    {Id::scanPlugins, "escanear plugins y bibliotecas", "scan plugins and libraries", "buscar plugins y bibliotecas", "scan vst plugins", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::folder, "añadir carpeta de samples", "add sample folder", "añadir carpeta de muestras", "add sample library", "Plugins y biblioteca", "Plugins and browser", 0, true},
    {Id::browser, "mostrar biblioteca", "show browser", "abrir biblioteca", "open library", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::hideBrowser, "ocultar biblioteca", "hide browser", "", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::sampleFolders, "mostrar carpetas de samples", "show sample folders", "mostrar carpetas de muestras", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::hideSampleFolders, "ocultar carpetas de samples", "hide sample folders", "", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::search, "buscar en biblioteca", "search library", "buscar plugin", "search browser", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::preview, "preescuchar selección", "preview selected sample", "preescuchar muestra", "audition sample", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::previewStop, "parar preescucha", "stop sample preview", "detener preescucha", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::importOptions, "opciones de importación", "import settings", "", "", "Plugins y biblioteca", "Plugins and browser", 0, true},
    {Id::activatePlugin, "activar plugin seleccionado", "enable selected plugin", "activar efecto", "enable selected effect", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::deactivatePlugin, "desactivar plugin seleccionado", "bypass selected plugin", "desactivar efecto", "bypass selected effect", "Plugins y biblioteca", "Plugins and browser", needsPlugin, false},
    {Id::autoWarpOn, "adaptar loops importados al tempo", "enable auto warp on import", "activar warp al importar", "warp loops on import", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::autoWarpOff, "desactivar warp al importar", "disable auto warp on import", "", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::quantizeImportOn, "cuantizar al importar", "enable import quantization", "", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::quantizeImportOff, "desactivar cuantización al importar", "disable import quantization", "", "", "Plugins y biblioteca", "Plugins and browser", 0, false},
    {Id::autoOff, "ocultar automatización", "hide automation", "", "", "Automatización y tomas", "Automation and takes", 0, false},
    {Id::autoMenu, "opciones de automatización", "automation options", "menú de automatización", "automation menu", "Automatización y tomas", "Automation and takes", 0, true},
    {Id::autoCopy, "copiar automatización", "copy automation", "", "", "Automatización y tomas", "Automation and takes", needsAuto, false},
    {Id::autoCut, "cortar automatización", "cut automation", "", "", "Automatización y tomas", "Automation and takes", needsAuto, false},
    {Id::autoPaste, "pegar automatización", "paste automation", "", "", "Automatización y tomas", "Automation and takes", needsAuto, false},
    {Id::autoDuplicate, "duplicar automatización", "duplicate automation", "", "", "Automatización y tomas", "Automation and takes", needsAuto, false},
    {Id::autoDelete, "eliminar selección de automatización", "delete automation selection", "", "", "Automatización y tomas", "Automation and takes", needsAuto, false},
    {Id::takes, "alternar vista de tomas", "toggle take lanes", "mostrar u ocultar tomas", "", "Automatización y tomas", "Automation and takes", needsTrack, false},
    {Id::takeNew, "crear carril de toma", "add take lane", "añadir carril de toma", "", "Automatización y tomas", "Automation and takes", needsTrack, false},
    {Id::captureTakes, "capturar tomas", "capture takes", "", "", "Automatización y tomas", "Automation and takes", needsTrack, false},
    {Id::comp, "aplicar toma seleccionada", "comp selected take", "", "", "Automatización y tomas", "Automation and takes", needsTake, false},
    {Id::duplicateTake, "duplicar toma", "duplicate take", "", "", "Automatización y tomas", "Automation and takes", needsTake, false},
    {Id::renameTake, "renombrar toma", "rename take", "", "", "Automatización y tomas", "Automation and takes", needsTake, true},
    {Id::readAutomationOn, "activar lectura de automatización", "enable automation read", "leer automatización", "read automation", "Automatización y tomas", "Automation and takes", 0, false},
    {Id::readAutomationOff, "desactivar lectura de automatización", "disable automation read", "", "", "Automatización y tomas", "Automation and takes", 0, false},
    {Id::writeAutomationOn, "armar escritura de automatización", "arm automation write", "grabar automatización", "enable automation writing", "Automatización y tomas", "Automation and takes", 0, false},
    {Id::writeAutomationOff, "desarmar escritura de automatización", "disarm automation write", "desactivar escritura de automatización", "disable automation writing", "Automatización y tomas", "Automation and takes", 0, false},
    {Id::paramLane, "añadir carril de automatización", "add automation lane", "", "", "Automatización y tomas", "Automation and takes", needsTrack | needsAuto, false},
    {Id::arrange, "ir al arrangement", "focus arrangement", "abrir arreglo", "show arrangement", "Vistas", "Views", 0, false},
    {Id::overview, "alternar vista general", "toggle overview", "", "", "Vistas", "Views", 0, false},
    {Id::returns, "alternar vista de retornos", "toggle return tracks", "", "", "Vistas", "Views", 0, false},
    {Id::showIO, "alternar entradas y salidas", "toggle input and output section", "", "", "Vistas", "Views", 0, false},
    {Id::showSends, "alternar vista de envíos", "toggle sends section", "", "", "Vistas", "Views", 0, false},
    {Id::collapseDetail, "cerrar panel inferior", "close detail view", "ocultar editor inferior", "hide detail panel", "Vistas", "Views", 0, false},
};

// SAPI may return accented text, capital letters, articles or punctuation.
// Keep all meaningful words and require an exact command or registered alias.
inline std::string normalise(std::string_view input) {
    std::string out;
    bool space=false;
    for(std::size_t i=0;i<input.size();++i) {
        unsigned char c=static_cast<unsigned char>(input[i]);
        if(c==0xc3 && i+1<input.size()) {
            switch(static_cast<unsigned char>(input[++i]) | 0x20) {
                case 0xa1: c='a'; break; case 0xa9: c='e'; break;
                case 0xad: c='i'; break; case 0xb3: c='o'; break;
                case 0xba: case 0xbc: c='u'; break; case 0xb1: c='n'; break;
                default: c=' '; break;
            }
        }
        if(c>='A'&&c<='Z')c+='a'-'A';
        if((c>='a'&&c<='z')||(c>='0'&&c<='9')) {
            if(space&&!out.empty())out+=' ';
            space=false; out+=static_cast<char>(c);
        } else space=true;
    }
    return out;
}
inline auto makeIndex(bool english) {
    std::unordered_map<std::string,int> index;
    for(std::size_t i=0;i<std::size(entries);++i) {
        const auto& row=entries[i];
        index.emplace(normalise(english?row.en:row.es),int(i));
        std::string_view aliases=english?row.aliasEn:row.aliasEs;
        while(!aliases.empty()) {
            const auto delim=aliases.find(';');
            index.emplace(normalise(aliases.substr(0,delim)),int(i));
            if(delim==aliases.npos)break;
            aliases.remove_prefix(delim+1);
        }
    }
    return index;
}
inline int lookup(std::string_view phrase,bool english) {
    static const auto spanish=makeIndex(false), englishIndex=makeIndex(true);
    const auto& index=english?englishIndex:spanish;
    auto key=normalise(phrase);
    auto result=index.find(key);
    if(result!=index.end())return result->second;
    if(!english) {
        // Spoken Spanish uses imperatives and often includes an article. Keep
        // substitutions word-bound so unrelated utterances remain unmatched.
        static constexpr std::pair<std::string_view,std::string_view> verbs[]{
            {"abre","abrir"},{"guarda","guardar"},{"crea","crear"},{"anade","anadir"},
            {"activa","activar"},{"desactiva","desactivar"},{"duplica","duplicar"},
            {"selecciona","seleccionar"},{"borra","borrar"},{"elimina","eliminar"},
            {"muestra","mostrar"},{"oculta","ocultar"},{"sube","subir"},{"baja","bajar"},
            {"mueve","mover"},{"congela","congelar"},{"descongela","descongelar"},
            {"exporta","exportar"},{"importa","importar"},{"consolida","consolidar"},
            {"reproduce","reproducir"},{"invierte","invertir"},{"agrupa","agrupar"},
            {"desagrupa","desagrupar"},{"cuantiza","cuantizar"},{"divide","dividir"},
            {"ajusta","ajustar"},{"renombra","renombrar"},{"quita","quitar"}
        };
        auto end=key.find(' ');
        for(const auto& verb:verbs)if(key.substr(0,end)==verb.first) {
            key.replace(0,end,verb.second);
            break;
        }
    }
    result=index.find(key);
    if(result!=index.end())return result->second;
    auto end=key.find(' ');
    if(end!=key.npos) {
        for(auto article:{" el "," la "," los "," las "," una "," un "," the "," a "," an "}) {
            if(key.compare(end,std::char_traits<char>::length(article),article)==0) {
                auto stripped=key;
                stripped.erase(end,std::char_traits<char>::length(article)-1);
                result=index.find(stripped);
                if(result!=index.end())return result->second;
            }
        }
    }
    return -1;
}
inline std::string guide(bool english) {
    std::string result,group;
    for(const auto& entry:entries) {
        const auto section=english?entry.groupEn:entry.groupEs;
        if(group!=section){if(!result.empty())result+="\n";group=section;result+=group+"\n";}
        result+=english?entry.en:entry.es;
        if(entry.dialog)result+=english?" (dialog)":" (diálogo)";
        result+="\n";
    }
    return result;
}
} // namespace pvlseVoice::catalog
