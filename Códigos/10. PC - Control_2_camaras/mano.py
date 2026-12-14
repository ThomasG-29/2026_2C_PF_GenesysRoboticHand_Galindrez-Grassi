"""Geometria de la mano: de los 21 puntos de MediaPipe a angulos de articulacion,
y de ahi (con la calibracion) a angulos de comando de cada motor.
Version de dos camaras: suma la fusion de las medidas de las dos vistas (abajo)."""

import json
import math
import os

import numpy as np

import config

# Puntos de MediaPipe Hands (0 = muneca)
#   pulgar 1 CMC, 2 MCP, 3 IP, 4 punta
#   dedos  MCP (nudillo), PIP, DIP, punta
DEDOS = {
    "indice": (5, 6, 7, 8),
    "medio": (9, 10, 11, 12),
    "anular": (13, 14, 15, 16),
    "menique": (17, 18, 19, 20),
}

CONEXIONES = [
    (0, 1), (1, 2), (2, 3), (3, 4),
    (0, 5), (5, 6), (6, 7), (7, 8),
    (5, 9), (9, 10), (10, 11), (11, 12),
    (9, 13), (13, 14), (14, 15), (15, 16),
    (13, 17), (0, 17), (17, 18), (18, 19), (19, 20),
]


def angulo(v1, v2):
    """Angulo entre dos vectores, en grados (0 = misma direccion)."""
    n = np.linalg.norm(v1) * np.linalg.norm(v2)
    if n < 1e-9:
        return 0.0
    return math.degrees(math.acos(float(np.clip(np.dot(v1, v2) / n, -1.0, 1.0))))


def medidas(p):
    """p: array (21, 3) con los puntos 3D de la mano (world landmarks, en metros).
    Devuelve {medida: grados}. Usa angulos entre segmentos, asi no dependen de la
    distancia a la camara ni de si es la mano izquierda o la derecha."""
    m = {}
    muneca = p[0]
    # Plano de la palma: muneca, nudillo del indice y nudillo del menique
    normal = np.cross(p[5] - muneca, p[17] - muneca)
    nn = np.linalg.norm(normal)
    normal = normal / nn if nn > 1e-9 else np.array([0.0, 0.0, 1.0])

    def en_palma(v):
        return v - np.dot(v, normal) * normal

    for nombre, (mcp, pip, dip, punta) in DEDOS.items():
        proximal = p[pip] - p[mcp]
        media = p[dip] - p[pip]
        distal = p[punta] - p[dip]
        # Nudillo (-> F3): cuanto sale la falange proximal del plano de la palma. Asi no
        # se mezcla con la abduccion. Sin signo: la hiperextension cuenta como flexion
        # chica (la calibracion con la mano abierta la absorbe).
        np_ = np.linalg.norm(proximal)
        m[f"{nombre}_mcp"] = math.degrees(math.asin(min(abs(np.dot(proximal, normal)) / np_, 1.0))) if np_ > 1e-9 else 0.0
        m[f"{nombre}_pipdip"] = angulo(proximal, media) + angulo(media, distal)   # -> F1

    # Abduccion: angulo entre dedos vecinos, proyectados sobre el plano de la palma
    m["indice_abd"] = angulo(en_palma(p[6] - p[5]), en_palma(p[10] - p[9]))
    m["menique_abd"] = angulo(en_palma(p[18] - p[17]), en_palma(p[14] - p[13]))

    # Pulgar
    m["pulgar_apertura"] = angulo(p[2] - p[1], p[5] - muneca)   # metacarpo del pulgar vs el del indice
    # Cruce (-> PF4): cuanto avanzo la articulacion IP del pulgar (punto 3) a lo ancho de la
    # palma, desde el nudillo del indice hacia el del menique, en % del ancho de la palma.
    #   pulgar al costado del indice: negativo (~ -40)   frente al indice: ~ 0
    #   frente al medio / anular: sube de a poco         debajo del menique: el maximo
    # Crece parejo en todo el recorrido (la distancia a la base del menique solo cambiaba
    # cerca del final). Se usa la IP y no la punta para que doblar la punta (PF1) no cuente.
    eje = p[17] - p[5]
    ancho = np.linalg.norm(eje)
    m["pulgar_adentro"] = 100.0 * np.dot(p[3] - p[5], eje) / ancho ** 2 if ancho > 1e-9 else 0.0
    m["pulgar_mcp"] = angulo(p[2] - p[1], p[3] - p[2])
    m["pulgar_ip"] = angulo(p[3] - p[2], p[4] - p[3])
    return m


# ---------------- calibracion ----------------
def _ruta(nombre):
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), nombre)


def cargar_rangos():
    """Rangos {medida: (v0, v1)}: los por defecto, pisados por los de calibracion.json."""
    rangos = {k: tuple(v) for k, v in config.RANGOS_POR_DEFECTO.items()}
    try:
        with open(_ruta(config.ARCHIVO_CALIBRACION), encoding="utf-8") as f:
            guardados = json.load(f)
        for k, v in guardados.items():
            if k in rangos and len(v) == 2:
                v0, v1 = float(v[0]), float(v[1])
                if v1 <= v0:
                    # Todas las medidas crecen al cerrar / separar: un rango al reves es una
                    # calibracion mal hecha y moveria el robot al reves (2026-12-13: las
                    # abducciones habian quedado asi). Se usa el rango por defecto.
                    print(f"calibracion.json: {k} esta al reves ({v0:.1f} -> {v1:.1f}), "
                          f"se usa el rango por defecto. Repetir la calibracion (tecla C).")
                    continue
                rangos[k] = (v0, v1)
        return rangos, True
    except (OSError, ValueError):
        return rangos, False


def guardar_rangos(rangos):
    with open(_ruta(config.ARCHIVO_CALIBRACION), "w", encoding="utf-8") as f:
        json.dump({k: [round(v[0], 1), round(v[1], 1)] for k, v in rangos.items()}, f, indent=2)


# Fases de la calibracion guiada: (titulo, instruccion, medidas que fija, 0 o 1)
FASES_CALIBRACION = [
    ("MANO ABIERTA", "Dedos estirados y JUNTOS, pulgar pegado al indice",
     list(config.RANGOS_POR_DEFECTO.keys()), 0),
    ("PUNO", "Puno cerrado, pulgar doblado por encima de los dedos",
     [f"{d}_{a}" for d in DEDOS for a in ("mcp", "pipdip")] + ["pulgar_mcp", "pulgar_ip"], 1),
    ("MANO SEPARADA", "Dedos estirados y bien SEPARADOS, pulgar bien abierto",
     ["indice_abd", "menique_abd", "pulgar_apertura"], 1),
    ("PULGAR EN OPOSICION", "Dedos estirados, pulgar cruzado delante de la palma tocando la base del menique",
     ["pulgar_adentro"], 1),
]
RANGO_MINIMO = 5.0   # grados (o %): si una medida casi no cambio, se deja el rango por defecto


def aplicar_calibracion(rangos, valores_fase):
    """valores_fase: lista (una por fase) de {medida: mediana}. Devuelve (rangos, avisos)."""
    nuevos = dict(rangos)
    extremos = {k: list(v) for k, v in rangos.items()}
    for (titulo, _, lista, extremo), valores in zip(FASES_CALIBRACION, valores_fase):
        for k in lista:
            if k in valores:
                extremos[k][extremo] = valores[k]
    avisos = []
    for k, (v0, v1) in extremos.items():
        if v1 - v0 >= RANGO_MINIMO:
            nuevos[k] = (v0, v1)
        elif v1 < v0:
            # Todas las medidas crecen de la fase "0" a la "1" (dedos juntos -> separados, estirado
            # -> cerrado). Al reves = postura mal hecha o mal vista: aceptarlo invertiria el robot.
            avisos.append(f"{k}: dio al reves ({v0:.1f} -> {v1:.1f}), queda el rango anterior: repetir la postura")
        else:
            avisos.append(f"{k}: cambio solo {abs(v1 - v0):.1f} grados, queda el rango anterior")
    return nuevos, avisos


# ---------------- de la mano al robot ----------------
def normalizar(valor, rango):
    v0, v1 = rango
    if abs(v1 - v0) < 1e-6:
        return 0.0
    return min(max((valor - v0) / (v1 - v0), 0.0), 1.0)


def comandos(med, rangos):
    """De las medidas de la mano a los 15 angulos de comando (en el orden de los canales)."""
    norm = {k: normalizar(v, rangos[k]) for k, v in med.items() if k in rangos}

    # La abduccion se apaga al cerrar el dedo (con el dedo cerrado no se puede medir)
    d0, d1 = config.ABDUCCION_CIERRE_DESDE, config.ABDUCCION_CIERRE_HASTA
    for abd, mcp in (("indice_abd", "indice_mcp"), ("menique_abd", "menique_mcp")):
        if abd in norm and mcp in norm:
            factor = min(max((d1 - norm[mcp]) / (d1 - d0), 0.0), 1.0)
            norm[abd] *= factor

    salida = []
    for codigo, medida, r0, r1 in config.CANALES:
        lo, hi, home = config.LIMITES[codigo]
        if medida is None or medida not in norm:
            a = r0 if medida is None else home
        else:
            a = r0 + norm[medida] * (r1 - r0)
        salida.append(min(max(a, lo), hi))
    return salida


def comandos_home():
    return [config.LIMITES[c][2] for c, *_ in config.CANALES]


# ---------------- muneca ----------------
# Con una sola camara y sin ver el antebrazo, la muneca se mide RELATIVA: al activarla
# (tecla M) se guarda la orientacion de la mano como "muneca derecha" y despues se mide
# cuanto giro la mano desde ahi. Por eso el antebrazo tiene que quedarse quieto
# (apoyado en la mesa): si se mueve el brazo entero, el robot lo toma como muneca.
def orientacion(p):
    """Ejes de la mano (matriz 3x3, columnas x, y, z):
    y = de la muneca al nudillo del medio (hacia los dedos)
    x = del nudillo del indice al del menique (a lo ancho de la palma)
    z = perpendicular a la palma."""
    y = p[9] - p[0]
    y = y / max(np.linalg.norm(y), 1e-9)
    x = p[17] - p[5]
    x = x - np.dot(x, y) * y
    x = x / max(np.linalg.norm(x), 1e-9)
    return np.column_stack([x, y, np.cross(x, y)])


def angulos_muneca(referencia, actual, signo=1):
    """Cuanto giro la mano desde la referencia, en grados: (flexion, lateral).
    Usa solo hacia donde apunta la mano (eje y), asi la pronacion (girar el antebrazo)
    no mueve nada. lateral > 0 = hacia el menique. El signo de la flexion depende de si
    la imagen esta espejada: signo = signo_mano(lado) lo deja igual en las dos camaras."""
    a, b, c = referencia.T @ actual[:, 1]      # eje de los dedos visto desde la referencia
    flexion = signo * math.degrees(math.atan2(c, b))
    lateral = math.degrees(math.atan2(a, b))
    return flexion, lateral


def signo_mano(lado):
    """MediaPipe dice "Right"/"Left" segun como se ve la mano en la imagen: una camara
    espejada y una sin espejar dan lados distintos para la misma mano, y tambien el eje z
    de orientacion() queda dado vuelta. Multiplicar la flexion por esto lo compensa."""
    return 1 if lado == "Right" else -1


# ---------------- fusion de dos camaras ----------------
def grupo_vista(medida):
    """Que vista sirve para cada medida: "costado" (flexiones en el plano del dedo) o
    "frente" (movimientos en el plano de la palma y el pulgar)."""
    if medida.startswith("pulgar") or medida.endswith("_abd") or medida == "muneca_lateral":
        return "frente"
    return "costado"


def pesos_vista(puntos_imagen):
    """Pesos de una camara para cada grupo, segun como ve la mano.
    puntos_imagen: (21, 3) en pixeles (x, y, z*ancho), ejes de la camara (z = hacia adelante).
    De costado: el eje a lo ancho de la palma apunta a la camara. De frente: la normal
    de la palma apunta a la camara."""
    ejes = orientacion(puntos_imagen)
    costado = float(abs(ejes[2, 0]))   # componente z (hacia la camara) del eje x de la mano
    frente = float(abs(ejes[2, 2]))    # componente z de la normal de la palma
    m = config.PESO_MINIMO
    return {"costado": m + (1 - m) * costado, "frente": m + (1 - m) * frente}


def fusionar(vistas):
    """vistas: lista de (medidas, pesos) de cada camara que ve la mano. Promedio pesado
    de cada medida (si la ve una sola camara, queda la suya)."""
    suma, total = {}, {}
    for med, pesos in vistas:
        for k, v in med.items():
            w = pesos[grupo_vista(k)]
            suma[k] = suma.get(k, 0.0) + w * v
            total[k] = total.get(k, 0.0) + w
    return {k: suma[k] / total[k] for k in suma if total[k] > 0}


def muneca_servos(flexion, lateral):
    """De los angulos de la muneca del robot (grados desde el centro) a los dos servos del
    diferencial, con la convencion del receptor:
        mcb = centro + flexion + lateral        mcf = centro - flexion + lateral
    Si algun servo pasaria su limite, se achican los dos movimientos en la misma
    proporcion (se mantiene la direccion). Devuelve (mcb, mcf, flexion, lateral) reales."""
    lo_b, hi_b, centro = config.LIMITES["mcb"]
    lo_f, hi_f, _ = config.LIMITES["mcf"]
    d_b = flexion + lateral
    d_f = (-flexion + lateral) * (-1 if config.MUNECA_INVERTIR_MCF else 1)
    escala = 1.0
    for d, lo, hi in ((d_b, lo_b, hi_b), (d_f, lo_f, hi_f)):
        if d > 0 and centro + d > hi:
            escala = min(escala, (hi - centro) / d)
        elif d < 0 and centro + d < lo:
            escala = min(escala, (lo - centro) / d)
    escala = max(escala, 0.0)
    return centro + escala * d_b, centro + escala * d_f, escala * flexion, escala * lateral


# ---------------- filtro One Euro ----------------
class FiltroOneEuro:
    """Filtro pasa bajos que se adapta a la velocidad: suave quieto, rapido moviendose
    (Casiez et al., 2012)."""

    def __init__(self, min_corte=1.5, beta=0.01, d_corte=1.0):
        self.min_corte, self.beta, self.d_corte = min_corte, beta, d_corte
        self.x = None
        self.dx = 0.0

    @staticmethod
    def _alfa(corte, dt):
        tau = 1.0 / (2 * math.pi * corte)
        return 1.0 / (1.0 + tau / dt)

    def reiniciar(self):
        self.x = None
        self.dx = 0.0

    def __call__(self, x, dt):
        if self.x is None or dt <= 0:
            self.x = x
            return x
        dx = (x - self.x) / dt
        a_d = self._alfa(self.d_corte, dt)
        self.dx = a_d * dx + (1 - a_d) * self.dx
        corte = self.min_corte + self.beta * abs(self.dx)
        a = self._alfa(corte, dt)
        self.x = a * x + (1 - a) * self.x
        return self.x
