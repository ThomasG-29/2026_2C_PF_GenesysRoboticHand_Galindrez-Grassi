// =====================================================================
// PRUEBA SERVOS PCA ESP32 - un servo en el PCA9685, de 0 a 180 a distintas velocidades
// =====================================================================
// Corre en el mismo ESP32 de la mano (I2C en GPIO21 / GPIO22, PCA9685 en 0x40, 50 Hz).
// Para volver al programa normal, grabar de nuevo "5. Mano - ESP32(Receptor)".
// Guarda su calibracion en la memoria NVS con el nombre "pruebaServo": no toca la
// calibracion del receptor ("mano") ni la de la prueba de compensacion ("compF1").
//
// PARA QUE SIRVE: encontrar el rango de pulso real de cada MG90S. Los servos no tienen
// todos el mismo: con 600-2400 us (lo que usa el receptor) un MG90S original puede no
// llegar a 180. Con "us" se mueve el servo por pulso directo hasta su extremo real, y
// con "min" / "max" ese pulso pasa a ser el 0 / 180 de los grados.
//
// MONITOR SERIE a 115200, con "Nueva linea". Comandos (escribir ? para verlos):
//   90          ir a 90 grados (0 a 180) a la velocidad actual; +10 / -10 relativo
//   v 30        velocidad en grados por segundo (1 a 600); v 0 = lo mas rapido que pueda el servo
//   b           barrido 0 -> 180 -> 0 a la velocidad actual (b otra vez: lo corta)
//   bb          barrido continuo ida y vuelta hasta otro comando
//   s           secuencia: 4 barridos 0 -> 180 -> 0 a 60, 120, 240 grados/s y a la maxima
//               velocidad del servo (informa el tiempo de cada uno; s otra vez: la corta)
//   us 2450     pulso directo en microsegundos (400 a 2700); us +10 / us -10 relativo
//   min / max   el pulso actual pasa a ser el 0 / el 180 (se guarda)
//   min 500     fija el pulso del 0 (max 2500: el del 180) sin mover el servo
//   d           vuelve al rango por defecto (500 - 2500 us)
//   c 1         canal del PCA9685 (0 a 15); arranca en 1 y se guarda
//   e           estado      t  tension de los servos      x  servo suelto (sin pulso)
//
// CALIBRAR EL EXTREMO DE 180 (y igual el de 0):
//   1) "180". Si no llega al angulo, seguir con "us +20" hasta que deje de avanzar.
//   2) Cuando con +20 ya no se mueve (o empieza a zumbar), volver con "us -20":
//      el ultimo pulso con el que todavia avanzaba es el extremo real.
//   3) "max" guarda ese pulso como 180. Para el 0: "0", "us -20" ... y "min".
//   Si el servo zumba fuerte o calienta en un extremo, se paso: bajar el pulso.
// =====================================================================

#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_PWMServoDriver.h>

// ---------------- configuracion ----------------
const uint8_t CANAL_INICIAL = 1;

const float US_MIN_DEFECTO = 500.0f;    // rango tipico de un MG90S original
const float US_MAX_DEFECTO = 2500.0f;
const float US_ABS_MIN = 400.0f;        // limites de seguridad del pulso directo
const float US_ABS_MAX = 2700.0f;

const float VELOCIDAD_INICIAL = 60.0f;  // grados por segundo
const float VELOCIDAD_MAX = 600.0f;     // MG90S: ~0,1 s / 60 grados
const uint32_t PERIODO_MS = 10;         // actualizacion del pulso (100 Hz de calculo)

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
#define TENSION_CORTE      3.9f
#define TENSION_RECUPERADA 4.8f
#define TENSION_SIN_DIVISOR 2.0f

// ---------------- estado ----------------
Adafruit_PWMServoDriver pca(PCA_DIRECCION);
Preferences memoria;

uint8_t canal = CANAL_INICIAL;
float usMin = US_MIN_DEFECTO, usMax = US_MAX_DEFECTO;
float velocidad = VELOCIDAD_INICIAL;    // 0 = sin rampa

// La posicion se lleva en microsegundos: asi el modo grados y el modo pulso directo
// comparten la misma rampa y no hay saltos al pasar de uno al otro.
float usAct = 0, usObj = 0;
bool sueltos = false;

uint8_t faseBarrido = 0;     // 0 = no, 1 = yendo a 180, 2 = pausa, 3 = volviendo a 0,
                             // 4 = yendo a 0 antes de empezar (secuencia)
bool barridoContinuo = false;
uint32_t tPausa = 0, tInicioTramo = 0;

// Secuencia de 4 barridos a velocidad creciente (0 = maxima velocidad del servo)
const uint8_t PASOS_SECUENCIA = 4;
const float VEL_SECUENCIA[PASOS_SECUENCIA] = {60.0f, 120.0f, 240.0f, 0.0f};
uint8_t pasoSecuencia = 0;   // 0 = sin secuencia; 1 a 4 = barrido en curso
float velocidadAntes = VELOCIDAD_INICIAL;
uint32_t tInicioBarrido = 0;

float factorTension = 1.0f;
float tension = 0, tensionMin = 99;
bool divisorConectado = false;
bool corteTension = false;
int prescaleEsperado = -1;

uint32_t tUltimo = 0;
char linea[32];
uint8_t largoLinea = 0;

// ---------------- conversiones ----------------
float gradosAUs(float g) { return usMin + g * (usMax - usMin) / 180.0f; }
float usAGrados(float us) { return (us - usMin) * 180.0f / (usMax - usMin); }
float usPorGrado() { return (usMax - usMin) / 180.0f; }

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
  for (int c = 0; c < 16; c++) pca.setPWM(c, 0, 4096);   // todos sin pulso
  prescaleEsperado = leerRegistroPCA(PCA_PRESCALE);
}

void escribirPulso(float us) {
  us = constrain(us, US_ABS_MIN, US_ABS_MAX);
  pca.setPWM(canal, 0, (uint16_t)lroundf(us * 4096.0f / 20000.0f));
}

// Corta la secuencia (si estaba en curso) y devuelve la velocidad que habia antes
void cortarSecuencia() {
  if (pasoSecuencia == 0) return;
  pasoSecuencia = 0;
  velocidad = velocidadAntes;
  Serial.println("Secuencia cortada.");
}

void soltarServo() {
  pca.setPWM(canal, 0, 4096);
  sueltos = true;
  faseBarrido = 0;
  cortarSecuencia();
}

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
  if (!divisorConectado) {
    if (tension > TENSION_RECUPERADA) divisorConectado = true;
    return;
  }
  if (tension < tensionMin) tensionMin = tension;
  if (!corteTension && tension < TENSION_CORTE) {
    corteTension = true;
    soltarServo();
    Serial.printf(">>> TENSION BAJA (%.2f V): servo suelto. Con mas de %.1f V, mandar cualquier posicion para volver\n",
                  tension, TENSION_RECUPERADA);
  }
}

// ---------------- memoria ----------------
void guardarRango() {
  memoria.putFloat("usMin", usMin);
  memoria.putFloat("usMax", usMax);
}

// ---------------- mensajes ----------------
void mostrarEstado() {
  Serial.printf("Canal %u | objetivo %.1f grados (%.0f us) | actual %.1f grados (%.0f us) | velocidad %s",
                canal, usAGrados(usObj), usObj, usAGrados(usAct), usAct,
                velocidad > 0 ? "" : "maxima");
  if (velocidad > 0) Serial.printf("%.0f grados/s", velocidad);
  Serial.printf(" | rango 0-180 = %.0f-%.0f us (%.2f us/grado)%s\n", usMin, usMax, usPorGrado(),
                sueltos ? " | SUELTO" : "");
}

void mostrarAyuda() {
  Serial.println("Comandos:");
  Serial.println("  90          ir a 90 grados (0-180)     +10 / -10   relativo");
  Serial.println("  v 30        velocidad en grados/s (1-600)          v 0  lo mas rapido posible");
  Serial.println("  b           barrido 0 -> 180 -> 0      bb          barrido continuo (cualquier comando lo corta)");
  Serial.println("  s           4 barridos: 60, 120, 240 grados/s y velocidad maxima (s otra vez: la corta)");
  Serial.println("  us 2450     pulso directo (400-2700)   us +10      relativo");
  Serial.println("  min / max   el pulso actual pasa a ser el 0 / el 180 (se guarda)");
  Serial.println("  min 500     fija el pulso del 0        max 2500    fija el del 180");
  Serial.println("  d           rango por defecto (500-2500 us)");
  Serial.println("  c <0-15>    canal del PCA9685          e estado    t tension    x suelto    ? ayuda");
}

// ---------------- comandos ----------------
// "90" fija el valor; "+10" o "-10" suma o resta al actual
float valorComando(const char *p, float actual) {
  while (*p == ' ') p++;
  if (*p == '+' || *p == '-') return actual + (float)atof(p);
  return (float)atof(p);
}

bool empiezaCon(const char *s, const char *pre) { return strncmp(s, pre, strlen(pre)) == 0; }

void activar() {
  if (corteTension) {
    if (tension < TENSION_RECUPERADA) {
      Serial.printf("Tension baja (%.2f V): el servo sigue suelto.\n", tension);
      return;
    }
    corteTension = false;
  }
  if (sueltos) {
    sueltos = false;
    usAct = usObj;   // sin rampa desde una posicion desconocida: va directo
    Serial.println("Servo con pulso otra vez.");
  }
}

void irAGrados(float g) {
  usObj = gradosAUs(constrain(g, 0.0f, 180.0f));
}

void procesarLinea(char *s) {
  while (*s == ' ') s++;
  if (*s == '\0') return;

  bool esNumero = isdigit((unsigned char)s[0]) || s[0] == '+' || s[0] == '-' || s[0] == '.';

  // cualquier comando que no sea de consulta corta la secuencia de barridos
  bool consulta = s[0] == 'e' || s[0] == 't' || s[0] == '?' || s[0] == 'h';
  if (!consulta && pasoSecuencia) {
    bool eraS = s[0] == 's';
    faseBarrido = 0;
    usObj = usAct;
    cortarSecuencia();
    if (eraS) {
      mostrarEstado();
      return;
    }
  }

  if (s[0] == 's') {
    velocidadAntes = velocidad;
    pasoSecuencia = 1;
    barridoContinuo = false;
    velocidad = VEL_SECUENCIA[0];
    activar();
    irAGrados(0);
    faseBarrido = 4;   // primero a 0 a 60 grados/s, despues empieza
    tInicioTramo = millis();
    Serial.println("Secuencia: 4 barridos 0 -> 180 -> 0 a 60, 120, 240 grados/s y velocidad maxima.");
    return;
  } else if (esNumero) {
    faseBarrido = 0;
    irAGrados(valorComando(s, usAGrados(usObj)));
    activar();
  } else if (empiezaCon(s, "us")) {
    faseBarrido = 0;
    usObj = constrain(valorComando(s + 2, usObj), US_ABS_MIN, US_ABS_MAX);
    activar();
  } else if (empiezaCon(s, "min")) {
    const char *p = s + 3;
    while (*p == ' ') p++;
    float nuevo = (*p == '\0') ? usObj : (float)atof(p);
    if (nuevo < US_ABS_MIN || nuevo >= usMax - 100) {
      Serial.printf("El pulso del 0 tiene que estar entre %.0f y %.0f us.\n", US_ABS_MIN, usMax - 100);
      return;
    }
    float g = usAGrados(usObj);
    usMin = nuevo;
    guardarRango();
    Serial.printf("0 grados = %.0f us (guardado).\n", usMin);
    if (*p != '\0') usObj = gradosAUs(constrain(g, 0.0f, 180.0f));   // mantiene el angulo pedido
  } else if (empiezaCon(s, "max")) {
    const char *p = s + 3;
    while (*p == ' ') p++;
    float nuevo = (*p == '\0') ? usObj : (float)atof(p);
    if (nuevo > US_ABS_MAX || nuevo <= usMin + 100) {
      Serial.printf("El pulso del 180 tiene que estar entre %.0f y %.0f us.\n", usMin + 100, US_ABS_MAX);
      return;
    }
    float g = usAGrados(usObj);
    usMax = nuevo;
    guardarRango();
    Serial.printf("180 grados = %.0f us (guardado).\n", usMax);
    if (*p != '\0') usObj = gradosAUs(constrain(g, 0.0f, 180.0f));
  } else if (s[0] == 'd') {
    float g = usAGrados(usObj);
    usMin = US_MIN_DEFECTO;
    usMax = US_MAX_DEFECTO;
    guardarRango();
    usObj = gradosAUs(constrain(g, 0.0f, 180.0f));
    Serial.println("Rango por defecto: 500 - 2500 us (guardado).");
  } else if (empiezaCon(s, "bb")) {
    faseBarrido = 1;
    barridoContinuo = true;
    irAGrados(180);
    tInicioTramo = millis();
    activar();
    Serial.println("Barrido continuo 0 <-> 180 (cualquier comando lo corta).");
  } else if (s[0] == 'b') {
    if (faseBarrido) {
      faseBarrido = 0;
      usObj = usAct;
      Serial.println("Barrido cortado.");
    } else {
      faseBarrido = 1;
      barridoContinuo = false;
      irAGrados(180);
      tInicioTramo = millis();
      activar();
      Serial.println("Barrido: va a 180, pausa 1 s y vuelve a 0.");
    }
  } else if (s[0] == 'v') {
    velocidad = constrain((float)atof(s + 1), 0.0f, VELOCIDAD_MAX);
    if (velocidad > 0 && velocidad < 1) velocidad = 1;
  } else if (s[0] == 'c') {
    int nuevo = atoi(s + 1);
    if (nuevo < 0 || nuevo > 15) {
      Serial.println("Canal entre 0 y 15.");
      return;
    }
    pca.setPWM(canal, 0, 4096);   // suelta el canal anterior
    canal = nuevo;
    memoria.putUChar("canal", canal);
    sueltos = true;
    faseBarrido = 0;
    Serial.printf("Canal %u (guardado). El servo queda suelto hasta mandarle una posicion.\n", canal);
  } else if (s[0] == 't') {
    if (divisorConectado) {
      Serial.printf("Tension de los servos: %.2f V (minima desde el ultimo t: %.2f V)\n", tension, tensionMin);
      tensionMin = tension;
    } else {
      Serial.println("Sin lectura de tension (fuente apagada o divisor desconectado).");
    }
    return;
  } else if (s[0] == 'x') {
    soltarServo();
    Serial.println("Servo suelto. Cualquier posicion lo vuelve a activar.");
    return;
  } else if (s[0] == 'e') {
    // solo estado
  } else if (s[0] == '?' || s[0] == 'h') {
    mostrarAyuda();
    return;
  } else {
    Serial.println("Comando desconocido. Escribir ? para la ayuda.");
    return;
  }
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
  Serial.println("\n=== PRUEBA SERVOS PCA ESP32 ===");

  // Factor de correccion de la tension: se LEE de la calibracion del receptor (no se escribe)
  if (memoria.begin("mano", true)) {
    factorTension = memoria.getFloat("factorV", 1.0f);
    memoria.end();
  }
  memoria.begin("pruebaServo", false);
  canal = memoria.getUChar("canal", CANAL_INICIAL);
  if (canal > 15) canal = CANAL_INICIAL;
  usMin = memoria.getFloat("usMin", US_MIN_DEFECTO);
  usMax = memoria.getFloat("usMax", US_MAX_DEFECTO);
  if (usMin < US_ABS_MIN || usMax > US_ABS_MAX || usMax <= usMin + 100) {
    usMin = US_MIN_DEFECTO;
    usMax = US_MAX_DEFECTO;
  }

  analogSetPinAttenuation(PIN_TENSION, ADC_11db);
  for (int k = 0; k < 20; k++) { tension += leerTension(); delay(2); }
  tension /= 20;
  divisorConectado = tension >= TENSION_SIN_DIVISOR;
  tensionMin = tension;
  if (divisorConectado) Serial.printf("Tension de los servos: %.2f V (corte < %.1f V)\n", tension, TENSION_CORTE);
  else Serial.println("ATENCION: no hay tension en los servos (fuente apagada o divisor desconectado).");

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.beginTransmission(PCA_DIRECCION);
  if (Wire.endTransmission() != 0)
    Serial.println("ATENCION: el PCA9685 NO RESPONDE por I2C: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND");
  configurarPCA();

  // Arranca en 0 grados (no se sabe donde estaba: va directo)
  usObj = usAct = gradosAUs(0);
  escribirPulso(usAct);

  mostrarAyuda();
  mostrarEstado();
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

  if (sueltos) return;

  // rampa en microsegundos a la velocidad pedida (en grados por segundo)
  if (velocidad <= 0) {
    usAct = usObj;
  } else {
    float paso = velocidad * usPorGrado() * dt;
    if (usObj > usAct + paso) usAct += paso;
    else if (usObj < usAct - paso) usAct -= paso;
    else usAct = usObj;
  }
  escribirPulso(usAct);

  // barrido; con velocidad maxima espera 0,6 s en cada extremo para que el servo llegue
  bool llego = fabsf(usAct - usObj) < 0.5f && (velocidad > 0 || ahora - tInicioTramo > 600);
  if (faseBarrido == 4 && llego) {
    // secuencia: ya esta en 0, arranca el primer barrido
    faseBarrido = 1;
    irAGrados(180);
    tInicioTramo = tInicioBarrido = ahora;
    Serial.printf("Barrido 1 de %u a %.0f grados/s...\n", PASOS_SECUENCIA, velocidad);
  } else if (faseBarrido == 1 && llego) {
    faseBarrido = 2;
    tPausa = ahora;
  } else if (faseBarrido == 2 && ahora - tPausa > (barridoContinuo ? 300 : 1000)) {
    faseBarrido = 3;
    irAGrados(0);
    tInicioTramo = ahora;
  } else if (faseBarrido == 3 && llego) {
    if (barridoContinuo) {
      faseBarrido = 1;
      irAGrados(180);
      tInicioTramo = ahora;
    } else if (pasoSecuencia) {
      // tiempo total del barrido sin la pausa de 1 s en 180. A velocidad maxima el pulso
      // salta de una y el programa no sabe cuando llega el servo: solo espera 0,6 s por tramo
      if (velocidad > 0)
        Serial.printf("  barrido %u listo: %.2f s de ida y vuelta\n", pasoSecuencia,
                      (ahora - tInicioBarrido - 1000) / 1000.0f);
      else
        Serial.printf("  barrido %u listo (salto directo; el servo tuvo 0,6 s por tramo para llegar)\n",
                      pasoSecuencia);
      if (pasoSecuencia < PASOS_SECUENCIA) {
        pasoSecuencia++;
        velocidad = VEL_SECUENCIA[pasoSecuencia - 1];
        faseBarrido = 1;
        irAGrados(180);
        tInicioTramo = tInicioBarrido = ahora;
        if (velocidad > 0) Serial.printf("Barrido %u de %u a %.0f grados/s...\n", pasoSecuencia, PASOS_SECUENCIA, velocidad);
        else Serial.printf("Barrido %u de %u a velocidad maxima...\n", pasoSecuencia, PASOS_SECUENCIA);
      } else {
        faseBarrido = 0;
        pasoSecuencia = 0;
        velocidad = velocidadAntes;
        Serial.println("Fin de la secuencia.");
        mostrarEstado();
      }
    } else {
      faseBarrido = 0;
      Serial.printf("Fin del barrido (%.1f s por tramo a %s).\n",
                    velocidad > 0 ? 180.0f / velocidad : 0.0f, velocidad > 0 ? "esa velocidad" : "velocidad maxima");
    }
  }
}
