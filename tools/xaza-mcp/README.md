# XAZA Claude Link (MCP)

Conecta los plugins XAZA abiertos en tu DAW con Claude (Claude Desktop o Claude Code).
Claude puede leer medidores y espectro, leer y cambiar parámetros, guardar/cargar presets y usar el agente de referencia (plugin REFERENCE).

## Instalación (una vez)

Requisito: Python 3.9+ (sin paquetes extra).

```bash
python3 xaza_mcp.py --enable        # activa el enlace en todos los plugins XAZA (Windows: py xaza_mcp.py --enable)
python3 xaza_mcp.py --config        # imprime la configuración para Claude
```

- **Claude Desktop**: pega el bloque `mcpServers` en Ajustes > Desarrollador > Editar configuración y reinicia Claude.
- **Claude Code**: `claude mcp add xaza -- python3 "/ruta/a/xaza_mcp.py"`

Opciones: `--enable --read-only` (Claude solo mide, no toca nada), `--disable` (apaga el enlace), `--status` (instancias abiertas).

## Herramientas para Claude

| Herramienta | Qué hace |
|---|---|
| `xaza_list_instances` | Plugins abiertos (id, plugin, pista, DAW) |
| `xaza_get_info` | Frecuencia, bloque, latencia, acciones |
| `xaza_list_parameters` / `xaza_get_parameters` | Parámetros con rangos, unidades, opciones |
| `xaza_set_parameters` | Cambia parámetros (validados; el DAW lo registra como edición: deshacer/automatización) |
| `xaza_get_meters` / `xaza_reset_meters` | LUFS M/S/I, LRA, true peak, pico de entrada, reducción de ganancia |
| `xaza_get_spectrum` | Espectro 1/3 de octava 20 Hz–20 kHz con mid/side, crest, correlación |
| `xaza_analyze` | Medidores + espectro promediado + balance tonal + avisos |
| `xaza_save_preset` / `xaza_load_preset` / `xaza_list_presets` | Presets en `~/.xaza/presets/<plugin>/` |
| `xaza_run_action` / `xaza_match_reference` | Acciones propias del plugin (REFERENCE: cargar referencia, aprender mezcla, igualar) |

Ejemplo: *"Analiza el master 10 s, déjalo a −14 LUFS con techo −1 dBTP y guárdalo como preset 'Spotify'."*

## Seguridad y tiempo real

- Apagado por defecto: solo funciona si existe `~/.xaza/claude-link/enabled`.
- Solo `127.0.0.1`, puerto efímero, token aleatorio de 128 bits en un archivo privado del usuario (0600).
- El hilo de audio no hace nada nuevo salvo copiar a un buffer lock-free cuando el enlace está activo: 0 asignaciones, 0 locks (verificado en test).
- Los cambios de parámetros/estado se ejecutan en el hilo de mensajes, como una edición del usuario.

## Tests

- `XazaBridgeTest` (C++): 36 comprobaciones (opt-in, token, loopback, validación atómica, precisión de LUFS/TP/espectro, modo solo lectura, 0 asignaciones en audio).
- `python3 test_xaza_mcp.py <ruta a XazaBridgeTest>`: prueba completa MCP ↔ plugin.
