# TRAP VOICE PRO (v0.2.0, Fases 1-3)

## Qué hace esta versión
Autotune real (detección YIN y resíntesis PSOLA), escalas y notas manuales, detección de
tonalidad, Dry/Wet, entrada/salida, protector de clipping y bypass. **Sin efectos todavía.**

## Cómo usar el autotune
1. Inserta el plugin en la pista de la voz y elige **Tipo de voz** (Grave, Media o Aguda).
2. Pon la **Tonalidad** y **Escala** de la base. Si no las sabes, canta unos segundos y pulsa
   **Usar tonalidad detectada** (compruébala de oído: puede confundirla con su relativa).
3. Pulsa **Hard Tune** (efecto trap) o **Natural** (voz melódica) y ajusta a gusto.
4. **Velocidad** baja = más robótico. **Flex** deja libres los bends. **Humanizar** relaja
   las notas largas. **Vibrato** al 100% lo aplana.

Latencia aproximada: Aguda 14 ms, Media 20 ms, Grave 29 ms. Si la nota más grave que cantas
queda por debajo del rango (Media: 100 Hz; Aguda: 150 Hz), elige un rango más grave.

## Arquitectura

    FL Studio -> PluginProcessor -> VocalChain -> salida
                                    |- GainStage (entrada)
                                    |- AutoTune (efectos, Fase 4)
                                    |- GainStage (salida)
                                    '- SafetyClipper

| Archivo | Función |
|---|---|
| `CMakeLists.txt` | Proyecto JUCE (sustituye a Projucer); descarga JUCE 9.0.7 |
| `Source/PluginProcessor.*` | Conexión con el host, canales, estado |
| `Source/Parameters.*` | Parámetros visibles en FL Studio |
| `Source/dsp/AudioModule.h` | Contrato que cumple cada módulo |
| `Source/dsp/VocalChain.h` | Orden de la cadena, bypass y latencia |
| `Source/PluginEditor.*` | Interfaz provisional |
| `Tests/TestMain.cpp` | Pruebas automáticas |

Para añadir un efecto: crear una clase que herede de `AudioModule`, añadirla a
`VocalChain::modules()` y declarar sus parámetros.

## Conseguir el VST3 de Windows

### Opción A: compilar en la nube con GitHub (sin instalar nada de desarrollo)
1. Crea una cuenta en github.com y un repositorio nuevo.
2. Sube el contenido de esta carpeta con GitHub Desktop (incluida `.github`).
3. Pestaña **Actions** > "Compilar VST3 (Windows)". Se lanza solo al subir.
4. Si termina en verde, descarga el artefacto `TRAP-VOICE-PRO-Windows-VST3`.
   Si sale en rojo, copia el error y envíamelo.

### Opción B: compilar en tu PC
1. Instala **Visual Studio 2022 Community** con la carga "Desarrollo para el escritorio con C++".
2. Instala **Git** (git-scm.com).
3. Abre "Developer PowerShell for VS 2022" en esta carpeta y ejecuta:

       cmake -B build -A x64
       cmake --build build --config Release
       ctest --test-dir build -C Release --output-on-failure

4. El plugin queda en `build\TrapVoicePro_artefacts\Release\VST3\`.

## Instalar en FL Studio 2025
1. Cierra FL Studio.
2. Copia la carpeta completa `TRAP VOICE PRO.vst3` en `C:\Program Files\Common Files\VST3\`.
3. Abre FL Studio: Options > Manage plugins > **Find installed plugins**.
4. En el mixer, elige la pista de la voz y añade TRAP VOICE PRO en un slot.

## Prueba rápida en FL Studio
- Con el autotune apagado y todo a 0 dB la voz debe sonar igual que sin el plugin.
- Mueve ENTRADA y SALIDA: sin clicks y con los medidores respondiendo.
- Guarda el proyecto, ciérralo y ábrelo: los valores deben mantenerse.
- Para grabar usa un driver ASIO (el de tu interfaz) con un buffer de 128 muestras o menos.

## Licencias
JUCE se usa bajo AGPLv3 o licencia comercial (hay un nivel gratuito con límite de ingresos).
Antes de vender o distribuir el plugin, revisa https://juce.com
