// =====================================================================
// PRUEBA DE COMPENSACION F3 -> F1 (dedo indice) - Arduino Uno + PCA9685
// =====================================================================
// Los hilos de F1 cruzan la articulacion del nudillo (MCP). Al cerrar F3 con
// el motor de F1 quieto, el resorte de apertura de F1 se estira y el motor de
// F3 tiene que vencerlo. La compensacion hace que el motor de F1 acompane:
//
//     servo F1 = base F1 + offset(servo F3)
//
// offset() es una tabla con 3 puntos (F3 en 0, 45 y 90) interpolada en linea
// recta. Arranca con el valor estimado del informe (c = 0,40 -> 18 y 36) y se
// calibra con este mismo programa (ensayo M1 del informe "Mecanica de tendones").
//
// CONEXION: PCA9685 al Uno por I2C (SDA = A4, SCL = A5, VCC = 5 V del Uno).
//   Los servos se alimentan desde V+ del PCA con la fuente de 5 V.
//   GND de la fuente, del PCA y del Uno unidos.
//
// MONITOR SERIE a 115200, con "Nueva linea". Comandos (escribir ? para verlos):
//   f3 45     objetivo de F3 (0 a 90)           f1 20   base de F1 (0 a 180)
//   c 1 / c 0 compensacion encendida / apagada  k 0.4   tabla recta con ese coeficiente
//   + / -     sube / baja F1 5 grados (ajuste manual para calibrar); +1, -2, etc.
//   g         guarda el offset actual de F1 como punto de la tabla (con F3 en 45 o 90)
//   b         barrido de F3: 0 -> 90 -> 0 despacio, con la compensacion como este
//   t         muestra la tabla    r  vuelve a la tabla estimada
//   0         todo a cero (HOME)  x  servos sueltos (sin pulso)
//
// CALIBRACION (ensayo M1), con el resorte de apertura de F1 a la vista:
//   1) "c 0" y "0". Medir el largo del resorte con el dedo estirado (32,7 mm).
//   2) "f3 90". El resorte se estira (39 mm).
//   3) Subir F1 con "+" (de a 5) y "+1" (de a 1) hasta que el resorte vuelva al
//      largo del paso 1. Si antes de eso F1 o F2 empiezan a doblarse, volver
//      1 o 2 grados atras: ese es el limite.
//   4) "g" guarda ese offset para F3 = 90.
//   5) "0", "f3 45" y repetir 3) y 4) para el punto de F3 = 45.
//   6) "c 1" y "b": con el barrido, el dedo tiene que quedar estirado y el
//      resorte casi sin cambiar de largo.
// La tabla queda guardada en la EEPROM del Uno.
// =====================================================================

#include <Wire.h>
#include <EEPROM.h>
#include <Adafruit_PWMServoDriver.h>

// ---------------- configuracion ----------------
// Canales del PCA9685 (los mismos del receptor: S2 = flex indice, S7 = nudillo indice)
const uint8_t CANAL_F1 = 1;
const uint8_t CANAL_F3 = 6;

// Pulso de los servos de los dedos: igual que DEDOS_MIN_US / DEDOS_MAX_US del
// receptor, para que los grados (y la tabla) valgan igual en los dos programas.
const float MIN_US = 600.0;
const float MAX_US = 2400.0;

const float F1_MIN = 0.0, F1_MAX = 180.0;   // rango calibrado del indice
const float F3_MIN = 0.0, F3_MAX = 90.0;

const float VELOCIDAD = 60.0;        // grados por segundo de las rampas
const unsigned long PERIODO_MS = 10; // actualizacion de los servos (100 Hz)

// Tabla de compensacion: offset de F1 (grados de comando) para F3 = 0, 45, 90
const float TABLA_U3[3] = {0.0, 45.0, 90.0};
const float TABLA_ESTIMADA[3] = {0.0, 18.0, 36.0};   // c = 0,40 (informe)
float tablaOff[3];

const uint16_t EEPROM_MAGICO = 0xC0F1;   // marca de "tabla guardada"
const int EEPROM_DIR = 0;

// ---------------- estado ----------------
Adafruit_PWMServoDriver pca(0x40);

bool compensar = true;
bool sueltos = false;
float u3Obj = 0, u1BaseObj = 0;   // objetivos
float u3Act = 0, u1BaseAct = 0;   // valores actuales (con rampa)
float ajusteManual = 0;           // grados extra en F1 para calibrar
float u1Enviado = 0;
bool avisoSaturacion = false;

// barrido: 0 = no, 1 = subiendo, 2 = pausa arriba, 3 = bajando
uint8_t faseBarrido = 0;
unsigned long tPausa = 0;

unsigned long tUltimo = 0;
char linea[24];
uint8_t largoLinea = 0;

// ---------------- servos ----------------
void escribirServo(uint8_t canal, float angulo) {
  angulo = constrain(angulo, 0.0, 180.0);
  float us = MIN_US + angulo * (MAX_US - MIN_US) / 180.0;
  pca.setPWM(canal, 0, (uint16_t)(us * 4096.0 / 20000.0 + 0.5));
}

void soltarServos() {
  pca.setPWM(CANAL_F1, 0, 4096);   // 4096 = salida siempre apagada
  pca.setPWM(CANAL_F3, 0, 4096);
  sueltos = true;
}

// offset de F1 para un angulo de F3, interpolando la tabla
float offsetTabla(float u3) {
  if (u3 <= TABLA_U3[1]) {
    return tablaOff[0] + (tablaOff[1] - tablaOff[0]) * (u3 - TABLA_U3[0]) / (TABLA_U3[1] - TABLA_U3[0]);
  }
  return tablaOff[1] + (tablaOff[2] - tablaOff[1]) * (u3 - TABLA_U3[1]) / (TABLA_U3[2] - TABLA_U3[1]);
}

float offsetActual() {
  return (compensar ? offsetTabla(u3Act) : 0.0) + ajusteManual;
}

float rampa(float actual, float objetivo, float paso) {
  if (objetivo > actual + paso) return actual + paso;
  if (objetivo < actual - paso) return actual - paso;
  return objetivo;
}

// ---------------- EEPROM ----------------
void guardarTabla() {
  EEPROM.put(EEPROM_DIR, EEPROM_MAGICO);
  EEPROM.put(EEPROM_DIR + 2, tablaOff);
}

void cargarTabla() {
  uint16_t magico = 0;
  EEPROM.get(EEPROM_DIR, magico);
  if (magico == EEPROM_MAGICO) {
    EEPROM.get(EEPROM_DIR + 2, tablaOff);
    Serial.println(F("Tabla cargada de la EEPROM."));
  } else {
    for (uint8_t i = 0; i < 3; i++) tablaOff[i] = TABLA_ESTIMADA[i];
    Serial.println(F("Sin tabla guardada: uso la estimada (c = 0,40)."));
  }
}

// ---------------- mensajes ----------------
void mostrarTabla() {
  Serial.println(F("Tabla de compensacion (offset de F1 segun F3):"));
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(F("  F3 = "));
    Serial.print(TABLA_U3[i], 0);
    Serial.print(F("  ->  offset F1 = "));
    Serial.println(tablaOff[i], 1);
  }
  Serial.print(F("  coeficiente equivalente a F3 = 90: c = "));
  Serial.println(tablaOff[2] / TABLA_U3[2], 3);
}

void mostrarEstado() {
  Serial.print(F("F3 = "));
  Serial.print(u3Obj, 1);
  Serial.print(F(" | base F1 = "));
  Serial.print(u1BaseObj, 1);
  Serial.print(F(" | compensacion "));
  Serial.print(compensar ? F("ON") : F("OFF"));
  Serial.print(F(" | ajuste manual = "));
  Serial.print(ajusteManual, 1);
  Serial.print(F(" | offset total = "));
  float off = (compensar ? offsetTabla(u3Obj) : 0.0) + ajusteManual;
  Serial.print(off, 1);
  Serial.print(F(" | servo F1 = "));
  Serial.println(constrain(u1BaseObj + off, F1_MIN, F1_MAX), 1);
}

void mostrarAyuda() {
  Serial.println(F("Comandos:"));
  Serial.println(F("  f3 <0-90>   objetivo de F3          f1 <0-180>  base de F1"));
  Serial.println(F("  c 1 / c 0   compensacion ON / OFF   k <coef>    tabla recta (ej: k 0.4)"));
  Serial.println(F("  + / -       F1 +5 / -5 (ajuste)     +1, -2 ...  ajuste fino"));
  Serial.println(F("  g           guardar offset actual en la tabla (F3 en 45 o 90)"));
  Serial.println(F("  b           barrido F3 0 -> 90 -> 0"));
  Serial.println(F("  t  tabla    r  tabla estimada    0  HOME    x  servos sueltos    ?  ayuda"));
}

// ---------------- comandos ----------------
void procesarLinea(char *s) {
  while (*s == ' ') s++;
  if (*s == '\0') return;

  // cualquier comando de movimiento vuelve a poner pulso
  if (*s != 'x' && *s != 't' && *s != '?' && sueltos) {
    sueltos = false;
    Serial.println(F("Servos con pulso otra vez."));
  }

  if (s[0] == 'f' && s[1] == '3') {
    u3Obj = constrain(atof(s + 2), F3_MIN, F3_MAX);
    faseBarrido = 0;
  } else if (s[0] == 'f' && s[1] == '1') {
    u1BaseObj = constrain(atof(s + 2), F1_MIN, F1_MAX);
  } else if (s[0] == 'c') {
    compensar = atoi(s + 1) != 0;
  } else if (s[0] == 'k') {
    float c = atof(s + 1);
    for (uint8_t i = 0; i < 3; i++) tablaOff[i] = c * TABLA_U3[i];
    guardarTabla();
    mostrarTabla();
  } else if (s[0] == '+' || s[0] == '-') {
    float paso = (s[1] == '\0') ? 5.0 : atof(s + 1);
    ajusteManual += (s[0] == '+') ? paso : -paso;
  } else if (s[0] == 'g') {
    int8_t idx = -1;
    for (uint8_t i = 1; i < 3; i++) {
      if (fabs(u3Act - TABLA_U3[i]) < 1.0) idx = i;
    }
    if (idx < 0) {
      Serial.println(F("Para guardar, F3 tiene que estar en 45 o en 90 (y haber llegado)."));
    } else {
      tablaOff[idx] = offsetActual();
      ajusteManual = 0;
      guardarTabla();
      Serial.print(F("Guardado: F3 = "));
      Serial.print(TABLA_U3[idx], 0);
      Serial.print(F(" -> offset F1 = "));
      Serial.println(tablaOff[idx], 1);
      mostrarTabla();
    }
  } else if (s[0] == 'b') {
    faseBarrido = 1;
    u3Obj = F3_MAX;
    Serial.println(F("Barrido: F3 sube a 90, pausa 2 s y vuelve a 0."));
  } else if (s[0] == 't') {
    mostrarTabla();
    return;
  } else if (s[0] == 'r') {
    for (uint8_t i = 0; i < 3; i++) tablaOff[i] = TABLA_ESTIMADA[i];
    guardarTabla();
    mostrarTabla();
  } else if (s[0] == '0') {
    u3Obj = 0;
    u1BaseObj = 0;
    ajusteManual = 0;
    faseBarrido = 0;
  } else if (s[0] == 'x') {
    soltarServos();
    faseBarrido = 0;
    Serial.println(F("Servos sueltos. Cualquier comando de movimiento los vuelve a activar."));
    return;
  } else if (s[0] == '?' || s[0] == 'h') {
    mostrarAyuda();
    return;
  } else {
    Serial.println(F("Comando desconocido. Escribir ? para la ayuda."));
    return;
  }
  avisoSaturacion = false;
  mostrarEstado();
}

void leerSerie() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (largoLinea > 0) {
        linea[largoLinea] = '\0';
        procesarLinea(linea);
        largoLinea = 0;
      }
    } else if (largoLinea < sizeof(linea) - 1) {
      linea[largoLinea++] = ch;
    }
  }
}

// ---------------- programa ----------------
void setup() {
  Serial.begin(115200);
  pca.begin();
  pca.setPWMFreq(50);
  delay(10);

  Serial.println(F("\nPrueba de compensacion F3 -> F1 (indice)"));
  cargarTabla();
  mostrarTabla();
  mostrarAyuda();

  escribirServo(CANAL_F3, 0);   // HOME: dedo estirado
  escribirServo(CANAL_F1, 0);
  tUltimo = millis();
}

void loop() {
  leerSerie();

  unsigned long ahora = millis();
  if (ahora - tUltimo < PERIODO_MS) return;
  float dt = (ahora - tUltimo) / 1000.0;
  tUltimo = ahora;

  // barrido
  if (faseBarrido == 1 && u3Act >= F3_MAX - 0.01) {
    faseBarrido = 2;
    tPausa = ahora;
  } else if (faseBarrido == 2 && ahora - tPausa > 2000) {
    faseBarrido = 3;
    u3Obj = F3_MIN;
  } else if (faseBarrido == 3 && u3Act <= F3_MIN + 0.01) {
    faseBarrido = 0;
    Serial.println(F("Fin del barrido."));
  }

  // rampas: F3 y la base de F1 se mueven a VELOCIDAD; el offset sigue a F3
  // en el mismo instante, asi el motor de F1 acompana durante el movimiento
  float paso = VELOCIDAD * dt;
  u3Act = rampa(u3Act, u3Obj, paso);
  u1BaseAct = rampa(u1BaseAct, u1BaseObj, paso);

  float u1 = u1BaseAct + offsetActual();
  if ((u1 > F1_MAX || u1 < F1_MIN) && !avisoSaturacion) {
    Serial.println(F("Aviso: F1 llego al limite de su rango; la compensacion queda recortada."));
    avisoSaturacion = true;
  }
  u1 = constrain(u1, F1_MIN, F1_MAX);
  u1Enviado = u1;

  if (!sueltos) {
    escribirServo(CANAL_F3, u3Act);
    escribirServo(CANAL_F1, u1);
  }
}
