# Dependencias

- Tracktion Engine 3.2.0, GPL-3.0-or-later / comercial: https://github.com/Tracktion/tracktion_engine
- JUCE 7.0.12, opción GPL-3.0: https://github.com/juce-framework/JUCE
- ASIO SDK, opción GPL-3.0; licencia incluida en third_party/asio.
- VST3 SDK incluido en JUCE. Los dispositivos originales conservan sus avisos.
- zstd decompressor para Peerk WAVE y fuentes tipográficas según avisos originales.

Adaptaciones locales: Windows.h a windows.h; captura SEH de escáner restringida a MSVC; nombres de notas externos desactivados para API JUCE 7; inclusión float.h en utilidades Windows; pthread_gethandle para prioridad de hilos MinGW; Windows Media no disponible en MinGW; argumentos de fuentes JUCE 8 convertidos a JUCE 7. La detección de ASIO se activa sólo en la unidad de backend de audio.

El lector ADG es una implementación independiente. Se consultaron la documentación pública de Ableton y ejemplos públicos del formato:
https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
https://github.com/ben-juodvalkis/Ableton-Device-Creator
https://github.com/SatyrDiamond/DawVert
No se incorporan muestras ni dispositivos propietarios de Ableton. Las pruebas distribuidas son fixtures sintéticos propios.

JUCE Linux: alternativa IPC mediante pipe cuando socketpair no está disponible. No afecta al ejecutable Windows.

El bucle de mensajes Linux usa una lista local de callbacks por despacho para soportar bucles modales anidados sin invalidar el despacho exterior. Este cambio evita un bloqueo de cierre observado en las pruebas de detección.

SoundCraft v0.20.1, commit a52bbdccbe15342f44e0de1906bf71a621e7a68f: https://github.com/storytold/soundcraft . Licencia MIT elegida de su oferta MIT OR Apache-2.0. Adaptaciones C++ de offline DSP, MIDI, medición, localizadores y revisión de medios. Los originales y avisos están en third_party/SoundCraft; la licencia se distribuye en Licenses/SoundCraft-MIT.txt. Consulta Docs/SoundCraft_Integracion_0.3.0.md para trazabilidad.


rncbc/qtractor, commit fc612cdfae2e61f8da03e3f060383c1c0f35d21d: https://github.com/rncbc/qtractor . Tablas de escalas/acordes adaptadas en Source/MusicTables.h; originales y avisos en third_party/MusicTables/qtractor. GPL-2.0-or-later; se conserva el aviso de copyright original.

LMMS/lmms, commit 6b00eab040d8d51320cbaab32f54f7584b5cfe00: https://github.com/LMMS/lmms . Tablas de escalas/acordes adaptadas en Source/MusicTables.h; originales y avisos en third_party/MusicTables/lmms. GPL-2.0-or-later; se conserva el aviso de copyright original.

OpenDaw, commit 43f6f378dafe8f137f28049d19655207a4109adf: https://github.com/glenwrhodes/OpenDaw . Referencia del flujo de render, Freeze y tomas/comping. Originales y GPL-3.0 conservados en third_party/OpenDaw; adaptaciones documentadas en ADAPTATION.md. La interfaz Qt no se enlaza.

Rubber Band Library 4.0.0, commit 1d95888bec3ae0a17c0c4af791810d5a63f6bc35: https://github.com/breakfastquay/rubberband . GPL-2.0-or-later (opción GPL-3.0 para esta distribución). Código completo sin modificaciones en third_party/RubberBand; licencia en Licenses/RubberBand-GPL.txt. Se compila RubberBandSingle.cpp con FFT/resampling internos. Source/WarpRender.cpp aplica el mapa offline completo y, en modo percusivo, protege un pequeño fragmento original alrededor de cada marcador con bordes coseno.

Warp Tracktion: tracktion_WarpTimeRenderJob.h pasa los marcadores y el archivo de origen al render Rubber Band; el modo forma parte del hash de caché y de las notificaciones de cambio. Un fallo no se sustituye silenciosamente por una copia sin Warp. AudioClipBase/WaveAudioClip mantienen sus avisos originales. Tests/RenderWarpTests.h y WarpDSPTests.h verifican audio y posiciones de ataques.


## Exportación de audio · 0.5.9

SoX Resampler 0.1.3 se integra en `third_party/soxr` para convertir archivos a una frecuencia inferior a la de procesado. SoXR conserva sus avisos de licencia en el árbol fuente, `Licenses/SoXR.txt` y `Licenses/SoXR-LGPL.txt`.

El instalador distribuye LAME 3.100 como ejecutable independiente. Las fuentes originales están en `third_party/LAME/lame-3.100.tar.gz` y la licencia en `Licenses/LAME.txt`. `Packaging/build_lame.sh` construye la herramienta. En MinGW aplica `Packaging/lame-windows-utf8.patch` para abrir archivos con nombres Unicode.

Las adaptaciones de Tracktion para esta versión están en WaveNode, SpeedRampWaveNode, Renderer y NodeRenderContext. Abarcan inicialización de canales antes de que aparezca un proxy, posición de lectura de bloques con latencia y prerrodaje de un ciclo completo al exportar un loop.

## Peerk Circuit 338

OpenRB-338, Copyright (C) 2026 the OpenRB-338 authors. GPL-3.0-only. https://github.com/pingw33n/OpenRB-338/tree/0015d5041f2a2426b1b9e37b94f3920788b7ed2c
Se incluyen los fuentes de orb-engine y rbs en third_party/OpenRB338. Se adaptaron los manifiestos para compilar sin red. El motor y el lector de canciones se comparten entre el nativo y el VST3. libm 0.2.16 y sus avisos se incluyen en el mismo árbol. El panel, el kit sintetizado y el puente con el DAW están en Source/Instruments/Circuit338.

## Voxengo SPAN

Integración opcional del VST3 instalado por el usuario. Copyright 2004–2026 Aleksey Vaneev. PVLSE no contiene archivos de Voxengo. El instalador original y su licencia se obtienen directamente de https://www.voxengo.com/product/span/.

## Peerk Kick Builder 2.2

Integración nativa desde el código de Peerk. El banco de fábrica se carga desde Peerk_Kick_Builder_22.bank. Los avisos de JUCE y de las tipografías están en Source/Instruments/Builder y Licenses/KickBuilder.
