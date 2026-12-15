# MoogBass

## Compilar en tu compu
Necesitás CMake, Git y Visual Studio 2022 ("Desarrollo para el escritorio con C++") en Windows, o Xcode en Mac.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

El plugin queda en build/MoogBass_artefacts/Release/VST3/.
Copiá MoogBass.vst3 a C:\Program Files\Common Files\VST3 (Windows) o ~/Library/Audio/Plug-Ins/VST3 (Mac).

## Sin instalar nada (GitHub)
Subí el contenido de esta carpeta (incluida .github, que es oculta) a un repositorio.
En la pestaña Actions esperá a que termine "build" y descargá el archivo de tu sistema.

## Sonidos para probar (bajá el volumen antes)
- Bajo clásico: valores iniciales.
- Autooscilación: Resonancia 1.1, Osc 1/2/3 en 0, Drone On, mové Cutoff.
- Feedback: Feedback 0.8, mové Tono FB.
- Viento/ruido: Ruido 0.8, Osc en 0, Resonancia 0.9, LFO Filtro 2, LFO Hz 0.2.
