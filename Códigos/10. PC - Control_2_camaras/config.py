"""Configuracion del control con DOS camaras: lo que se puede tocar sin entrar al programa."""

# ---------------- conexion ----------------
PUERTO = "COM4"          # ESP32 de la mano (CP210x), con "5. Mano - ESP32(Receptor)" en MODO CAMARA
                         # (boton CAMARA de la pagina del guante) o con "9. Mano - ESP32 Control_camara"
                         # Si este COM no existe en la PC, el programa usa solo el CP210x
                         # que encuentre (en la PC de Mayra es COM3).
BAUDIOS = 115200

# ---------------- camaras ----------------
# Cada camara se busca por su NOMBRE de Windows (el numero de OpenCV cambia segun lo
# que este enchufado: en esta PC la GoPro aparece como la 8). Tambien se puede poner
# un numero. Al arrancar, el programa lista las camaras que encuentra.
#   "USB3 Video"   = capturadora HDMI con la ZV-1
#   "GoPro Webcam" = GoPro HERO13 por USB (con la app GoPro Webcam abierta)
#   "Iriun Webcam" = celular
# Ubicacion recomendada: A de frente a la palma y B de costado (a 60-90 grados de A).
# ESPEJO solo cambia como se ve (las medidas no dependen de eso).
#
# Las dos al MISMO fps: los cuadros de las dos llegan con el mismo ritmo y la fusion se
# hace con cada cuadro de la camara A usando el ultimo de la B (a lo sumo un cuadro
# de diferencia). La GoPro en modo webcam deberia dar 30 fps, asi que la ZV-1 tambien va
# a 30. Los fps reales de cada una se ven sobre su imagen: si la GoPro da 60 de verdad,
# poner 60 aca (la ZV-1 tambien llega a 60).
FPS = 30
CAMARAS = [
    # (nombre en pantalla, nombre de Windows o numero, ancho, alto, espejo)
    ("A ZV-1",  "USB3 Video",   1280, 720, True),
    ("B GoPro", "GoPro Webcam", 1280, 720, True),
]
# Camaras virtuales que por DirectShow llegan en negro: se abren con Media Foundation.
# Va una parte de su nombre de Windows. Necesita cv2_enumerate_cameras (lo pone el instalador).
CAMARAS_MSMF = ["Camo"]

# ---------------- fusion de las dos vistas ----------------
# Cada medida se promedia entre las camaras que ven la mano, con un peso segun cuanto
# sirve esa vista para esa medida:
#   flexion de los dedos (nudillo, F1) y de la muneca: mejor DE COSTADO (la camara mira
#     a lo ancho de la palma y ve el dedo doblarse de perfil);
#   abduccion, pulgar y lateral de la muneca: mejor DE FRENTE (la camara mira la palma).
# PESO_MINIMO: lo que pesa una vista aunque sea la peor para esa medida (0 = nada).
PESO_MINIMO = 0.15
# Un resultado de una camara mas viejo que esto no se usa (por ejemplo, si una se traba)
EDAD_MAXIMA_S = 0.25

# ---------------- deteccion ----------------
MODELO = "modelos/hand_landmarker.task"
CONFIANZA_DETECCION = 0.6
CONFIANZA_SEGUIMIENTO = 0.5

# ---------------- filtro (One Euro, sobre los grados que se mandan) ----------------
# Menos FILTRO_MIN_CORTE = mas suave pero con mas retardo en movimientos lentos.
# Mas FILTRO_BETA = responde mas rapido en movimientos rapidos (y tiembla mas).
FILTRO_MIN_CORTE = 1.5   # Hz
FILTRO_BETA = 0.01

# La abduccion (F4) no se puede medir con el dedo cerrado: se va apagando entre
# estos dos valores de cierre del nudillo (0 = estirado, 1 = cerrado)
ABDUCCION_CIERRE_DESDE = 0.3
ABDUCCION_CIERRE_HASTA = 0.7

# ---------------- motores ----------------
# Una fila por canal del PCA9685, en orden (0 a 14), igual que el firmware:
#   (codigo, medida de la mano, angulo del robot con la medida en 0, con la medida en 1)
# Medida 0 = articulacion estirada / dedos juntos / pulgar pegado.
# Medida 1 = articulacion cerrada  / dedos separados / pulgar abierto.
# Si un motor se mueve al reves, intercambiar los dos angulos.
# medida None = el motor queda fijo en el primer angulo (muneca por ahora).
# Los angulos tienen que estar dentro de los LIMITES (abajo); el firmware igual recorta.
# Rangos IGUALES a los del modo guante (SERVOS[] de "5. Mano - ESP32(Receptor)", 2026-12-13):
#   estirado de F1 y F3 = 5 (ESTIRADO_DEDOS: en 0 algunos servos se movian solos);
#   pulgar F4 25-95 (en 15 chocaba con la palma); pulgar F3 30-115;
#   abducciones (F4): dedos juntos = 90 y separados = 150, en indice y menique; limites
#   mecanicos de la planilla: if4 0-150, mnf4 50-150 (HOME 90).
# El firmware recorta igual a esos rangos (SERVOS[] y, para F4, LIMITES_F4_CAMARA).
CANALES = [
    ("if3",  "indice_mcp",      5,  90),
    ("if1",  "indice_pipdip",   5, 160),
    # Indice: en el robot la abduccion es hacia 150 (probado con la camara el 2026-12-13: con
    # 90 -> 0 el robot hacia aduccion). El menique tambien abre hacia 150.
    ("if4",  "indice_abd",     90, 150),   # juntos 90 -> separado 150
    ("pf3",  "pulgar_mcp",     30, 115),
    ("pf1",  "pulgar_ip",       5, 140),
    # PF4 sigue cuanto se mete el pulgar delante de la palma (de al lado del indice hasta
    # debajo del menique). Con "pulgar_apertura" el robot iba al reves al oponer.
    ("pf4",  "pulgar_adentro", 25, 95),
    ("mf3",  "medio_mcp",       5,  90),
    ("mf1",  "medio_pipdip",    5, 140),
    ("af3",  "anular_mcp",      5,  85),
    ("af1",  "anular_pipdip",   5, 130),
    ("mnf3", "menique_mcp",     5,  90),
    ("mnf1", "menique_pipdip",  5, 130),
    ("mnf4", "menique_abd",    90, 150),   # juntos 90 -> separado 150
    ("mcb",  None,             90,  90),   # muneca: va aparte (teclas M y W, ver MUNECA abajo)
    ("mcf",  None,             90,  90),
]

# Limites de cada articulacion en grados de comando y HOME: (minimo, maximo, HOME).
# Los mismos que el modo guante, salvo F4 (limites de la planilla, ver arriba).
LIMITES = {
    "if3": (5, 90, 5),    "if1": (5, 160, 5),   "if4": (0, 150, 90),
    "pf3": (30, 115, 30), "pf1": (5, 140, 5),   "pf4": (25, 95, 25),
    "mf3": (5, 90, 5),    "mf1": (5, 140, 5),
    "af3": (5, 85, 5),    "af1": (5, 130, 5),
    "mnf3": (5, 90, 5),   "mnf1": (5, 130, 5),  "mnf4": (50, 150, 90),
    # Muneca: limite de CADA servo del diferencial. Sin medir en la mano nueva: quedan
    # los del receptor (LIMITE_MUNECA_MIN/MAX = 70 y 120). Iguales en el firmware.
    "mcb": (70, 120, 90), "mcf": (70, 120, 90),
}

# ---------------- muneca (diferencial: mcb y mcf) ----------------
# M activa la muneca (toma la posicion de ese momento como "derecha"), M otra vez la
# congela, W la manda a HOME. El antebrazo tiene que quedar quieto.
# Grados del robot por cada grado de la mano (0.5 = la mitad del movimiento):
MUNECA_GANANCIA_FLEXION = 0.5   # adelante / atras
MUNECA_GANANCIA_LATERAL = 0.5   # hacia el menique / hacia el pulgar
# Maximo de cada movimiento del robot, en grados desde el centro (ademas, ningun
# servo pasa su limite: si hace falta se achican los dos movimientos juntos)
MUNECA_MAX_FLEXION = 30
MUNECA_MAX_LATERAL = 30
# Si un movimiento va al reves, poner True. Si al doblar la muneca adelante el robot
# la mueve de costado (y al reves), el servo mcf esta montado en espejo: MUNECA_INVERTIR_MCF.
MUNECA_INVERTIR_FLEXION = False
MUNECA_INVERTIR_LATERAL = False
MUNECA_INVERTIR_MCF = False

# Rango tipico de cada medida de la mano (grados), hasta que se calibre con la tecla C:
#   medida: (valor con la medida en 0, valor con la medida en 1)
RANGOS_POR_DEFECTO = {
    "indice_mcp": (8, 80),    "indice_pipdip": (10, 160),
    "medio_mcp": (8, 80),     "medio_pipdip": (10, 160),
    "anular_mcp": (8, 80),    "anular_pipdip": (10, 160),
    "menique_mcp": (8, 80),   "menique_pipdip": (10, 160),
    "indice_abd": (4, 25),    "menique_abd": (4, 30),
    "pulgar_apertura": (25, 60), "pulgar_mcp": (5, 50), "pulgar_ip": (5, 70),
    # en % del ancho de la palma (no grados): negativo = al costado del indice,
    # positivo = metido delante de la palma hacia el menique
    "pulgar_adentro": (-40, 80),
}
ARCHIVO_CALIBRACION = "calibracion.json"
