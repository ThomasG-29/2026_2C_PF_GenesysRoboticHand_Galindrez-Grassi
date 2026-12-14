"""Control de la mano robot con DOS camaras (MediaPipe Hands) - lado de la PC. Version 2.

Igual que "9. PC - Control_camara", pero mira la mano desde dos angulos (la ZV-1 y la
GoPro HERO13). Cada camara corre su propio MediaPipe en paralelo y calcula los
angulos de la mano; despues se promedian, pesando mas la vista que mejor ve cada
movimiento (de costado para doblar los dedos, de frente para separarlos y para el
pulgar). Si una camara pierde la mano, sigue con la otra.

Usa el mismo firmware del ESP32: "9. Mano - ESP32 Control_camara".

Uso (desde esta carpeta, con el entorno de Python de instalar.ps1):
    python control_2_camaras.py                    # camaras y puerto de config.py
    python control_2_camaras.py --cam-b "Iriun"    # otra camara B (nombre o numero)
    python control_2_camaras.py --cam-b "User Facing" --nombre-b "B Notebook"   # ZV-1 + notebook
    python control_2_camaras.py --una-camara --cam-a "User Facing" --nombre-a "Notebook"   # una sola camara
    python control_2_camaras.py --elegir           # elegir la(s) camara(s) de una lista al arrancar
    python control_2_camaras.py --sin-serial       # solo las camaras, sin la mano

Teclas (con la ventana activa):
    ESPACIO  dedos: activar / pausar (en pausa vuelven a HOME)
    C        calibrar (mano abierta, puno, mano separada, pulgar en oposicion)
    F        dedos: congelar en la ultima posicion
    M        muneca: activar (la posicion de ese momento es la "derecha") / congelar
    W        muneca: HOME
    H        HOME de todo (y vuelve a dar pulso si los servos estaban sueltos)
    X        servos sueltos
    D        ver los angulos medidos (fusionados) de la mano
    E        espejo (solo como se ve)        Q / ESC  salir
"""

import argparse
import collections
import os
import sys
import threading
import time

os.environ.setdefault("GLOG_minloglevel", "2")       # menos mensajes de MediaPipe en la consola
os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")
os.environ.setdefault("OPENCV_VIDEOIO_MSMF_ENABLE_HW_TRANSFORMS", "0")   # Media Foundation abre mas rapido

import cv2
import numpy as np

import config
import mano

try:
    import serial
except ImportError:
    serial = None

CARPETA = os.path.dirname(os.path.abspath(__file__))


# =====================================================================
# Enlace con el ESP32 (igual que la version 1)
# =====================================================================
class EnlaceESP32:
    """Puerto serie al ESP32 de la mano. Lo abre sin tocar DTR/RTS (si no, el ESP32
    se reinicia o queda en modo grabacion) y lee sus mensajes en otro hilo."""

    def __init__(self, puerto, baudios):
        self.puerto, self.baudios = puerto, baudios
        self.ser = None
        self.estado = {}                         # ultima linea "#E": cps, v, est, err
        self.t_estado = 0.0
        self.mensajes = collections.deque(maxlen=3)
        self.error = ""
        self._t_intento = 0.0

    @property
    def conectado(self):
        return self.ser is not None and self.ser.is_open

    def _resolver_puerto(self):
        """El numero de COM cambia de una PC a otra (COM4 en una, COM3 en otra). Si el
        puerto configurado no existe en esta PC y hay un solo ESP32 de la mano (chip
        CP210x, VID 10C4) conectado, se usa ese."""
        try:
            from serial.tools import list_ports
            puertos = list(list_ports.comports())
        except Exception:
            return
        if any(p.device.upper() == self.puerto.upper() for p in puertos):
            return
        cp210x = [p.device for p in puertos if p.vid == 0x10C4]
        if len(cp210x) == 1:
            print(f"{self.puerto} no existe en esta PC: uso {cp210x[0]} (ESP32 CP210x).")
            self.puerto = cp210x[0]

    def conectar(self):
        self._t_intento = time.monotonic()
        self._resolver_puerto()
        try:
            s = serial.Serial()
            s.port, s.baudrate = self.puerto, self.baudios
            s.timeout, s.write_timeout = 0.2, 0.05
            s.dtr, s.rts = False, False
            s.open()
            self.ser = s
            self.error = ""
            threading.Thread(target=self._leer, daemon=True).start()
            print(f"Conectado al ESP32 en {self.puerto}.")
        except (serial.SerialException, OSError) as e:
            self.ser = None
            self.error = f"No se pudo abrir {self.puerto}"
            print(f"{self.error}: {e}\n  (cerrar el monitor serie del IDE si lo tiene abierto)")

    def reintentar(self):
        if not self.conectado and time.monotonic() - self._t_intento > 3.0:
            self.conectar()

    def _leer(self):
        ser = self.ser
        while ser is self.ser and ser.is_open:
            try:
                linea = ser.readline().decode("utf-8", errors="replace").strip()
            except (serial.SerialException, OSError, TypeError):
                self._perdido()
                return
            if not linea:
                continue
            if linea.startswith("#E"):
                self.estado = dict(c.split("=", 1) for c in linea[2:].split() if "=" in c)
                self.t_estado = time.monotonic()
            else:
                print(f"[ESP32] {linea}")
                self.mensajes.append(linea)

    def _perdido(self):
        if self.ser is not None:
            print(f"Se perdio la conexion con {self.puerto}.")
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None
        self.error = f"Sin conexion con {self.puerto}"

    def enviar(self, texto):
        if not self.conectado:
            return
        try:
            self.ser.write((texto + "\n").encode("ascii"))
        except serial.SerialTimeoutException:
            pass                                 # buffer lleno: se pierde este cuadro
        except (serial.SerialException, OSError):
            self._perdido()

    def enviar_angulos(self, angulos):
        self.enviar("C " + " ".join(f"{a:.1f}" for a in angulos))

    def cerrar(self):
        if self.conectado:
            self.ser.close()
        self.ser = None


class SinEnlace:
    """Reemplazo de EnlaceESP32 para --sin-serial."""
    conectado = False
    estado, t_estado, error = {}, 0.0, "sin serial (--sin-serial)"
    mensajes = collections.deque(maxlen=3)

    def reintentar(self): pass
    def enviar(self, texto): pass
    def enviar_angulos(self, angulos): pass
    def cerrar(self): pass


# =====================================================================
# Camaras: cada una en su hilo, con su propio MediaPipe
# =====================================================================
def crear_detector():
    import mediapipe as mp
    from mediapipe.tasks.python import BaseOptions, vision

    ruta = os.path.join(CARPETA, config.MODELO)
    if not os.path.exists(ruta):
        sys.exit(f"Falta el modelo {ruta}. Correr instalar.ps1 (lo descarga).")
    # Se pasa el contenido y no la ruta: MediaPipe no abre rutas con tildes ("Códigos")
    with open(ruta, "rb") as f:
        modelo = f.read()
    opciones = vision.HandLandmarkerOptions(
        base_options=BaseOptions(model_asset_buffer=modelo),
        running_mode=vision.RunningMode.VIDEO,
        num_hands=1,
        min_hand_detection_confidence=config.CONFIANZA_DETECCION,
        min_hand_presence_confidence=config.CONFIANZA_SEGUIMIENTO,
        min_tracking_confidence=config.CONFIANZA_SEGUIMIENTO,
    )
    detector = vision.HandLandmarker.create_from_options(opciones)

    def detectar(bgr, t_ms):
        h, w = bgr.shape[:2]
        rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
        r = detector.detect_for_video(mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb), t_ms)
        if not r.hand_world_landmarks:
            return None
        lm = r.hand_landmarks[0]
        lado = r.handedness[0][0] if r.handedness else None
        return {
            "mundo": np.array([[p.x, p.y, p.z] for p in r.hand_world_landmarks[0]]),
            "puntos": np.array([[p.x, p.y] for p in lm]),                    # para dibujar
            "imagen": np.array([[p.x * w, p.y * h, p.z * w] for p in lm]),   # ejes de la camara
            "lado": lado.category_name if lado else "Right",
            "confianza": lado.score if lado else 1.0,
        }

    return detector, detectar


def listar_camaras():
    """Nombres de las camaras de DirectShow, en el orden de los numeros de OpenCV."""
    try:
        from pygrabber.dshow_graph import FilterGraph
        return FilterGraph().get_input_devices()
    except Exception:
        return None


def elegir_camaras(nombres):
    """--elegir: muestra las camaras conectadas y pregunta en la consola cual usar.
    Devuelve (numero de la camara A, numero de la B o None para usar una sola)."""
    if not nombres:
        sys.exit("No se encontro ninguna camara para elegir (revisar que esten enchufadas).")
    print("\nCamaras conectadas:")
    for i, n in enumerate(nombres):
        print(f"  {i + 1} = {n}")

    def pedir(texto, vacio_ok=False):
        while True:
            r = input(texto).strip()
            if vacio_ok and r == "":
                return None
            if r.isdigit() and 1 <= int(r) <= len(nombres):
                return int(r) - 1
            print(f"  Escribir un numero de 1 a {len(nombres)}" + (" (o solo Enter)" if vacio_ok else ""))

    a = pedir("Camara principal (A, de frente a la palma): ")
    b = None
    if len(nombres) > 1:
        b = pedir("Segunda camara (B, de costado), o solo Enter para usar una sola: ", vacio_ok=True)
        if b == a:
            print("  Es la misma que la principal: se usa una sola camara.")
            b = None
    print()
    return a, b


def buscar_camara(fuente, nombres):
    """Numero de OpenCV de una camara dada por numero o por (parte de) su nombre."""
    if isinstance(fuente, int) or str(fuente).isdigit():
        return int(fuente)
    for i, n in enumerate(nombres or []):
        if str(fuente).lower() in n.lower():
            return i
    return None


def indice_msmf(nombre_windows):
    """Las camaras de config.CAMARAS_MSMF (Camo) llegan en negro por DirectShow: se abren
    con Media Foundation. Devuelve su numero ahi, o None para seguir con DirectShow."""
    patron = next((p for p in getattr(config, "CAMARAS_MSMF", [])
                   if nombre_windows and p.lower() in nombre_windows.lower()), None)
    if patron is None:
        return None
    try:
        from cv2_enumerate_cameras import enumerate_cameras
    except ImportError:
        print(f"Falta cv2_enumerate_cameras (correr el instalador): {nombre_windows} va por DirectShow "
              "y puede verse negra.")
        return None
    for info in enumerate_cameras(cv2.CAP_MSMF):
        if patron.lower() in info.name.lower():
            return info.index % 100              # sin el 1400 de MSMF, si la libreria lo suma
    print(f"{nombre_windows} no aparece en Media Foundation: va por DirectShow.")
    return None


class Camara:
    """Lee una camara y corre MediaPipe en su propio hilo. leer() da lo ultimo."""

    def __init__(self, nombre, indice, ancho, alto, espejo, fps, backend=cv2.CAP_DSHOW):
        self.nombre, self.indice, self.espejo = nombre, indice, espejo
        self.cuadro, self.res, self.t, self.seq, self.fps = None, None, 0.0, 0, 0.0
        self.error = ""
        self._lock = threading.Lock()
        self._corriendo = True
        self.ok = False
        if indice is None:
            self.error = "no esta conectada"
            print(f"Camara {nombre}: no se encontro (ver la lista de camaras de arriba).")
            return
        self.cap = cv2.VideoCapture(indice, backend)
        ok = self.cap.isOpened()
        if ok:
            self.cap.set(cv2.CAP_PROP_FRAME_WIDTH, ancho)
            self.cap.set(cv2.CAP_PROP_FRAME_HEIGHT, alto)
            self.cap.set(cv2.CAP_PROP_FPS, fps)
            self.cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            ok, _ = self.cap.read()
        self.ok = ok
        if not ok:
            self.error = f"no abre la camara {indice}"
            print(f"Camara {nombre}: {self.error}")
            self.cap.release()
            return
        w, h = int(self.cap.get(cv2.CAP_PROP_FRAME_WIDTH)), int(self.cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
        via = " por Media Foundation" if backend == cv2.CAP_MSMF else ""
        print(f"Camara {nombre} ({indice}{via}): {w}x{h} a {self.cap.get(cv2.CAP_PROP_FPS):.0f} fps")
        self.detector, self._detectar = crear_detector()
        self._hilo = threading.Thread(target=self._bucle, daemon=True)
        self._hilo.start()

    def _bucle(self):
        t_ms_anterior, t_anterior = -1, time.monotonic()
        muestra_anterior = None
        while self._corriendo:
            ok, cuadro = self.cap.read()
            if not ok:
                self.error = "sin imagen"
                time.sleep(0.05)
                continue
            self.error = ""
            ahora = time.monotonic()
            # Algunos drivers (la GoPro) entregan el mismo cuadro repetido: se saltea, asi no
            # se procesa dos veces ni parece mas nuevo de lo que es. Un cuadro real siempre
            # tiene algo de ruido; si se repite mucho tiempo (escena quieta) se procesa igual.
            muestra = cv2.resize(cuadro, (64, 36), interpolation=cv2.INTER_NEAREST)
            repetido = muestra_anterior is not None and np.array_equal(muestra, muestra_anterior)
            muestra_anterior = muestra
            if repetido and ahora - t_anterior < 0.1:
                continue
            if self.espejo:
                cuadro = cv2.flip(cuadro, 1)
            t_ms = max(int(ahora * 1000), t_ms_anterior + 1)   # MediaPipe pide tiempos crecientes
            t_ms_anterior = t_ms
            res = self._detectar(cuadro, t_ms)
            dt = ahora - t_anterior
            t_anterior = ahora
            with self._lock:
                self.cuadro, self.res, self.t = cuadro, res, ahora
                self.seq += 1
                if dt > 0:
                    self.fps = 0.9 * self.fps + 0.1 / dt if self.fps else 1 / dt

    def leer(self):
        with self._lock:
            return self.cuadro, self.res, self.t, self.seq

    def cerrar(self):
        self._corriendo = False
        if self.ok:
            self._hilo.join(timeout=1.0)
            self.cap.release()
            self.detector.close()


# =====================================================================
# Pantalla
# =====================================================================
ANCHO_VISTA = 640
ANCHO_PANEL = 400
VERDE, AMARILLO, ROJO, GRIS, BLANCO = (80, 200, 80), (0, 200, 230), (60, 60, 230), (140, 140, 140), (240, 240, 240)
FUENTE = cv2.FONT_HERSHEY_SIMPLEX


def texto(img, t, x, y, color=BLANCO, escala=0.5, grosor=1):
    cv2.putText(img, t, (x, y), FUENTE, escala, (0, 0, 0), grosor + 2, cv2.LINE_AA)
    cv2.putText(img, t, (x, y), FUENTE, escala, color, grosor, cv2.LINE_AA)


def vista_camara(cam, cuadro, res, usada, pesos, espejo_vista):
    alto = ANCHO_VISTA * 9 // 16
    if cuadro is None:
        v = np.zeros((alto, ANCHO_VISTA, 3), np.uint8)
        texto(v, f"{cam.nombre}: {cam.error or 'sin imagen'}", 15, alto // 2, ROJO, 0.7, 2)
        return v
    v = cv2.resize(cuadro, (ANCHO_VISTA, alto))
    if espejo_vista != cam.espejo:               # la tecla E cambia solo como se ve
        v = cv2.flip(v, 1)
    if res is not None:
        pts = res["puntos"].copy()
        if espejo_vista != cam.espejo:
            pts[:, 0] = 1 - pts[:, 0]
        pp = [(int(x * ANCHO_VISTA), int(y * alto)) for x, y in pts]
        color = (230, 230, 230) if usada else (120, 120, 120)
        for a, b in mano.CONEXIONES:
            cv2.line(v, pp[a], pp[b], color, 2, cv2.LINE_AA)
        for i, p in enumerate(pp):
            cv2.circle(v, p, 4, (0, 140, 255) if i in (4, 8, 12, 16, 20) else (40, 200, 40), -1, cv2.LINE_AA)
    estado = "mano" if usada else ("mano vieja" if res is not None else "SIN MANO")
    texto(v, f"{cam.nombre}  {cam.fps:3.0f} fps  {estado}", 10, 22, VERDE if usada else ROJO, 0.55)
    if usada and pesos:
        texto(v, f"peso costado {pesos['costado']:.2f}  frente {pesos['frente']:.2f}", 10, 44, BLANCO, 0.5)
    return v


def dibujar_panel(alto, modo, angulos, med, ver_medidas, enlace, calibrado, n_vistas, muneca):
    panel = np.full((alto, ANCHO_PANEL, 3), 30, np.uint8)
    color_modo = {"ACTIVO": VERDE, "CONGELADO": AMARILLO, "PAUSA": GRIS, "CALIBRANDO": AMARILLO}[modo]
    color_muneca = {"ACTIVA": VERDE, "CONGELADA": AMARILLO, "HOME": GRIS}[muneca["modo"]]
    texto(panel, modo, 12, 30, color_modo, 0.8, 2)
    texto(panel, ["SIN MANO", "mano en 1 camara", "mano en 2 camaras"][n_vistas], 12, 55,
          [ROJO, AMARILLO, VERDE][n_vistas])
    texto(panel, "calibrado" if calibrado else "sin calibrar (C)", 250, 55, VERDE if calibrado else AMARILLO)

    if enlace.conectado:
        e = enlace.estado
        viejo = time.monotonic() - enlace.t_estado > 2.5
        linea = "ESP32: sin respuesta" if viejo else \
            f"ESP32 {e.get('est', '?')}  {e.get('cps', '?')} c/s  {e.get('v', '?')} V"
        texto(panel, linea, 12, 80, ROJO if viejo or e.get("est") in ("CORTE", "SUELTOS", "PARADA") else VERDE)
    else:
        texto(panel, enlace.error or "ESP32 desconectado", 12, 80, ROJO)
    texto(panel, f"MUNECA {muneca['modo']}", 12, 105, color_muneca)
    texto(panel, f"flex {muneca['flexion']:+5.1f}  lat {muneca['lateral']:+5.1f}", 200, 105, color_muneca, 0.45)

    y0, paso = 130, max(16, min(28, (alto - 130 - 90) // 15))
    if ver_medidas and med:
        texto(panel, "Medidas fusionadas (grados; pulgar_adentro %):", 12, y0, AMARILLO, 0.45)
        for i, (k, v) in enumerate(sorted(med.items())):
            texto(panel, f"{k:<16} {v:6.1f}", 12, y0 + 22 + i * min(paso, 22), BLANCO, 0.48)
    else:
        for i, (codigo, medida, _, _) in enumerate(config.CANALES):
            lo, hi, _ = config.LIMITES[codigo]
            y = y0 + i * paso
            a = angulos[i]
            es_muneca = codigo in ("mcb", "mcf")
            color = color_muneca if es_muneca else (color_modo if medida else GRIS)
            texto(panel, f"{i:2d} {codigo:<4}", 12, y + 13, BLANCO if medida or es_muneca else GRIS, 0.48)
            x0, x1 = 90, 320
            cv2.rectangle(panel, (x0, y), (x1, y + 14), (70, 70, 70), -1)
            frac = 0 if hi == lo else (a - lo) / (hi - lo)
            cv2.rectangle(panel, (x0, y), (x0 + int(frac * (x1 - x0)), y + 14), color, -1)
            texto(panel, f"{a:5.1f}", 330, y + 13, BLANCO, 0.48)

    ayuda = ["ESPACIO dedos  F congelar  C calibrar",
             "M muneca on/congelar  W muneca home",
             "H home  X soltar  D medidas  E espejo  Q salir"]
    for i, t in enumerate(ayuda):
        texto(panel, t, 12, alto - 60 + i * 20, GRIS, 0.45)
    return panel


# =====================================================================
# Programa
# =====================================================================
def main():
    ap = argparse.ArgumentParser(description="Control de la mano robot con dos camaras")
    ap.add_argument("--cam-a", default=None, help="camara A: nombre (o parte) o numero")
    ap.add_argument("--cam-b", default=None, help="camara B: nombre (o parte) o numero")
    ap.add_argument("--nombre-a", default=None, help='nombre en pantalla de la camara A (ej. "Notebook")')
    ap.add_argument("--nombre-b", default=None, help='nombre en pantalla de la camara B (ej. "B Notebook")')
    ap.add_argument("--una-camara", action="store_true", help="usar solo la camara A (con --cam-a se elige cual)")
    ap.add_argument("--elegir", action="store_true", help="elegir la(s) camara(s) de una lista al arrancar")
    ap.add_argument("--puerto", default=config.PUERTO)
    ap.add_argument("--sin-serial", action="store_true", help="no abrir el puerto (solo ver la deteccion)")
    ap.add_argument("--segundos", type=float, default=0, help=argparse.SUPPRESS)   # prueba automatica
    args = ap.parse_args()

    if args.sin_serial or serial is None:
        if serial is None and not args.sin_serial:
            print("Falta pyserial (pip install pyserial): sigo sin la mano.")
        enlace = SinEnlace()
    else:
        enlace = EnlaceESP32(args.puerto, config.BAUDIOS)
        enlace.conectar()

    nombres = listar_camaras()
    if nombres is not None:
        print("Camaras encontradas: " + ", ".join(f"{i} = {n}" for i, n in enumerate(nombres)))
    if args.elegir:
        a, b = elegir_camaras(nombres)
        args.cam_a, args.nombre_a = a, f"A {nombres[a]}"
        if b is None:
            args.una_camara = True
        else:
            args.cam_b, args.nombre_b = b, f"B {nombres[b]}"
    camaras = []
    for k, ((nombre, fuente, ancho, alto, espejo), otro) in enumerate(zip(config.CAMARAS, (args.cam_a, args.cam_b))):
        if k == 1 and args.una_camara:
            break                                # --una-camara: solo la A
        nombre = (args.nombre_a, args.nombre_b)[k] or nombre
        indice = buscar_camara(otro if otro is not None else fuente, nombres)
        nombre_win = nombres[indice] if nombres and indice is not None and indice < len(nombres) else ""
        i_msmf = indice_msmf(nombre_win)
        if i_msmf is None:
            camaras.append(Camara(nombre, indice, ancho, alto, espejo, config.FPS))
        else:
            camaras.append(Camara(nombre, i_msmf, ancho, alto, espejo, config.FPS, cv2.CAP_MSMF))
    if not any(c.ok for c in camaras):
        sys.exit("No abre ninguna camara. Revisar los indices en config.py (o --cam-a / --cam-b).")
    if not all(c.ok for c in camaras):
        print("ATENCION: sigo con una sola camara.")

    rangos, calibrado = mano.cargar_rangos()
    print("Calibracion cargada de calibracion.json." if calibrado else "Sin calibracion: rangos por defecto (tecla C).")

    filtros = [mano.FiltroOneEuro(config.FILTRO_MIN_CORTE, config.FILTRO_BETA) for _ in config.CANALES]
    home = mano.comandos_home()
    angulos = list(home)
    angulos_congelados = list(home)
    codigos = [c for c, *_ in config.CANALES]
    i_mcb, i_mcf = codigos.index("mcb"), codigos.index("mcf")
    modo, modo_antes_cal = "PAUSA", "PAUSA"
    espejo_vista = True
    ver_medidas = False
    # Muneca, aparte de los dedos: HOME / ACTIVA (sigue a la mano) / CONGELADA
    muneca = {"modo": "HOME", "flexion": 0.0, "lateral": 0.0, "servos": (home[i_mcb], home[i_mcf])}
    muneca_ref = {}                              # por camara: (orientacion, signo) al apretar M
    muneca_inicio = (0.0, 0.0)
    filtros_muneca = [mano.FiltroOneEuro(config.FILTRO_MIN_CORTE, config.FILTRO_BETA) for _ in range(2)]
    enviar_una_vez = False
    cal = None                                   # estado de la calibracion guiada
    med = {}
    vistas = []                                  # camaras que ven la mano en esta vuelta
    t_ultima_mano = 0.0
    t_fusion = time.monotonic()
    t_inicio = t_fusion
    seq_anterior = [-1] * len(camaras)
    n_fusiones = 0
    ventana = "Control de la mano con dos camaras"
    cv2.namedWindow(ventana, cv2.WINDOW_AUTOSIZE)
    print("Teclas" + __doc__.split("Teclas")[1].rstrip())

    try:
        while True:
            lecturas = [c.leer() if c.ok else (None, None, 0.0, -1) for c in camaras]
            seqs = [l[3] for l in lecturas]
            ahora = time.monotonic()
            # Se actualiza con cada cuadro nuevo de la camara A (con el ultimo de la B): las dos
            # van al mismo fps, asi el ritmo es parejo y no se mezcla una vista con otra a
            # destiempo. Si la A se traba o no esta, manda la otra.
            maestra = next((i for i, (c, l) in enumerate(zip(camaras, lecturas))
                            if c.ok and ahora - l[2] < config.EDAD_MAXIMA_S), None)
            if maestra is None:
                nuevo = seqs != seq_anterior
            else:
                nuevo = seqs[maestra] != seq_anterior[maestra]
            seq_anterior = seqs

            if nuevo:
                # --- medidas de cada camara y fusion ---
                dt = ahora - t_fusion
                t_fusion = ahora
                n_fusiones += 1
                vistas = []
                for i, (cuadro, res, t, _) in enumerate(lecturas):
                    if res is None or ahora - t > config.EDAD_MAXIMA_S:
                        continue
                    pesos = mano.pesos_vista(res["imagen"])
                    pesos = {k: w * res["confianza"] for k, w in pesos.items()}
                    vistas.append({"cam": i, "med": mano.medidas(res["mundo"]), "pesos": pesos,
                                   "orient": mano.orientacion(res["mundo"]), "lado": res["lado"]})
                hay_mano = bool(vistas)

                if hay_mano:
                    med = mano.fusionar([(v["med"], v["pesos"]) for v in vistas])
                    if ahora - t_ultima_mano > 0.3:          # volvio despues de perderla
                        for f in filtros:
                            f.reiniciar()
                    t_ultima_mano = ahora
                    crudos = mano.comandos(med, rangos)
                    angulos = [f(a, dt) for f, a in zip(filtros, crudos)]

                    # --- muneca: cada camara mide desde su propia referencia y se promedia ---
                    if muneca["modo"] == "ACTIVA":
                        fs, ls, wf, wl = 0.0, 0.0, 0.0, 0.0
                        for v in vistas:
                            if v["cam"] not in muneca_ref:
                                continue
                            ref, signo = muneca_ref[v["cam"]]
                            fh, lh = mano.angulos_muneca(ref, v["orient"], signo)
                            fs += v["pesos"]["costado"] * fh
                            wf += v["pesos"]["costado"]
                            ls += v["pesos"]["frente"] * lh
                            wl += v["pesos"]["frente"]
                        if wf > 0:
                            fh, lh = filtros_muneca[0](fs / wf, dt), filtros_muneca[1](ls / wl, dt)
                            med["muneca_flexion"], med["muneca_lateral"] = fh, lh
                            sf = -1 if config.MUNECA_INVERTIR_FLEXION else 1
                            sl = -1 if config.MUNECA_INVERTIR_LATERAL else 1
                            p = np.clip(muneca_inicio[0] + sf * config.MUNECA_GANANCIA_FLEXION * fh,
                                        -config.MUNECA_MAX_FLEXION, config.MUNECA_MAX_FLEXION)
                            l = np.clip(muneca_inicio[1] + sl * config.MUNECA_GANANCIA_LATERAL * lh,
                                        -config.MUNECA_MAX_LATERAL, config.MUNECA_MAX_LATERAL)
                            b, f, p, l = mano.muneca_servos(float(p), float(l))
                            muneca.update(flexion=p, lateral=l, servos=(b, f))

                # --- calibracion guiada: 3 s para acomodarse, 2 s midiendo, por fase ---
                if cal is not None:
                    titulo, instruccion, _, _ = mano.FASES_CALIBRACION[cal["fase"]]
                    t = ahora - cal["t0"]
                    if t >= 3.0 and hay_mano:
                        cal["muestras"].append({k: v for k, v in med.items() if not k.startswith("muneca")})
                    if t >= 5.0:
                        if len(cal["muestras"]) < 10:
                            print(f"Calibracion: casi no se vio la mano en '{titulo}', se repite la fase.")
                            cal["t0"], cal["muestras"] = ahora, []
                        else:
                            claves = cal["muestras"][0].keys()
                            cal["valores"].append({k: float(np.median([m[k] for m in cal["muestras"]]))
                                                   for k in claves})
                            cal["fase"] += 1
                            cal["t0"], cal["muestras"] = ahora, []
                            if cal["fase"] == len(mano.FASES_CALIBRACION):
                                rangos, avisos = mano.aplicar_calibracion(rangos, cal["valores"])
                                mano.guardar_rangos(rangos)
                                calibrado = True
                                print("Calibracion guardada en calibracion.json:")
                                for k, (v0, v1) in sorted(rangos.items()):
                                    print(f"  {k:<16} {v0:6.1f} -> {v1:6.1f}")
                                for a in avisos:
                                    print("  Aviso:", a)
                                cal = None
                                modo = modo_antes_cal

                # --- envio a la mano: dedos y muneca por separado ---
                if modo == "CONGELADO":
                    dedos = angulos_congelados
                elif modo == "ACTIVO" and ahora - t_ultima_mano < 0.5:
                    dedos = angulos                      # (si se pierde la mano un instante, se sostiene)
                else:
                    dedos = home
                salida = list(dedos)
                salida[i_mcb], salida[i_mcf] = muneca["servos"]
                vivo = ((modo == "ACTIVO" and hay_mano) or modo == "CONGELADO" or
                        (muneca["modo"] == "ACTIVA" and hay_mano) or muneca["modo"] == "CONGELADA")
                if vivo or enviar_una_vez:
                    enlace.enviar_angulos(salida)
                    enviar_una_vez = False

                # --- pantalla ---
                usadas = {v["cam"]: v["pesos"] for v in vistas}
                imgs = [vista_camara(c, l[0], l[1], i in usadas, usadas.get(i), espejo_vista)
                        for i, (c, l) in enumerate(zip(camaras, lecturas))]
                columna = np.vstack(imgs)
                if cal is not None:
                    titulo, instruccion, _, _ = mano.FASES_CALIBRACION[cal["fase"]]
                    t = ahora - cal["t0"]
                    estado_cal = f"en {3 - t:.0f} s" if t < 3 else "MIDIENDO..."
                    cv2.rectangle(columna, (0, 0), (columna.shape[1], 80), (0, 0, 0), -1)
                    texto(columna, f"Calibracion {cal['fase'] + 1}/{len(mano.FASES_CALIBRACION)}: {titulo}"
                          f"  ({estado_cal})", 10, 30, AMARILLO, 0.6, 2)
                    texto(columna, instruccion, 10, 62, BLANCO, 0.5)
                vista_angulos = list(angulos)            # los dedos en vivo aunque esten en pausa
                vista_angulos[i_mcb], vista_angulos[i_mcf] = muneca["servos"]
                panel = dibujar_panel(columna.shape[0], "CALIBRANDO" if cal else modo, vista_angulos, med,
                                      ver_medidas, enlace, calibrado, len(vistas), muneca)
                cv2.imshow(ventana, np.hstack([columna, panel]))

            enlace.reintentar()

            # --- teclas ---
            tecla = cv2.waitKey(1 if nuevo else 5) & 0xFF
            if tecla in (ord("q"), 27) or (args.segundos and ahora - t_inicio > args.segundos):
                break
            if cv2.getWindowProperty(ventana, cv2.WND_PROP_VISIBLE) < 1:
                break
            if tecla == ord(" ") and cal is None:
                modo = "PAUSA" if modo in ("ACTIVO", "CONGELADO") else "ACTIVO"
                print(f"Dedos: {modo}")
            elif tecla == ord("f") and cal is None:
                if modo == "CONGELADO":
                    modo = "ACTIVO"
                else:
                    modo, angulos_congelados = "CONGELADO", list(angulos)
                print(f"Dedos: {modo}")
            elif tecla == ord("c") and cal is None:
                modo_antes_cal = "ACTIVO" if modo == "ACTIVO" else "PAUSA"
                modo = "PAUSA"
                if muneca["modo"] == "ACTIVA":
                    muneca["modo"] = "CONGELADA"         # las posturas de calibracion mueven la muneca
                cal = {"fase": 0, "t0": ahora, "muestras": [], "valores": []}
                print("Calibracion: seguir las indicaciones de la pantalla (C otra vez no corta; Q sale).")
            elif tecla == ord("m"):
                if muneca["modo"] == "ACTIVA":
                    muneca["modo"] = "CONGELADA"
                    print(f"Muneca CONGELADA (flex {muneca['flexion']:+.1f}, lat {muneca['lateral']:+.1f})")
                elif not vistas:
                    print("Muneca: ninguna camara ve la mano, no se puede tomar la posicion de referencia.")
                else:
                    # La posicion de ahora pasa a ser donde esta la muneca del robot: no salta
                    muneca_ref = {v["cam"]: (v["orient"], mano.signo_mano(v["lado"])) for v in vistas}
                    muneca_inicio = (muneca["flexion"], muneca["lateral"])
                    for f in filtros_muneca:
                        f.reiniciar()
                    muneca["modo"] = "ACTIVA"
                    nombres = ", ".join(camaras[c].nombre for c in muneca_ref)
                    print(f"Muneca ACTIVA con {nombres} (mantener el antebrazo quieto). "
                          "M congela, W la manda a HOME.")
            elif tecla == ord("w"):
                muneca.update(modo="HOME", flexion=0.0, lateral=0.0, servos=(home[i_mcb], home[i_mcf]))
                enviar_una_vez = True
                print("Muneca a HOME")
            elif tecla == ord("h"):
                modo = "PAUSA"
                muneca.update(modo="HOME", flexion=0.0, lateral=0.0, servos=(home[i_mcb], home[i_mcf]))
                enlace.enviar("0")
                print("HOME de todo (dedos en PAUSA, muneca en HOME)")
            elif tecla == ord("x"):
                modo = "PAUSA"
                muneca.update(modo="HOME", flexion=0.0, lateral=0.0, servos=(home[i_mcb], home[i_mcf]))
                enlace.enviar("X")                   # X mayuscula: en el receptor, "x" es otro comando
                print("Servos sueltos (H para volver)")
            elif tecla == ord("d"):
                ver_medidas = not ver_medidas
            elif tecla == ord("e"):
                espejo_vista = not espejo_vista
    finally:
        print(f"{n_fusiones / max(time.monotonic() - t_inicio, 1e-3):.1f} actualizaciones por segundo en promedio.")
        enlace.enviar("0")                       # al salir: HOME
        time.sleep(0.05)
        enlace.cerrar()
        for c in camaras:
            c.cerrar()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
