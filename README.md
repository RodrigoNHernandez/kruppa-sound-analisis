# Kruppa Sound Analisis

Plugin VST3 de analisis y referencia de audio para Windows, inspirado en el flujo de trabajo de Metric AB.
Se coloca al final del bus master: el audio pasa sin modificarse y el plugin mide.

> Estado: **Hito 1** (motor de loudness y picos + interfaz minima). Uso personal por ahora.

## Funciones

Hito 1 (incluido):
- Loudness segun ITU-R BS.1770-4 / EBU R128: Momentary, Short-term, Integrated (gating -70 / -10 LU) y LRA.
- Sample Peak y True Peak (sobremuestreo 4x), RMS y PLR.
- Maximos de Momentary y Short-term, boton Reset.
- Pruebas automaticas con senales equivalentes a EBU Tech 3341 / 3342.

Hoja de ruta:
1. Reproductor de **2 referencias** (A/B sin clics, cue/loop, igualacion de volumen por LUFS). Formatos: WAV, MP3, AIFF, FLAC.
2. Espectro (Plot, Octave, 3rd Octave, Critical, Multi), vistas Single / Dual / Layered y filtros de banda.
3. Stereo Image, Correlation, escucha Mid / Side / L / R y compensacion de latencia.
4. Interfaz final redimensionable e instalador para Windows.

## Requisitos (Windows)

- Visual Studio 2022 con la carga de trabajo **Desarrollo para el escritorio con C++**
- CMake 3.22 o superior
- Git

## Compilar el plugin

```powershell
git clone https://github.com/RodrigoNHernandez/kruppa-sound-analisis.git
cd kruppa-sound-analisis
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

La primera vez CMake descarga JUCE automaticamente (tarda unos minutos).
El VST3 queda en `build\KruppaSoundAnalisis_artefacts\Release\VST3\`. Copia la carpeta
`Kruppa Sound Analisis.vst3` a `C:\Program Files\Common Files\VST3\` y reescanea los plugins en tu DAW.

Para que CMake lo copie solo (hay que abrir la terminal como administrador):

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 -DKSA_COPY_AFTER_BUILD=ON
```

## Ejecutar solo las pruebas (sin JUCE)

```powershell
cmake -B build-tests -G "Visual Studio 17 2022" -A x64 -DKSA_BUILD_PLUGIN=OFF
cmake --build build-tests --config Release
.\build-tests\Release\ksa_tests.exe
```

## Estructura

```
Source/
  Analysis/        Motor de analisis (C++ estandar, sin JUCE, probado con ksa_tests)
    KWeighting.h   Filtro K-weighting BS.1770
    TruePeak.h     True Peak 4x
    LoudnessMeter.h
  PluginProcessor.*  Procesador de audio (transparente)
  PluginEditor.*     Interfaz
Tests/             Pruebas del motor
```

## Licencia

GNU AGPL v3 (ver `LICENSE`), compatible con la licencia AGPLv3 de JUCE.
Si el plugin se distribuye de forma comercial con codigo cerrado hay que revisar las
condiciones de licencia de JUCE.
