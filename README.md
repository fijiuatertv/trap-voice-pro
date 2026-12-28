# TRAP VOICE PRO (v0.1.0, Fase 1)

## Qué hace esta versión
Volumen de entrada y salida, protector de clipping, bypass sin clicks, medidores,
guardado del estado en el proyecto y automatización. **Todavía no tiene autotune ni efectos.**

## Arquitectura

    FL Studio -> PluginProcessor -> VocalChain -> salida
                                    |- GainStage (entrada)
                                    |- (autotune, Fase 3; efectos, Fase 4)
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
- Con todo a 0 dB la voz debe sonar igual que sin el plugin.
- Mueve ENTRADA y SALIDA: sin clicks y con los medidores respondiendo.
- Guarda el proyecto, ciérralo y ábrelo: los valores deben mantenerse.
- Para grabar usa un driver ASIO (el de tu interfaz) con un buffer de 128 muestras o menos.

## Licencias
JUCE se usa bajo AGPLv3 o licencia comercial (hay un nivel gratuito con límite de ingresos).
Antes de vender o distribuir el plugin, revisa https://juce.com
