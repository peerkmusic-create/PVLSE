# PVLSE 1.5.3 para Windows x64

Actualización del motor de PVLSE 1.5. Guarda el proyecto, cierra PVLSE y ejecuta PVLSE_1.5.3_Actualizacion.exe. La actualización comprueba la huella de la versión anterior y sustituye únicamente PVLSE.exe. No instala los bancos ni los plugins de la distribución completa.

Si no detecta una versión compatible, instala antes [PVLSE 1.5](https://peerkmusic-create.github.io/PVLSE/#descargas). Si tu antivirus muestra una alerta, detén la instalación. No ejecutes el actualizador retirado 1.5.1. La actualización 1.5.3 no analiza ni desinfecta el equipo.

## Cambios

- Zoom de Arrangement de hasta 131.072 píxeles por negra, con Ctrl y rueda anclados al puntero. Alt ajusta a muestras cuando la rejilla está activa.
- Límites de clips visibles tras dibujar selecciones y automatizaciones. Envíos y botón de añadir retorno junto a Main.
- Cortes, duplicación y consolidación con control de los restos de menos de media muestra.
- Reinicio de la interpolación tras saltos de reproducción. En loops rítmicos con cuantización automática y cambios moderados de tempo, el ajuste de los transitorios y del tempo se hace en una sola pasada. Se conserva el audio original en los medios del proyecto.

## Compilación y pruebas

El código parte de las fuentes reconstruidas del motor 1.5 de la rama codigo-1.5.2. La implementación de estos cambios es nueva. El archivo .github/workflows/windows153.yml contiene los comandos reproducibles para MinGW-w64, CMake, JUCE, Rust 1.90.0 y el empaquetado con Inno Setup 6 en Windows. El instalador comprueba la huella del motor y requiere acceso de escritura a la instalación. No incluye una firma digital de editor.

Para las pruebas de dibujo y de MIDI usa Python 3, g++ con C++20 y `python3 QA/regression.py`. En Windows establece PVLSE_QA_153=1 y ejecuta el motor con `--qa-headless C:\Temp\PVLSE153` en un perfil de pruebas. Los resultados se guardan en validation.txt. El proceso de distribución comprueba el rechazo de un ejecutable desconocido, la actualización desde 1.5, la reinstalación y el análisis del motor y del instalador con Microsoft Defender y ClamAV.

Consulta PVLSE/LICENSE.txt, PVLSE/THIRD_PARTY.md y PVLSE/Licenses para las licencias y atribuciones.
