# PVLSE 1.5.2 · Código fuente

La versión 1.5.2 de Windows reúne el **motor 1.5** y el **parche de reparación 1.5.2**. El DAW muestra 1.5. El parche se ejecuta por separado y conserva o restaura el motor oficial. Esta distribución de fuentes incluye ambos proyectos, sin instaladores ni ejecutables.

[Descargas oficiales](https://peerkmusic-create.github.io/PVLSE/#descargas) · [Versión 1.5.2](https://github.com/peerkmusic-create/PVLSE/releases/tag/v1.5.2) · [Código del reparador publicado originalmente](https://github.com/peerkmusic-create/PVLSE/tree/2f11333a8dcba8d5e089fe8e46ddc8c13d079a42/seguridad/1.5.2)

## Origen del código

El código del motor 1.5 es una **reconstrucción a partir de las fuentes 1.4**. Al comparar los dos motores distribuidos, de 40.606.720 bytes cada uno, cambiaban diez bytes en cuatro textos de versión. La sección de código ejecutable coincidía. La reconstrucción actualiza esos cuatro textos en `Source/Main.cpp` y `Source/SessionDiagnostics.h`, dentro de `PVLSE`. También se ha actualizado la versión del proyecto CMake a 1.5.0, se ha activado por defecto la compilación sin bancos externos y se ha seleccionado Rust 1.90.0.

Esta comparación se hizo entre los binarios originales. No se ha comprobado que una recompilación genere un ejecutable idéntico. Los cambios de audio, zoom y separadores del actualizador retirado 1.5.1 quedan fuera de la versión 1.5.2.

| Componente de referencia | SHA-256 |
| --- | --- |
| Motor incluido con las fuentes 1.4 | `e05bccb0312d275c1bdf344f2feb774b196129ae7ac9ad85e7e1d53a201f68c9` |
| Motor 1.5 incluido en la reparación 1.5.2 | `7563efaf45eea453f80e8896da11ff3ded3880fd5f2ca7a1777252ab64e25c63` |
| Sección de código de ambos motores | `d886ab19a4e17320a7b57db9913eb1a45a34c8920836ec9f869ac96f921dad22` |

Los siete archivos de `seguridad/1.5.2` corresponden al código y la documentación publicados con el parche. Incluyen la interfaz de Windows, la reparación, las pruebas y el script de compilación. El reparador comprueba la huella exacta del motor oficial, por lo que un motor recompilado localmente debe mantenerse en una carpeta independiente.

## Compilar el motor en Windows x64

Extrae el ZIP en una ruta corta. Instala Visual Studio 2022 con Desarrollo para el escritorio con C++, el SDK de Windows, CMake 3.22 o posterior y Rust con rustup. En PowerShell, abre la carpeta que contiene este documento y ejecuta los comandos siguientes.

```powershell
rustup toolchain install 1.90.0-x86_64-pc-windows-msvc --profile minimal
cmake -S PVLSE -B build -G "Visual Studio 17 2022" -A x64 -DPVLSE_UPDATE_ONLY=ON
cmake --build build --config Release --target PVLSE --parallel 2
```

El destino del motor es `build/PVLSE_artefacts/Release/PVLSE.exe`. La compilación incluye el monitor de recuperación. El motor de Circuit 338 se compila con Cargo y dependencias locales. Consulta `PVLSE/Packaging/mingw-toolchain.cmake` para la configuración de compilación cruzada con MinGW-w64.

Este proyecto compila el motor. Los bancos de sonido, presets de distribución, paquetes externos de voces, modelos, codificadores y plugins independientes se distribuyen por separado. Algunas funciones requieren los recursos instalados con la versión completa. Los avisos históricos de dependencias describen también componentes de ese instalador.

## macOS experimental · Apple Silicon

La aplicación incluye el motor 1.5.0. El reparador 1.5.2 y el monitor externo de recuperación son específicos de Windows. Usa copias de tus proyectos durante las pruebas.

Abre Terminal en la raíz del repositorio desde una sesión nativa ARM64 con las herramientas de Xcode, Python 3 y rustup instalados. CMake 3.22 o posterior y Ninja son obligatorios. La prueba de exportación requiere LAME de Homebrew. Para compilar solo la aplicación puedes omitir LAME y ejecutar `./build-macos.sh` sin argumentos.

```sh
brew install cmake ninja lame
rustup toolchain install 1.90.0 --profile minimal
export RUSTUP_TOOLCHAIN=1.90.0
shasum -a 256 -c --quiet SHA256SUMS
python3 QA/regression.py
./build-macos.sh --test
./package-macos.sh
```

Sin la variable `RUSTUP_TOOLCHAIN`, el script usa Rust estable (mínimo 1.90). Ajusta `CMAKE_BUILD_PARALLEL_LEVEL` si necesitas limitar los cuatro trabajos simultáneos. La app queda en `build-arm64/PVLSE_artefacts/Release/PVLSE.app`. El segundo script monta y comprueba la imagen, después guarda el DMG y su huella SHA-256 en `build-arm64/`. Abre el DMG y arrastra PVLSE a Aplicaciones. La firma local no incluye certificado Developer ID ni notarización de Apple.

- **Compatibilidad.** El objetivo de compilación del motor es macOS 13. El mínimo del codificador MP3 depende de las versiones instaladas de LAME y mpg123. Consulta `vtool -show-build` para cada binario antes de distribuir. Los bancos externos, el reconocimiento de voz de Windows y el entorno de separación de stems no se empaquetan.
- **Pruebas.** La opción `--test` compila el VST3 Automation Probe sin instalarlo. Los informes de Circuit 338, exportación y transporte quedan en `build-arm64/qa.*/`, con preferencias independientes. El transporte usa bloques simulados a 48 kHz. Antes de publicar, comprueba en un Mac de destino la entrada de micrófono, la salida de audio, MIDI, los plugins de terceros y la reapertura de una copia de una sesión.
- **JUCE.** El cambio local de `createNSWindowSnapshot` en `juce_Windowing_mac.mm` captura la vista de contenido con AppKit. Evita la API retirada en el SDK de macOS 15 y excluye el marco de la ventana. Revisa este cambio al actualizar JUCE.

## Compilar el parche 1.5.2

Se necesitan Windows x64, .NET Framework 4.8, PowerShell, curl.exe y 7-Zip en su ruta predeterminada. El script descarga el instalador oficial 1.5 de unos 916 MiB, comprueba su SHA-256 y extrae el motor como datos sin ejecutar el instalador. Compila el reparador y las pruebas, verifica el motor y genera el paquete de reparación en una carpeta temporal nueva. Reserva espacio para la descarga y la extracción.

```powershell
$env:RUNNER_TEMP = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $env:RUNNER_TEMP | Out-Null
& .\seguridad\1.5.2\windows.ps1
Join-Path $env:RUNNER_TEMP 'pvlse152\PVLSE_1.5.2.zip'
```

Consulta `seguridad/1.5.2/LEEME.txt` antes de usar la reparación. Las pruebas del flujo de reparación simulan el antivirus. La reparación real requiere Microsoft Defender activo y actualizado. No ejecutes el actualizador 1.5.1.

## Pruebas y verificación

En Linux con Python 3 y g++ compatible con C++20, ejecuta desde la raíz de la extracción los comandos siguientes.

```sh
sha256sum --quiet -c SHA256SUMS
python3 QA/regression.py
```

Las pruebas cubren la asignación MIDI, el redibujado parcial y las combinaciones de zoom y desplazamiento. El manifiesto comprueba todos los archivos del ZIP salvo el propio manifiesto. La página de descarga publica la huella del ZIP completo.

## Licencias

Consulta `PVLSE/LICENSE.txt`, `PVLSE/THIRD_PARTY.md`, `PVLSE/Licenses` y los avisos que acompañan a cada dependencia.
