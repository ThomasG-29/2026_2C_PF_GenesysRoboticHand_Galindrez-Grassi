// =====================================================================
// PRUEBA DE COMPENSACION F3 -> F1 (dedo indice) - ESP32 + PCA9685
// =====================================================================
// Corre en el mismo ESP32 de la mano (circuito "Circuito mano robot"). Para
// volver al programa normal, grabar de nuevo "5. Mano - ESP32(Receptor)".
// Este programa guarda su tabla en la memoria NVS con el nombre "compF1" y NO
// toca la calibracion del receptor (NVS "mano"), asi que al volver al receptor
// la calibracion sigue ahi.
//
// Los hilos de F1 cruzan la articulacion del nudillo (MCP). Al cerrar F3 con
// el motor de F1 quieto, el resorte de apertura de F1 se estira y el motor de
// F3 tiene que vencerlo. La compensacion hace que el motor de F1 acompane:
//
//     servo F1 = base F1 + offset(servo F3)
//
// offset() es una tabla con 3 puntos (F3 en 0, 45 y 90) interpolada en linea
// recta. Arranca con lo medido en el indice (c = 1,4 -> 63 y 126) y se puede
// recalibrar con este mismo programa (ensayo M1 del informe "Mecanica de tendones").
//
// SERVOS en el PCA9685:
//   indice: canal 0 = F3 (nudillo), canal 1 = F1, canal 2 = F4 (abduccion)
//   pulgar: canal 3 = P3 (nudillo), canal 4 = P1 (flexion), canal 5 = P4 (apertura, MG92B)
//
// MONITOR SERIE a 115200, con "Nueva linea". Comandos (escribir ? para verlos):
//   INDICE
//   f3 45     objetivo de F3 (0 a 90)           f1 20   base de F1 (0 a 180)
//   f1 +5 / f3 -10 / f4 +5   con signo: suma o resta al valor actual
//   l1 190    limite de F1 entre 180 y 200 (pulso ampliado hasta 2600 us, mas recorrido)
//   f4 30     abduccion (0 a 120)
//   c 1 / c 0 compensacion encendida / apagada  k 0.4   tabla recta con ese coeficiente
//   + / -     sube / baja F1 5 grados (ajuste manual para calibrar); +1, -2, etc.
//   g         guarda el offset actual de F1 como punto de la tabla (con F3 en 45 o 90)
//   b         barrido de F3: 0 -> 90 -> 0 despacio, con la compensacion como este
//   PULGAR
//   p3 90 / p1 120 / p4 60   nudillo (30-180), flexion (0-180), apertura (15-95); +/- relativo
//   p4 h0                    apertura por debajo del HOME (0-15), solo habilitada a mano
//   bp3 / bp1 / bp4          barrido de ese motor por todo su rango, ida y vuelta
//   sec                      secuencia del pulgar a 350 grados/s: HOME, P4 90, P3 100, P1 120,
//                            P1 20, P3 50, P1 120, HOME (sec otra vez o cualquier comando: corta)
//   cp 1 / cp 0              compensacion apertura -> nudillo del receptor ON / OFF (arranca OFF)
//   kp 0.43                  coeficiente de esa compensacion (se guarda solo en este programa)
//   GENERALES
//   s 20      velocidad de las rampas en grados por segundo (5 a 120; arranca en 60)
//   m         monitor: imprime posiciones y tension cada 0,25 s (m otra vez: apaga)
//   t         tabla    r  tabla estimada    v  tension (actual y minima desde el ultimo v)
//   0         todo a cero (HOME)            x  servos sueltos (sin pulso)
//
// FUERZA: no hay medicion de corriente. La tension de los servos (GPIO34) baja cuando un
// motor hace mucha fuerza o se traba: los barridos informan la tension minima del recorrido
// y "m" la muestra en vivo. Comparar con la tension en reposo (unos 5,1 V).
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
// =====================================================================

#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_PWMServoDriver.h>

// ---------------- configuracion ----------------
const uint8_t CANAL_F3 = 0;   // nudillo
const uint8_t CANAL_F1 = 1;   // punta (F1-F2)
const uint8_t CANAL_F4 = 2;   // abduccion
const uint8_t CANAL_P3 = 3;   // pulgar: nudillo
const uint8_t CANAL_P1 = 4;   // pulgar: flexion (punta)
const uint8_t CANAL_P4 = 5;   // pulgar: apertura (MG90S nuevo, engranajes metalicos)

// Pulso de los servos: igual que DEDOS_MIN_US / DEDOS_MAX_US del receptor, para
// que los grados (y la tabla) valgan igual en los dos programas.
const float MIN_US = 600.0f;
const float MAX_US = 2400.0f;
// P4 tiene el MG90S calibrado en "Prueba servos PCA esp32": 0 = 500 us, 180 = 2660 us
// (12 us por grado): HOME 15 = 680 us, maximo 95 = 1640 us.
const float P4_MIN_US = 500.0f;
const float P4_MAX_US = 2660.0f;

const float F1_MIN = 0;                 // rangos calibrados del indice
// Limite superior de F1 (grados de comando, 10 us por grado: 180 = 2400 us). Se puede
// subir con "l1" hasta F1_LIMITE_ABS (200 = 2600 us, el pulso ampliado del MG90S) para
// darle mas recorrido; se guarda en la memoria.
const float F1_LIMITE_INICIAL = 180;
const float F1_LIMITE_ABS = 200;
float limiteF1 = F1_LIMITE_INICIAL;
const float F3_MIN = 0, F3_MAX = 90;
const float F4_MIN = 0, F4_MAX = 120;
const float F4_HOME = 0;                // 0 = dedos juntos

// Pulgar: rangos calibrados en el receptor (SERVOS[] de "5. Mano - ESP32(Receptor)")
const float P3_MIN = 30, P3_MAX = 180;   // nudillo (30 = extendido: es su HOME)
const float P1_MIN = 0, P1_MAX = 180;   // flexion
// Apertura con el MG90S nuevo: 15 = pegado a la palma (HOME), 95 = maximo.
// "p4 90" se mueve entre 15 y 95; por debajo de 15 solo con "p4 h<0-15>" (ej: p4 h0).
const float P4_MIN = 15, P4_MAX = 95;
const float P4_HOME = 15;
const float P4_MIN_MANUAL = 0;          // piso de "p4 h"
// Compensacion del receptor: servo nudillo = P3 + K x max(P4 - 11 - ZONA, 0)
const float P4_ZONA_SIN_COMP = 30.0f;
const float K_PULGAR_INICIAL = 0.43f;
const float K_PULGAR_MAXIMO = 2.0f;

const float VELOCIDAD = 60.0f;          // grados por segundo de las rampas (inicial)
const float VELOCIDAD_MIN = 5.0f, VELOCIDAD_MAX = 120.0f;
const uint32_t PERIODO_MS = 10;         // actualizacion de los servos (100 Hz)

// Secuencia del pulgar ("sec"): cada paso arranca cuando todos los motores llegaron
// y pasaron PAUSA_SECUENCIA_MS quietos (para que el servo real alcance al comando).
const float VEL_SECUENCIA = 150.0f;     // grados por segundo
const uint32_t PAUSA_SECUENCIA_MS = 300;
struct PasoSecuencia { char motor; float valor; };   // 'H' = HOME de todo
const PasoSecuencia SECUENCIA[] = {
  {'H', 0}, {'4', 90}, {'3', 100}, {'1', 120}, {'1', 20}, {'3', 50},{'4', 50}, {'1', 120}, {'H', 0}
};
const uint8_t PASOS_SECUENCIA = sizeof(SECUENCIA) / sizeof(SECUENCIA[0]);

// Tabla de compensacion: offset de F1 (grados de comando) para F3 = 0, 45, 90
const float TABLA_U3[3] = {0.0f, 45.0f, 90.0f};
// Medido en el indice (2026-11-22): con F3 en 90, F1 tuvo que acompanar 126 grados
// para que el resorte volviera a su largo sin cerrar F1-F2 -> c = 1,4. El punto de 45
// es interpolado: falta medirlo (f3 45, ajustar con + / -, g).
const float TABLA_ESTIMADA[3] = {0.0f, 63.0f, 126.0f};
float tablaOff[3];

// I2C y PCA9685 (igual que el receptor)
#define I2C_SDA 21
#define I2C_SCL 22
#define PCA_DIRECCION    0x40
#define PCA_MODE1        0x00
#define PCA_PRESCALE     0xFE
#define PCA_MODE1_SLEEP  0x10
#define PCA_MODE1_EXTCLK 0x40

// Proteccion por baja tension (igual que el receptor: modulo 0-25 V en GPIO34)
#define PIN_TENSION        34
#define DIVISOR_TENSION    ((30000.0f + 7500.0f) / 7500.0f)
#define TENSION_CORTE      3.9f    // V: servos sueltos para que no salten
#define TENSION_RECUPERADA 4.8f    // V: por encima se puede volver con "0"
#define TENSION_SIN_DIVISOR 2.0f   // V: menos que esto = divisor desconectado

// ---------------- estado ----------------
Adafruit_PWMServoDriver pca(PCA_DIRECCION);
Preferences memoria;

bool compensar = true;
bool sueltos = false;
float u3Obj = 0, u1BaseObj = 0, u4Obj = F4_HOME;   // objetivos
float u3Act = 0, u1BaseAct = 0, u4Act = F4_HOME;   // actuales (con rampa)
float ajusteManual = 0;                             // grados extra en F1 para calibrar
bool avisoSaturacion = false;

// pulgar
float p3Obj = P3_MIN, p1Obj = 0, p4Obj = P4_HOME;
float p3Act = P3_MIN, p1Act = 0, p4Act = P4_HOME;
bool compPulgar = false;
float kPulgar = K_PULGAR_INICIAL;
bool avisoSatPulgar = false;
bool homeApertura = false;   // HOME: la apertura vuelve cuando nudillo y flexion ya estan en 0

float velocidad = VELOCIDAD;
bool monitorActivo = false;

// secuencia del pulgar
int8_t pasoSecuencia = -1;   // -1 = no corre
uint32_t tQuieto = 0, tInicioSecuencia = 0;
float velocidadAntesSecuencia = VELOCIDAD;
float tensionMinSecuencia = 99;

// barrido: cualquier motor, de su minimo al maximo y vuelta
uint8_t faseBarrido = 0;   // 0 = no, 1 = subiendo, 2 = pausa arriba, 3 = bajando
uint32_t tPausa = 0;
float *barridoObj = nullptr, *barridoAct = nullptr;
float barridoMin = 0, barridoMax = 0;
const char *barridoNombre = "";
float tensionMinBarrido = 99;
float tensionMin = 99;     // minima desde el ultimo "v"

float factorTension = 1.0f;
float tension = 0;
bool divisorConectado = false;
bool corteTension = false;
int prescaleEsperado = -1;

uint32_t tUltimo = 0;
char linea[32];
uint8_t largoLinea = 0;

// ---------------- PCA9685 ----------------
void resetSoftwarePCA() {
  Wire.beginTransmission(0x00);
  Wire.write(0x06);
  Wire.endTransmission();
  delay(2);
}

int leerRegistroPCA(uint8_t reg) {
  Wire.beginTransmission(PCA_DIRECCION);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return -1;
  if (Wire.requestFrom(PCA_DIRECCION, 1) != 1) return -1;
  return Wire.read();
}

void configurarPCA() {
  resetSoftwarePCA();
  pca.begin();
  pca.setPWMFreq(50);
  delay(10);
  for (int canal = 0; canal < 16; canal++) pca.setPWM(canal, 0, 4096);   // todos sin pulso
  prescaleEsperado = leerRegistroPCA(PCA_PRESCALE);
}

void escribirServo(uint8_t canal, float angulo, float maximo = 180.0f) {
  angulo = constrain(angulo, 0.0f, maximo);
  float usMin = (canal == CANAL_P4) ? P4_MIN_US : MIN_US;
  float usMax = (canal == CANAL_P4) ? P4_MAX_US : MAX_US;
  float us = usMin + angulo * (usMax - usMin) / 180.0f;
  pca.setPWM(canal, 0, (uint16_t)lroundf(us * 4096.0f / 20000.0f));
}

void soltarServos() {
  pca.setPWM(CANAL_F1, 0, 4096);
  pca.setPWM(CANAL_F3, 0, 4096);
  pca.setPWM(CANAL_F4, 0, 4096);
  pca.setPWM(CANAL_P3, 0, 4096);
  pca.setPWM(CANAL_P1, 0, 4096);
  pca.setPWM(CANAL_P4, 0, 4096);
  sueltos = true;
}

void cortarSecuencia() {
  if (pasoSecuencia < 0) return;
  pasoSecuencia = -1;
  velocidad = velocidadAntesSecuencia;
  Serial.printf("Secuencia cortada (velocidad otra vez en %.0f grados/s).\n", velocidad);
}

// Si el PCA9685 se reinicio por un bajon (queda dormido), se vuelve a configurar
void revisarPCA() {
  static uint32_t tRevision = 0;
  uint32_t ahora = millis();
  if (ahora - tRevision < 1000) return;
  tRevision = ahora;
  int mode1 = leerRegistroPCA(PCA_MODE1);
  int prescale = leerRegistroPCA(PCA_PRESCALE);
  if (mode1 < 0 || prescale < 0) {
    Serial.println(">>> PCA9685 NO RESPONDE: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND");
    return;
  }
  if (!(mode1 & (PCA_MODE1_SLEEP | PCA_MODE1_EXTCLK)) && prescale == prescaleEsperado) return;
  Serial.println(">>> PCA9685 se reinicio (bajon de alimentacion): se vuelve a configurar");
  configurarPCA();
}

// ---------------- tension ----------------
float leerTension() {
  uint32_t suma = 0;
  for (int k = 0; k < 8; k++) suma += analogReadMilliVolts(PIN_TENSION);
  return suma / 8.0f / 1000.0f * DIVISOR_TENSION * factorTension;
}

void revisarTension() {
  static uint32_t t = 0;
  uint32_t ahora = millis();
  if (ahora - t < 20) return;
  t = ahora;
  tension = 0.9f * tension + 0.1f * leerTension();
  if (divisorConectado) {
    if (tension < tensionMin) tensionMin = tension;
    if (faseBarrido && tension < tensionMinBarrido) tensionMinBarrido = tension;
    if (pasoSecuencia >= 0 && tension < tensionMinSecuencia) tensionMinSecuencia = tension;
  }
  if (!divisorConectado) {
    if (tension > TENSION_RECUPERADA) divisorConectado = true;
    return;
  }
  if (!corteTension && tension < TENSION_CORTE) {
    corteTension = true;
    soltarServos();
    faseBarrido = 0;
    cortarSecuencia();
    Serial.printf(">>> TENSION BAJA (%.2f V): servos sueltos. Con mas de %.1f V, escribir 0 para volver\n",
                  tension, TENSION_RECUPERADA);
  }
}

// ---------------- compensacion ----------------
float offsetTabla(float u3) {
  if (u3 <= TABLA_U3[1])
    return tablaOff[0] + (tablaOff[1] - tablaOff[0]) * (u3 - TABLA_U3[0]) / (TABLA_U3[1] - TABLA_U3[0]);
  return tablaOff[1] + (tablaOff[2] - tablaOff[1]) * (u3 - TABLA_U3[1]) / (TABLA_U3[2] - TABLA_U3[1]);
}

float offsetActual() { return (compensar ? offsetTabla(u3Act) : 0.0f) + ajusteManual; }

// Pulgar: lo que el nudillo acompana a la apertura (misma ley que el receptor)
float offsetPulgar(float p4) {
  if (!compPulgar) return 0.0f;
  return kPulgar * fmaxf(p4 - P4_HOME - P4_ZONA_SIN_COMP, 0.0f);
}

bool pulgarExtendido() { return p3Act < P3_MIN + 2.0f && p1Act < 2.0f; }

// HOME de todo (comando "0" y pasos 'H' de la secuencia)
void irAHome() {
  u3Obj = 0;
  u1BaseObj = 0;
  u4Obj = F4_HOME;
  ajusteManual = 0;
  faseBarrido = 0;
  // pulgar: primero se extiende; la apertura vuelve cuando nudillo y flexion llegan
  p3Obj = P3_MIN;
  p1Obj = 0;
  homeApertura = true;
}

bool todoQuieto() {
  return u3Act == u3Obj && u1BaseAct == u1BaseObj && u4Act == u4Obj &&
         p3Act == p3Obj && p1Act == p1Obj && p4Act == p4Obj && !homeApertura;
}

void aplicarPasoSecuencia(uint8_t i) {
  const PasoSecuencia &p = SECUENCIA[i];
  if (p.motor == 'H') {
    irAHome();
    Serial.printf("Secuencia %d/%d: HOME\n", i + 1, PASOS_SECUENCIA);
  } else {
    if (p.motor == '4') { p4Obj = constrain(p.valor, P4_MIN, P4_MAX); homeApertura = false; }
    else if (p.motor == '3') p3Obj = constrain(p.valor, P3_MIN, P3_MAX);
    else if (p.motor == '1') p1Obj = constrain(p.valor, P1_MIN, P1_MAX);
    Serial.printf("Secuencia %d/%d: P%c %.0f\n", i + 1, PASOS_SECUENCIA, p.motor, p.valor);
  }
  tQuieto = millis();
}

void iniciarSecuencia() {
  faseBarrido = 0;
  velocidadAntesSecuencia = velocidad;
  velocidad = VEL_SECUENCIA;
  tensionMinSecuencia = tension;
  tInicioSecuencia = millis();
  pasoSecuencia = 0;
  Serial.printf("Secuencia del pulgar a %.0f grados/s (sec otra vez o cualquier comando la corta).\n", velocidad);
  aplicarPasoSecuencia(0);
}

// Se llama en cada ciclo, despues de las rampas
void avanzarSecuencia(uint32_t ahora) {
  if (pasoSecuencia < 0 || sueltos) return;
  if (!todoQuieto()) { tQuieto = ahora; return; }
  if (ahora - tQuieto < PAUSA_SECUENCIA_MS) return;
  if (++pasoSecuencia < PASOS_SECUENCIA) {
    aplicarPasoSecuencia(pasoSecuencia);
    return;
  }
  pasoSecuencia = -1;
  velocidad = velocidadAntesSecuencia;
  Serial.printf("Fin de la secuencia: %.1f s.", (ahora - tInicioSecuencia) / 1000.0f);
  if (divisorConectado)
    Serial.printf(" Tension minima: %.2f V (ahora %.2f V).", tensionMinSecuencia, tension);
  Serial.printf(" Velocidad otra vez en %.0f grados/s.\n", velocidad);
}

void iniciarBarrido(float *obj, float *act, float minimo, float maximo, const char *nombre) {
  barridoObj = obj;
  barridoAct = act;
  barridoMin = minimo;
  barridoMax = maximo;
  barridoNombre = nombre;
  *obj = maximo;
  faseBarrido = 1;
  tensionMinBarrido = tension;
  Serial.printf("Barrido de %s: %.0f -> %.0f, pausa 2 s y vuelve a %.0f (a %.0f grados/s).\n",
                nombre, *act, maximo, minimo, velocidad);
}

// Un comando que mueve el motor que se esta barriendo corta el barrido
void cortarBarridoSi(float *obj) {
  if (faseBarrido && barridoObj == obj) {
    faseBarrido = 0;
    Serial.println("Barrido cortado.");
  }
}

float rampa(float actual, float objetivo, float paso) {
  if (objetivo > actual + paso) return actual + paso;
  if (objetivo < actual - paso) return actual - paso;
  return objetivo;
}

void guardarTabla() { memoria.putBytes("tabla", tablaOff, sizeof(tablaOff)); }

void cargarTabla() {
  if (memoria.getBytes("tabla", tablaOff, sizeof(tablaOff)) == sizeof(tablaOff)) {
    Serial.println("Tabla cargada de la memoria.");
  } else {
    for (int i = 0; i < 3; i++) tablaOff[i] = TABLA_ESTIMADA[i];
    Serial.println("Sin tabla guardada: uso la medida (c = 1,4: 0 / 63 / 126).");
  }
}

// ---------------- mensajes ----------------
void mostrarTabla() {
  Serial.println("Tabla de compensacion (offset de F1 segun F3):");
  for (int i = 0; i < 3; i++)
    Serial.printf("  F3 = %3.0f  ->  offset F1 = %5.1f\n", TABLA_U3[i], tablaOff[i]);
  Serial.printf("  coeficiente equivalente a F3 = 90: c = %.3f\n", tablaOff[2] / TABLA_U3[2]);
}

void mostrarEstado() {
  float off = (compensar ? offsetTabla(u3Obj) : 0.0f) + ajusteManual;
  Serial.printf("F3 = %.1f | base F1 = %.1f | F4 = %.1f | compensacion %s | ajuste = %.1f | offset = %.1f | servo F1 = %.1f\n",
                u3Obj, u1BaseObj, u4Obj, compensar ? "ON" : "OFF", ajusteManual, off,
                constrain(u1BaseObj + off, F1_MIN, limiteF1));
  float offP = offsetPulgar(p4Obj);
  Serial.printf("Pulgar: P3 = %.1f | P1 = %.1f | P4 = %.1f | compensacion %s (K = %.2f) | servo P3 = %.1f | vel = %.0f gr/s\n",
                p3Obj, p1Obj, p4Obj, compPulgar ? "ON" : "OFF", kPulgar,
                constrain(p3Obj + offP, P3_MIN, P3_MAX), velocidad);
}

void mostrarMonitor() {
  Serial.printf("[m] F3 %5.1f  F1 %5.1f  F4 %5.1f | P3 %5.1f  P1 %5.1f  P4 %5.1f | %.2f V\n",
                u3Act, constrain(u1BaseAct + offsetActual(), F1_MIN, limiteF1), u4Act,
                constrain(p3Act + offsetPulgar(p4Act), P3_MIN, P3_MAX), p1Act, p4Act, tension);
}

void mostrarAyuda() {
  Serial.println("Comandos (con + o - delante del numero: suma o resta al valor actual):");
  Serial.println(" INDICE");
  Serial.println("  f3 <0-90>   objetivo de F3          f1 <0-180>  base de F1     f4 <0-120>  abduccion");
  Serial.println("  c 1 / c 0   compensacion ON / OFF   k <coef>    tabla recta (ej: k 0.4)");
  Serial.println("  + / -       F1 +5 / -5 (ajuste)     +1, -2 ...  ajuste fino");
  Serial.println("  g           guardar offset actual en la tabla (F3 en 45 o 90)");
  Serial.println("  b           barrido F3 0 -> 90 -> 0");
  Serial.println("  l1 <180-200> limite de F1 (mas recorrido: subir de a poco; si el servo zumba, bajar)");
  Serial.println(" PULGAR (canales 3, 4, 5)");
  Serial.println("  p3 <30-180> nudillo    p1 <0-180>  flexion    p4 <15-95>  apertura (15 = pegado a la palma, HOME)");
  Serial.println("  p4 h<0-15>  apertura por debajo del HOME, solo a mano (ej: p4 h0)");
  Serial.println("  bp3 / bp1 / bp4   barrido de ese motor por todo su rango (informa la tension minima)");
  Serial.println("  sec         secuencia a 350 gr/s: HOME, P4 90, P3 100, P1 120, P1 20, P3 50, P1 120, HOME");
  Serial.println("  cp 1 / cp 0 compensacion apertura -> nudillo ON / OFF   kp <coef>  su coeficiente");
  Serial.println(" GENERALES");
  Serial.println("  s <5-120>   velocidad (grados/s)    m  monitor en vivo ON / OFF");
  Serial.println("  t tabla   r tabla estimada   v tension   0 HOME   x servos sueltos   ? ayuda");
}

// ---------------- comandos ----------------
// "f1 20" fija el valor; "f1 +5" o "f1 -5" suma o resta al actual
float valorComando(const char *p, float actual) {
  while (*p == ' ') p++;
  if (*p == '+' || *p == '-') return actual + (float)atof(p);
  return (float)atof(p);
}

bool esComandoDeMovimiento(char c) {
  return c != 'x' && c != 't' && c != '?' && c != 'h' && c != 'v' && c != 'm' && c != 's';
}

void procesarLinea(char *s) {
  for (char *c = s; *c; c++) *c = tolower((unsigned char)*c);   // "P4h0" = "p4h0"
  while (*s == ' ') s++;
  if (*s == '\0') return;

  // Secuencia: "sec" la arranca o la corta; cualquier otro comando que no sea
  // una consulta (t, v, m, ?, h) tambien la corta
  bool esSecuencia = strncmp(s, "sec", 3) == 0;
  if (pasoSecuencia >= 0) {
    if (esSecuencia) { cortarSecuencia(); return; }
    if (!strchr("tvm?h", s[0])) cortarSecuencia();
  }

  if (esSecuencia || esComandoDeMovimiento(*s)) {
    if (corteTension) {
      if (tension < TENSION_RECUPERADA) {
        Serial.printf("Tension baja (%.2f V): los servos siguen sueltos.\n", tension);
        return;
      }
      corteTension = false;
    }
    if (sueltos) {
      sueltos = false;
      Serial.println("Servos con pulso otra vez.");
    }
  }

  if (esSecuencia) {
    iniciarSecuencia();
  } else if (s[0] == 'f' && s[1] == '3') {
    u3Obj = constrain(valorComando(s + 2, u3Obj), F3_MIN, F3_MAX);
    cortarBarridoSi(&u3Obj);
  } else if (s[0] == 'f' && s[1] == '1') {
    u1BaseObj = constrain(valorComando(s + 2, u1BaseObj), F1_MIN, limiteF1);
  } else if (s[0] == 'f' && s[1] == '4') {
    u4Obj = constrain(valorComando(s + 2, u4Obj), F4_MIN, F4_MAX);
  } else if (s[0] == 'p' && s[1] == '3') {
    p3Obj = constrain(valorComando(s + 2, p3Obj), P3_MIN, P3_MAX);
    cortarBarridoSi(&p3Obj);
  } else if (s[0] == 'p' && s[1] == '1') {
    p1Obj = constrain(valorComando(s + 2, p1Obj), P1_MIN, P1_MAX);
    cortarBarridoSi(&p1Obj);
  } else if (s[0] == 'p' && s[1] == '4') {
    const char *p = s + 2;
    while (*p == ' ') p++;
    float nuevo;
    if (*p == 'h') {
      // Habilitado a mano: por debajo del HOME (0 a 15)
      p++;
      while (*p == ' ') p++;
      if (!isdigit((unsigned char)*p) && *p != '.') {
        Serial.printf("Usar p4 h<%.0f-%.0f> (ej: p4 h0).\n", P4_MIN_MANUAL, P4_HOME);
        return;
      }
      nuevo = (float)atof(p);
      if (nuevo < P4_MIN_MANUAL || nuevo > P4_HOME) {
        Serial.printf("p4 h solo va de %.0f a %.0f; para el resto usar p4 <%.0f-%.0f>.\n",
                      P4_MIN_MANUAL, P4_HOME, P4_MIN, P4_MAX);
        return;
      }
      Serial.printf("P4 a %.1f (por debajo del HOME, habilitado a mano).\n", nuevo);
    } else {
      nuevo = constrain(valorComando(p, p4Obj), P4_MIN, P4_MAX);
    }
    if (nuevo < p4Obj && !pulgarExtendido())
      Serial.println("Ojo: el pulgar esta flexionado; al cerrar la apertura puede chocar con la palma.");
    p4Obj = nuevo;
    homeApertura = false;
    cortarBarridoSi(&p4Obj);
  } else if (s[0] == 'b' && s[1] == 'p') {
    if (s[2] == '3') iniciarBarrido(&p3Obj, &p3Act, P3_MIN, P3_MAX, "P3 (nudillo del pulgar)");
    else if (s[2] == '1') iniciarBarrido(&p1Obj, &p1Act, P1_MIN, P1_MAX, "P1 (flexion del pulgar)");
    else if (s[2] == '4') {
      homeApertura = false;
      iniciarBarrido(&p4Obj, &p4Act, P4_MIN, P4_MAX, "P4 (apertura del pulgar)");
      if (!pulgarExtendido())
        Serial.println("Ojo: el pulgar esta flexionado; al volver la apertura puede chocar con la palma.");
    } else {
      Serial.println("Usar bp3, bp1 o bp4.");
      return;
    }
  } else if (s[0] == 'c' && s[1] == 'p') {
    compPulgar = atoi(s + 2) != 0;
  } else if (s[0] == 'k' && s[1] == 'p') {
    kPulgar = constrain((float)atof(s + 2), 0.0f, K_PULGAR_MAXIMO);
    memoria.putFloat("kPul", kPulgar);
    Serial.printf("K del pulgar = %.2f (guardado en este programa; el receptor usa su propio valor)\n", kPulgar);
  } else if (s[0] == 's') {
    velocidad = constrain((float)atof(s + 1), VELOCIDAD_MIN, VELOCIDAD_MAX);
    Serial.printf("Velocidad: %.0f grados/s\n", velocidad);
    return;
  } else if (s[0] == 'm') {
    monitorActivo = !monitorActivo;
    Serial.printf("Monitor %s\n", monitorActivo ? "ON (m para apagarlo)" : "OFF");
    return;
  } else if (s[0] == 'l' && s[1] == '1') {
    limiteF1 = constrain(valorComando(s + 2, limiteF1), F1_LIMITE_INICIAL, F1_LIMITE_ABS);
    memoria.putFloat("limF1", limiteF1);
    Serial.printf("Limite de F1: %.0f (pulso maximo %.0f us), guardado.\n", limiteF1,
                  MIN_US + limiteF1 * (MAX_US - MIN_US) / 180.0f);
    if (limiteF1 > F1_LIMITE_INICIAL)
      Serial.println("Subir F1 de a poco (f1 +2). Si el servo zumba o no avanza, llego a su tope: bajar el limite.");
  } else if (s[0] == 'c') {
    compensar = atoi(s + 1) != 0;
  } else if (s[0] == 'k') {
    float c = atof(s + 1);
    for (int i = 0; i < 3; i++) tablaOff[i] = c * TABLA_U3[i];
    guardarTabla();
    mostrarTabla();
  } else if (s[0] == '+' || s[0] == '-') {
    float paso = (s[1] == '\0') ? 5.0f : (float)atof(s + 1);
    ajusteManual += (s[0] == '+') ? paso : -paso;
  } else if (s[0] == 'g') {
    int idx = -1;
    for (int i = 1; i < 3; i++)
      if (fabsf(u3Act - TABLA_U3[i]) < 1.0f) idx = i;
    if (idx < 0) {
      Serial.println("Para guardar, F3 tiene que estar en 45 o en 90 (y haber llegado).");
    } else {
      tablaOff[idx] = offsetActual();
      ajusteManual = 0;
      guardarTabla();
      Serial.printf("Guardado: F3 = %.0f -> offset F1 = %.1f\n", TABLA_U3[idx], tablaOff[idx]);
      mostrarTabla();
    }
  } else if (s[0] == 'b') {
    iniciarBarrido(&u3Obj, &u3Act, F3_MIN, F3_MAX, "F3 (nudillo del indice)");
  } else if (s[0] == 't') {
    mostrarTabla();
    return;
  } else if (s[0] == 'r') {
    for (int i = 0; i < 3; i++) tablaOff[i] = TABLA_ESTIMADA[i];
    guardarTabla();
    mostrarTabla();
  } else if (s[0] == 'v') {
    if (divisorConectado) {
      Serial.printf("Tension de los servos: %.2f V (minima desde el ultimo v: %.2f V)\n", tension, tensionMin);
      tensionMin = tension;
    } else {
      Serial.println("Sin lectura de tension (fuente apagada o divisor desconectado).");
    }
    return;
  } else if (s[0] == '0') {
    irAHome();
  } else if (s[0] == 'x') {
    soltarServos();
    faseBarrido = 0;
    Serial.println("Servos sueltos. Cualquier comando de movimiento los vuelve a activar.");
    return;
  } else if (s[0] == '?' || s[0] == 'h') {
    mostrarAyuda();
    return;
  } else {
    Serial.println("Comando desconocido. Escribir ? para la ayuda.");
    return;
  }
  avisoSaturacion = false;
  avisoSatPulgar = false;
  mostrarEstado();
}

void leerSerie() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (largoLinea > 0) {
        linea[largoLinea] = '\0';
        Serial.printf("> %s\n", linea);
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
  delay(500);
  Serial.println("\n=== PRUEBA DE COMPENSACION F3 -> F1 (indice) + PULGAR - ESP32 + PCA9685 ===");
  Serial.printf("Canales PCA: indice F3 = %d, F1 = %d, F4 = %d | pulgar P3 = %d, P1 = %d, P4 = %d\n",
                CANAL_F3, CANAL_F1, CANAL_F4, CANAL_P3, CANAL_P1, CANAL_P4);

  // Factor de tension y K del pulgar: se LEEN de la calibracion del receptor (no se escriben)
  float kReceptor = K_PULGAR_INICIAL;
  if (memoria.begin("mano", true)) {
    factorTension = memoria.getFloat("factorV", 1.0f);
    kReceptor = memoria.getFloat("kPulgar2", K_PULGAR_INICIAL);
    memoria.end();
  }
  memoria.begin("compF1", false);
  cargarTabla();
  kPulgar = constrain(memoria.getFloat("kPul", kReceptor), 0.0f, K_PULGAR_MAXIMO);
  Serial.printf("K del pulgar = %.2f (compensacion apertura -> nudillo, arranca OFF: cp 1 para usarla)\n", kPulgar);
  limiteF1 = constrain(memoria.getFloat("limF1", F1_LIMITE_INICIAL), F1_LIMITE_INICIAL, F1_LIMITE_ABS);
  Serial.printf("Limite de F1: %.0f (l1 para cambiarlo)\n", limiteF1);

  analogSetPinAttenuation(PIN_TENSION, ADC_11db);
  for (int k = 0; k < 20; k++) { tension += leerTension(); delay(2); }
  tension /= 20;
  divisorConectado = tension >= TENSION_SIN_DIVISOR;
  if (divisorConectado) Serial.printf("Tension de los servos: %.2f V (corte < %.1f V)\n", tension, TENSION_CORTE);
  else Serial.println("ATENCION: no hay tension en los servos (fuente apagada o divisor desconectado).");

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.beginTransmission(PCA_DIRECCION);
  if (Wire.endTransmission() != 0)
    Serial.println("ATENCION: el PCA9685 NO RESPONDE por I2C: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND");
  configurarPCA();

  // HOME de a uno, para no pedir todo el pico de corriente junto
  escribirServo(CANAL_F4, F4_HOME); delay(300);
  escribirServo(CANAL_F3, 0);       delay(300);
  escribirServo(CANAL_F1, 0);       delay(300);
  // pulgar: primero se extiende y despues la apertura (si estaba flexionado, no choca con la palma)
  escribirServo(CANAL_P1, 0);       delay(300);
  escribirServo(CANAL_P3, P3_MIN);  delay(300);
  escribirServo(CANAL_P4, P4_HOME); delay(300);
  tensionMin = tension;

  mostrarTabla();
  mostrarAyuda();
  tUltimo = millis();
}

void loop() {
  leerSerie();
  revisarPCA();
  revisarTension();

  uint32_t ahora = millis();
  if (ahora - tUltimo < PERIODO_MS) return;
  float dt = (ahora - tUltimo) / 1000.0f;
  tUltimo = ahora;

  // barrido (del motor elegido)
  if (faseBarrido == 1 && *barridoAct >= barridoMax - 0.01f) {
    faseBarrido = 2;
    tPausa = ahora;
  } else if (faseBarrido == 2 && ahora - tPausa > 2000) {
    faseBarrido = 3;
    *barridoObj = barridoMin;
  } else if (faseBarrido == 3 && *barridoAct <= barridoMin + 0.01f) {
    faseBarrido = 0;
    if (divisorConectado)
      Serial.printf("Fin del barrido de %s. Tension minima: %.2f V (ahora %.2f V)\n",
                    barridoNombre, tensionMinBarrido, tension);
    else
      Serial.printf("Fin del barrido de %s.\n", barridoNombre);
  }

  // rampas: todos los motores se mueven a "velocidad"; el offset de F1 sigue a F3
  // (y el del nudillo del pulgar a la apertura) en el mismo instante
  float paso = velocidad * dt;
  u3Act = rampa(u3Act, u3Obj, paso);
  u1BaseAct = rampa(u1BaseAct, u1BaseObj, paso);
  u4Act = rampa(u4Act, u4Obj, paso);
  p3Act = rampa(p3Act, p3Obj, paso);
  p1Act = rampa(p1Act, p1Obj, paso);
  // HOME del pulgar: la apertura vuelve recien con el pulgar extendido
  if (homeApertura && pulgarExtendido()) {
    p4Obj = P4_HOME;
    homeApertura = false;
  }
  p4Act = rampa(p4Act, p4Obj, paso);
  avanzarSecuencia(ahora);

  float uP3 = p3Act + offsetPulgar(p4Act);
  if (uP3 > P3_MAX && !avisoSatPulgar) {
    Serial.println("Aviso: el nudillo del pulgar llego a 180; la compensacion queda recortada.");
    avisoSatPulgar = true;
  }
  uP3 = constrain(uP3, P3_MIN, P3_MAX);

  static uint32_t tMonitor = 0;
  if (monitorActivo && ahora - tMonitor >= 250) {
    tMonitor = ahora;
    mostrarMonitor();
  }

  float u1 = u1BaseAct + offsetActual();
  if ((u1 > limiteF1 || u1 < F1_MIN) && !avisoSaturacion) {
    Serial.println("Aviso: F1 llego al limite de su rango; la compensacion queda recortada.");
    avisoSaturacion = true;
  }
  u1 = constrain(u1, F1_MIN, limiteF1);

  if (!sueltos) {
    escribirServo(CANAL_F3, u3Act);
    escribirServo(CANAL_F1, u1, limiteF1);
    escribirServo(CANAL_F4, u4Act);
    escribirServo(CANAL_P3, uP3);
    escribirServo(CANAL_P1, p1Act);
    escribirServo(CANAL_P4, p4Act);
  }
}
