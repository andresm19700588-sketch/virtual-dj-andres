# ANDRES evolutionz DJ PRO — v0.1
MIX • CREATE • EVOLVE

## Arquitectura
| Capa | Tecnología | Comunicación |
|---|---|---|
| Interfaz | C++ / JUCE | llama al motor mediante métodos seguros entre hilos |
| Motor de audio | C++ / JUCE, ASIO o WASAPI | hilo de audio en tiempo real, sin acceso a disco |
| Biblioteca | SQLite | hilo de trabajo |
| Análisis e IA | proceso Python aparte | JSON por tubería local; resultados en SQLite |
| MIDI | juce::MidiInput + mapas JSON | mensajes hacia la interfaz y el motor |

Python nunca corre en el hilo de audio. En la v0.1 la interfaz y el motor comparten
Main.cpp; se separan en Source/engine y Source/ui al empezar la Fase 2.

## Instalar y compilar (Windows)
Requisitos: Visual Studio 2022 (C++ de escritorio), CMake 3.22+, Git.

    cmake -B build
    cmake --build build --config Release
    ctest --test-dir build -C Release

Instalador: abrir installer/setup.iss con Inno Setup 6 y pulsar Compile.
Sin Visual Studio: subir la carpeta a un repositorio de GitHub; la acción "windows"
genera el instalador y lo deja en Artifacts.

## Funciona en v0.1
Carga de MP3/WAV/FLAC/AIFF, dos decks simultáneos, Play/Pause, Cue, tempo ±8 %
(cambia también el tono), EQ de 3 bandas, volumen, crossfader, master, waveform,
jog giratorio (solo visual, sin scratch), selector de dispositivo de audio.

## Pendiente
- Fase 2: Sync, BPM, Key Lock, hot cues, loops, beat jump, scratch, separar motor.
- Fase 3: gain, filtros, VU, auriculares, efectos, 16 pads.
- Fases 4–7: biblioteca, IA, Auto DJ, MIDI (Inpulse 500 sin probar).
- Fase 8: pruebas de latencia y estabilidad.
- Stems requiere un modelo de separación; se evaluará aparte.

## Pruebas
Automática: tests/mix_test.cpp (crossfader y cálculo de sync).
Manual: cargar una pista en cada deck, reproducir ambas, mover crossfader, EQ y tempo.

## Licencia
JUCE es AGPLv3 o comercial: revisa sus condiciones antes de distribuir el programa.
