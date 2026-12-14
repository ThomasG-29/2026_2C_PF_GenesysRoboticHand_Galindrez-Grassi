# Control de la mano con dos cámaras (v2)

Versión 2 del control por cámara: igual que [9. PC - Control_camara](../9.%20PC%20-%20Control_camara/)
(que queda como está), pero mira la mano desde **dos ángulos**: la ZV-1 y la GoPro
HERO13 (por USB, con la app GoPro Webcam). Usa el **mismo firmware** del ESP32: `9. Mano - ESP32 Control_camara`.

```
Cámara A (ZV-1) ─ MediaPipe ─ ángulos A ─┐
                                         ├─ promedio pesado ─ calibración ─ filtro ─ USB ─ ESP32
Cámara B (GoPro) ─ MediaPipe ─ ángulos B ─┘
```

## Cómo combina las dos vistas

Todas las medidas son ángulos de articulación, que no dependen desde dónde se mire. Por
eso no hace falta calibrar la posición de una cámara respecto de la otra: cada cámara
calcula sus ángulos y se promedian, pesando cada vista según lo que ve mejor:

| medida | mejor vista | por qué |
|---|---|---|
| nudillo (F3) y F1 de los dedos, flexión de la muñeca | **de costado** | se ve el dedo doblarse de perfil; de frente se acorta y MediaPipe adivina la profundidad |
| abducción (F4), pulgar, lateral de la muñeca | **de frente** | son movimientos en el plano de la palma |

El peso de cada cámara se calcula en cada cuadro a partir de cómo está girada la mano
respecto de ella (se ve sobre cada imagen: «peso costado / frente»). Si una cámara pierde
la mano, se sigue con la otra.

## Puesta en marcha

1. **GoPro:** conectarla por USB y abrir la app **GoPro Webcam** (ícono en la bandeja del
   sistema) hasta que la cámara muestre el modo webcam. Ubicación recomendada: **ZV-1 de
   frente a la palma, GoPro de costado** (60–90° de la otra), las dos a 40–80 cm.
   Si la GoPro queda en negro, cerrar el programa, reiniciar la app GoPro Webcam (o
   desenchufar y enchufar la cámara) y volver a abrirlo: no le gusta que la abran y
   cierren varias veces seguidas.
2. **ESP32:** el mismo firmware de la versión 1 (si ya está grabado, no hay que tocar nada).
3. **Correr:** abrir esta carpeta en VS Code → Ejecutar y depurar → «2 camaras -> mano»
   (o «2 camaras sin la mano» para probar) → `Ctrl+F5`. Cerrar antes la versión 1:
   una cámara no se puede abrir dos veces.
4. **Calibrar con C** (esta versión tiene su propia `calibracion.json`).

Las cámaras se buscan por su **nombre de Windows** (`CAMARAS` en [config.py](config.py)):
el número de OpenCV cambia según lo que esté enchufado (la GoPro es la 8 en esta PC). Al
arrancar, el programa lista las cámaras que encuentra. Para usar otra:
`--cam-b "Iriun"` (nombre o parte) o un número.

**Mismo fps:** las dos van a `FPS = 30` (lo que debería dar la GoPro en modo webcam; los
fps reales de cada cámara se ven sobre su imagen). La fusión se hace
con cada cuadro nuevo de la cámara A usando el último de la B, así el ritmo es parejo y la
diferencia entre las dos vistas es a lo sumo un cuadro (33 ms). Los cuadros repetidos que
entrega el driver de la GoPro se descartan.

## Sin VS Code (doble clic)

- **`Instalar (una sola vez).bat`**: instala Python 3.13 si falta y corre `instalar.ps1`.
- **`Abrir control por camara.bat`**: menú con las 5 formas de usarlo (mano con las dos
  cámaras / solo ver las cámaras / mano con la ZV-1 + la cámara de la notebook, que
  reemplaza a la GoPro con `--cam-b "User Facing" --nombre-b "B Notebook"` / mano con una
  sola cámara, la de la notebook, con `--una-camara --cam-a "User Facing"` / mano eligiendo
  las cámaras de una lista al arrancar, con `--elegir`: sirve para cualquier cámara
  conectada sin configurar nada). Para tenerlo
  en el escritorio: clic derecho → Enviar a → Escritorio (crear acceso directo).

## Usarlo en otra PC

1. Python 3.13 (`winget install Python.Python.3.13`) y después `instalar.ps1` (crea el
   entorno en `%USERPROFILE%\venvs\mano_camara`, fuera de OneDrive). O doble clic en
   `Instalar (una sola vez).bat`, que hace las dos cosas.
2. App **GoPro Webcam** (de la página de GoPro) si se usa la GoPro.
3. El puerto: si `COM4` no existe en esa PC, el programa usa solo el ESP32 (CP210x)
   que encuentre. Para grabar el firmware desde otra PC hay que indicar su puerto:
   `pio run -t upload --upload-port COM3` (en la PC de Mayra es COM3).

## Teclas

Las mismas que la versión 1 (sin N): ESPACIO dedos, F congelar dedos, C calibrar,
M muñeca activar/congelar, W muñeca HOME, H HOME de todo, X soltar, D medidas,
E espejo, Q salir.

## Límites

- Las cámaras no están sincronizadas por hardware: aunque vayan al mismo fps, cada una
  tiene su propio retardo. La GoPro en modo webcam manda video comprimido por USB, así que
  puede llegar algo más tarde que la ZV-1 por la capturadora (ver cuánto con un cronómetro
  en pantalla frente a las dos).
- Procesa dos MediaPipe a la vez: más uso de CPU.
- La muñeca se sigue midiendo relativa (antebrazo quieto), ahora promediando las dos vistas.
