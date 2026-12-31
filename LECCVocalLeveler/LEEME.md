# LECC Vocal Leveler (VST3)

## Compilar (Windows, Visual Studio 2022 con "Desarrollo de escritorio con C++")
**Con Projucer (JUCE 8):** abre `LECCVocalLeveler.jucer`, revisa la ruta global de módulos,
"Save and Open in IDE", elige Release y compila el objetivo VST3.

**Con CMake (descarga JUCE solo; requiere Git e internet):**

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

## FL Studio
Copia la carpeta `LECC Vocal Leveler.vst3` a `C:\Program Files\Common Files\VST3`,
luego Options > Manage plugins > Find installed plugins. Ponlo en el canal de la voz.

## Uso
- APRENDER 1a VOCAL (activo al inicio): la primera vocal fija el RMS Objetivo y se apaga solo.
  Para usar -15 fijo, desactívalo antes de reproducir. Actívalo otra vez para reaprender.
- Sensibilidad: súbela si no detecta voces suaves; bájala si reacciona al ruido.
- Velocidad: 1 = attack 10 ms / release 200 ms.
- GR muestra la ganancia aplicada (+ sube, - baja).

## Notas
- Latencia de 130 ms (medir antes de corregir). FL la compensa en la mezcla;
  no es apto para monitorear en vivo.
- Cada vocal nueva recibe su ganancia en unos 10 ms, antes de que suene; el release de
  200 ms actúa dentro de la vocal y al volver a 0 dB.
- Corrección máxima: +/-18 dB. La detección es por energía y banda vocal, no reconoce fonemas:
  en frases ligadas sin caída de volumen actúa la corrección continua.
- Ponlo después de la limpieza de ruido y antes de reverb/delay.
- Prueba del motor sin JUCE: `g++ -std=c++17 Tests/test.cpp -o test && ./test`
