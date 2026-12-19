# Peerk Kick Builder 2.2

## Escuchar y generar

En Banco WAV selecciona un estilo y un número. **Escuchar original** dispara ese WAV. **Generar desde este kick** lo selecciona como referencia fija, abre el generador y dispara una variación sintetizada. **A / Original** y **B / Generado** permiten alternar las dos escuchas. Con **Referencia fija** activado, cada pulsación de **Generar** cambia la semilla y mantiene el kick elegido. **Variación** ajusta cuánto cambia el sonido, desde la resíntesis base hasta la variante completa. Su posición inicial es el 22 %. Puedes reasignar cualquiera de las ocho macros con el botón derecho.

En **Copia**, arrastra un WAV mono o estéreo de hasta doce segundos. **Ajuste neutro** y **Exportar copia** reconstruyen su audio a la frecuencia original. **Generar afín** analiza directamente esa referencia y permite variar los componentes espectrales del sonido. La sesión guarda los datos del análisis.

**Osc. libre** abre el sintetizador de osciladores de Peerk Kick Engine. Generar crea un patch a partir de los perfiles armónicos del estilo y una semilla nueva. **Resíntesis** vuelve al modo por referencia. Los veinte presets de síntesis siguen en Presets.

En **Capas / FX** puedes editar las doce capas, los retornos de rumble, la mezcla y el rack. Las ruletas admiten arrastre vertical, rueda y edición numérica. Las secciones del generador permiten editar las cinco capas, las envolventes, el EQ, la distorsión, la dinámica y el rumble.

## Sonido

La resíntesis por referencia utiliza ventanas solapadas de 1024 muestras con 512 muestras de salto. Conserva amplitud y fase de hasta 240 componentes sinusoidales por ventana y canal mid/side. La variante modifica magnitudes y fases según la semilla y la distribución de energía de otro perfil del estilo. Para una referencia externa utiliza su propio espectro. Al generar prepara el sonido mediante transformadas inversas y solapamiento. Las bandas complementarias de subgrave, cuerpo, punch, click y textura alimentan el motor de voz y el procesado. La resíntesis base es una aproximación. La copia exacta de audio usa el modo Copia. El banco integrado incluye 1546 WAV con identificadores anónimos.

La edición utiliza el mismo identificador VST3 que las versiones anteriores. Cierra el DAW y conserva la copia anterior fuera de las carpetas de escaneo al sustituirla.

## Compilación

Se incluye JUCE 7.0.12. Requiere C++17 y CMake 3.22 o posterior. El siguiente comando extrae el banco integrado de la distribución binaria.

    python tools/extract_factory.py RUTA/Peerk_Kick_Builder_2_2.vst3
    cmake -S . -B build-local -A x64
    cmake --build build-local --config Release --parallel

En sistemas sin el generador de Visual Studio, omite -A x64. El analizador de fábrica está en tools/spectral_bank.py y el analizador para WAV importados en src/SpectralBank.h. Las pruebas, sus resultados y las licencias acompañan al código.
