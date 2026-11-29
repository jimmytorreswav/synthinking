# Synthinking

**Synthinking** es un plugin de audio que convierte en tiempo real un bajo, una guitarra o la voz (señal de micro o de línea) en un **sintetizador lead monofónico**. Incluye efectos modernos y 1000 presets, y trae un **asistente de IA (Claude)** integrado que cambia parámetros y busca presets cuando se lo pides en lenguaje natural.

- Formatos: **VST3** y **AU** (macOS), **VST3** (Windows) y aplicación **Standalone** para tocar en directo.
- Código: C++17 con [JUCE 8](https://juce.com), compilado con CMake.

---

## Qué hace

```
Entrada (bajo / guitarra / voz)
  └─► Tracker: gate, dinámica, detección de ataques, tono YIN (diezmado a 12 kHz + mediana anti-octavas)
        └─► Hard Tune (escala + tónica) ─► Synth mono estéreo
              Osc 1 con unison hasta 7 voces (supersaw) · Osc 2 + ring mod · sub · ruido
              Filtro ladder ZDF (LP24/LP12/BP/HP) con drive · env de filtro · env de amp · LFO
                    └─► FX: Vocoder (16 bandas, formant shift) ─► Formantes (A-E-I-O-U + shift)
                        ─► Distorsión (Soft/Hard/Fold/Tube/Rectify, oversampling 2x, auto-gain)
                        ─► Bitcrusher ─► Chorus ─► Delay (sync, ping-pong) ─► Reverb
                              └─► Mezcla dry/synth ─► limitador suave de seguridad
```

- **Dinámica expresiva:** tu forma de tocar controla el volumen (`Dynamics`) y la apertura del filtro (`Dyn > Cutoff`).
- **Re-disparo inteligente:** cada púa o sílaba nueva redispara las envolventes. Con `Legato` desactivado, también lo hace cada cambio de nota.
- **Vocoder:** tu voz o tu instrumento articula el synth. `Formant Shift` hace la voz más grande o más pequeña.
- **Hard Tune:** corrige el tono a una escala (10 escalas, cualquier tónica). Al 100% y con `Glide` a 0 da el efecto robótico.

### Modos de entrada (`Source`)
| Modo | Rango detectado | Latencia de disparo medida |
|---|---|---|
| Bass | 35 – 420 Hz | ≤ 57 ms (la nota más grave necesita ~2 periodos) |
| Guitar | 70 – 1400 Hz | ≤ 30 ms |
| Voice | 70 – 1100 Hz | ≤ 30 ms |

Para hacer **leads con el bajo**, sube `Octave` a +1 o +2.

---

## 1000 presets

Están organizados en 10 categorías de 100. Cada preset tiene **tags** (por ejemplo `supersaw`, `wide`, `vocoder`, `hardtune`, `acid`, `wavefold`), que se ven en el navegador y que usa la IA para buscar.

| # | Categoría | Carácter |
|---|---|---|
| 1–100 | Classic Leads | Mono analógico, glide y vibrato |
| 101–200 | Supersaw | Unison ancho, chorus, reverb y delay |
| 201–300 | Hard Tune | Corrección a escala, sonido pop/robótico |
| 301–400 | Vocal & Formant | Filtro de vocales con morph por LFO |
| 401–500 | Vocoder | La entrada articula el synth (ideal con voz) |
| 501–600 | Distorted | Screamers con los 5 tipos de distorsión |
| 601–700 | Lo-Fi & Crushed | Bitcrusher, chiptune, 8-bit |
| 701–800 | Acid & Squelch | Resonancia alta, envolventes cortas |
| 801–900 | Ambient & Wide | Ataques lentos, espacios grandes |
| 901–1000 | Glitch & FX | S&H, ring mod, wavefolding |

Los presets **no tocan** tu configuración de entrada (`Source`, `Input Gain`, `Gate`, `Sensitivity`), ni `Octave`, `Dry` y `Output`. Así puedes recorrerlos sin tener que reajustar tu instrumento.

---

## Asistente IA (Claude)

En el panel de la derecha puedes escribir cosas como *"hazlo más agresivo"*, *"busca un lead con vocoder"* o *"hard tune en La menor con delay a 1/8"*. Claude usa cuatro herramientas internas del plugin:

| Herramienta | Qué hace |
|---|---|
| `get_state` | Lee todos los parámetros y el preset actual |
| `set_parameters` | Cambia uno o varios parámetros (con límites de rango) |
| `search_presets` | Busca entre los 1000 presets por nombre, categoría o tags |
| `load_preset` | Carga un preset |

Cada cambio que hace la IA queda registrado en el chat (⟡ Cutoff → 1.20 kHz…) y el DAW lo recibe como automatización normal, así que puedes deshacerlo.

**Configuración:**
1. Consigue una API key en [console.anthropic.com](https://console.anthropic.com).
2. En el plugin, pulsa **KEY**, pégala y pulsa **SAVE**. También se puede usar la variable de entorno `ANTHROPIC_API_KEY`.

**Detalles técnicos:**
- Llama directamente a la Messages API (`POST /v1/messages`) con el modelo `claude-opus-5-5`, `effort: low` (respuestas rápidas para chat), herramientas `strict` y *prompt caching* del prompt de sistema.
- Activa los *fallbacks* del servidor (`fallbacks: "default"`, beta `server-side-fallback-2026-07-01`): si el modelo rechazara una petición, la API la reintenta automáticamente con otro modelo.
- Las peticiones van en un hilo aparte, así que nunca bloquean el audio. Las herramientas se ejecutan en el hilo de mensajes.
- **Privacidad:** solo se envían tus mensajes del chat y el estado de los parámetros. Nunca se envía audio.
- **API key:** se guarda en texto plano en tu carpeta de usuario:
  - macOS: `~/Library/Application Support/Synthinking/Synthinking.settings`
  - Windows: `%APPDATA%\Synthinking\Synthinking.settings`
- Cada mensaje consume tokens de tu cuenta de Anthropic.

---

## Compilar

Requisitos: CMake ≥ 3.22 y un compilador C++17. JUCE se descarga automáticamente; para usar una copia local, pasa `-DJUCE_DIR=/ruta/a/JUCE`.

### macOS (Xcode o Command Line Tools)
```bash
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
```
```bash
cmake --build build --config Release --target Synthinking_VST3 Synthinking_AU Synthinking_Standalone
```
Copia `build/Synthinking_artefacts/Release/VST3/Synthinking.vst3` a `~/Library/Audio/Plug-Ins/VST3/` y `AU/Synthinking.component` a `~/Library/Audio/Plug-Ins/Components/`.

### Windows (Visual Studio 2022)
```bash
cmake -B build -G "Visual Studio 17 2022"
```
```bash
cmake --build build --config Release --target Synthinking_VST3 Synthinking_Standalone
```
Copia `build\Synthinking_artefacts\Release\VST3\Synthinking.vst3` a `C:\Program Files\Common Files\VST3\`.

### Integración continua
`.github/workflows/build.yml` compila para macOS (universal), Windows y Linux en cada push, ejecuta las pruebas y publica los binarios como *artifacts* descargables.

---

## Pruebas

`SynthinkingRender` es una herramienta de línea de comandos que hace lo siguiente:
1. Mide la precisión y la latencia del detector de tono en los tres modos.
2. Renderiza una interpretación sintética con **los 1000 presets** y comprueba que no haya NaN, silencios ni picos por encima de 0 dBFS. También mide el uso de CPU.
3. Prueba las herramientas de la IA sin conexión a internet (cambio de parámetros, búsqueda y carga de presets).
4. Escribe WAVs de ejemplo, uno por categoría.

```bash
./build/SynthinkingRender_artefacts/Release/SynthinkingRender render-out
```

Resultados actuales (Linux, 48 kHz):

| Prueba | Resultado |
|---|---|
| Error de tono | Bass 0.4 cents, Guitar 5.5 cents, Voice 4.3 cents (peor caso) |
| Nivel por categoría | Entre -17.6 y -20.8 dBFS RMS; ningún preset pasa de 0 dBFS |
| CPU | ~2.5% de un núcleo (unas 40 veces más rápido que el tiempo real) |

Con `--snapshot`, la herramienta guarda además capturas de la interfaz.

---

## Estructura

```
Source/
  dsp/            DSP sin dependencias de JUCE (PitchDetector, Tracker, MonoSynth, Effects)
  Engine.*        Cadena completa + oversampling, chorus y reverb de JUCE
  Params.*        Tabla única de parámetros (APVTS, UI, presets e IA)
  PresetBank.*    Generador determinista de los 1000 presets + búsqueda
  ai/ChatAgent.*  Cliente de la Messages API con tool use
  ui/             Tema neón, Neural Core animado, controles y panel de chat
  PluginProcessor.* / PluginEditor.*
tests/Render.cpp  Pruebas offline y renders
```

## Pendiente para distribuir
- **Firma y notarización en macOS:** necesitas una cuenta de Apple Developer para firmar y notarizar; sin ello, Gatekeeper bloquea el plugin. En Windows, conviene firmar con un certificado de código.
- **AAX (Pro Tools):** requiere el AAX SDK de Avid y firma con PACE.
- **Licencia de JUCE:** revisa la licencia que te corresponde según tus ingresos o si el proyecto es AGPL.
