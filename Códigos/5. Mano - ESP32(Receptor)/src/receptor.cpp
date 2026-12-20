// =====================================================
// RECEPTOR - ESP32 (mano robot, COM3)
// Recibe por ESP-NOW los 8 flex y los 10 potenciometros del guante y mueve
// un servo por sensor (PCA9685) segun la calibracion (estirado -> doblado).
// Cada sensor con su servo es un "canal" (1 a 16, ver SERVOS[]):
//
//   canal 1-5   flex 1 al 5               -> F1 de cada dedo: pf1, if1, mf1, af1, mnf1 (PCA 4, 1, 7, 9, 11)
//   canal 6-7   flex 6 y 7 (muneca)       -> 2 servos de 25 kg mcb y mcf (PCA 13 y 14) en DIFERENCIAL:
//               canal 6 = adelante/atras, canal 7 = lateral (ver MUNECA DIFERENCIAL)
//               flex 8 (costado del pulgar de la muneca) no tiene servo ni
//               canal propio: se usa para la compensacion de muneca
//   canal 8-11  pot. base (apertura)      -> F4: pf4 (MG90S), if4, (anular sin motor), mnf4 (PCA 5, 2, -, 12)
//               pulgar, indice, anular, menique
//   canal 12-15 pot. arriba (nudillo)     -> F3: pf3, if3, af3, mnf3 (PCA 3, 0, 8, 10)
//               pulgar, indice, anular, menique
//   canal 16    pot. arriba medio (M2 C3) -> F3 del medio: mf3 (PCA 6)
//   El dedo medio no tiene apertura lateral: su potenciometro de la base no se usa.
//   PCA 15 libre (sin pulso).
//   Canales del PCA y codigos de falange IGUALES a "9. Mano - ESP32 Control_camara" y
//   "8. Mano - ESP32 Prueba_15_servos" (2026-12-05).
//
// RANGOS (2026-12-05): los de Documentacion/Calibraciones/"Angulos de servos por dedos.xlsx",
// medidos con la escala de pulso de la prueba de 15 servos (MG92B 500-2700 us, MG90S de la
// apertura del pulgar 500-2660 us, servos de 25 kg de la muneca 500-2500 us).
// La apertura del ANULAR no tiene motor: esta DESACTIVADA.
//
// MUNECA: flex 6 (adelante), flex 7 y flex 8 (los dos costados). Los tres se
// arrastran entre si por como estan en el guante, asi que con la muneca
// calibrada (comando m) se mueven juntos (ver COMPENSACION DE LA MUNECA):
//   - el costado sale SOLO de los flex 7 y 8: si cambian en la misma proporcion
//     que al ir hacia adelante (los dos casi igual) no es costado; si uno sube
//     y el otro baja (o no cambia), es costado.
//   - adelante sale del flex 6, restandole lo que le sube por el costado.
// El lateral (canal 7) va hacia los dos lados:
//   muneca al menique -> anguloDoblado (120) | derecha -> anguloPlano (90) | al pulgar -> anguloOtroLado (76)
// Si gira al reves, intercambiar esos dos angulos (a7 100 76 120).
// Adelante (canal 6): derecha -> 90, adelante -> 110. El flex 6 solo mide hacia adelante:
// hacia atras (70) la mano no va con el guante.
//
// Sin la calibracion de muneca (o despues de x), cada flex mueve su servo como
// antes: flex 6 adelante y flex 7 PRE-CURVADO hacia los dos lados (sube R ->
// anguloDoblado, baja R -> anguloOtroLado); el flex 8 no se usa.
//
// La calibracion se guarda en la memoria del ESP32 (no se pierde al
// apagar). Al arrancar, el estirado se vuelve a medir con los primeros
// paquetes: arrancar con la mano del guante ESTIRADA, los dedos JUNTOS
// y la muneca DERECHA (centro).
//
// Comandos por el monitor serie (escribir y Enter):
//   c      : calibracion guiada en 3 fases: mano abierta con dedos juntos (4 s),
//            cerrar la mano y mover la muneca (10 s), separar los dedos (6 s)
//   p / d  : tomar el valor actual de TODOS los canales como estirado / doblado
//   p3, d3 : lo mismo pero solo para el canal 3 (1 a 16)
//   i14    : dar vuelta el sentido del potenciometro del canal 14 (el dedo del robot va al reves)
//   z      : HOME DEL GUANTE: la postura actual del guante (puesto, en la posicion de HOME) pasa a
//            ser el estirado de todos los canales y el centro de la muneca, SIN cambiar el recorrido
//            de cada uno (p deja el doblado viejo). Se guarda. z3 = solo el canal 3
//   m      : calibracion de muneca con el guante puesto: centro, adelante, costado
//            del menique y del pulgar (7 s cada postura). Mide cuanto cambian los
//            flex 6, 7 y 8 en cada postura y separa los dos movimientos.
//            Con la muneca compensada, c solo vuelve a tomar su centro.
//   mp     : lo mismo que m pero PASO A PASO: cada postura se toma al enviar n (promedia 2 s)
//   ma     : como mp pero SOLO ADELANTE (centro, adelante, centro): el centro y el adelante se
//            vuelven a medir y los costados quedan como estaban
//   x      : quitar la compensacion de muneca (cada flex por separado). OJO: X MAYUSCULA sola es
//            otra cosa: servos sueltos en modo camara (la manda la tecla X del programa de la PC)
//   vc 200 : modo camara: velocidad maxima siguiendo a la camara (grados/s, 20 a 600)
//   cam    : pasar a MODO CAMARA INDEPENDIENTE del guante: no se hace caso a su PARADA, su HOME ni a
//            los botones de modo de la pagina (anda con el guante apagado). La pagina se actualiza sola
//   guante : volver al MODO GUANTE (la PARADA y el HOME del guante vuelven a valer)
//   q1, q2 : acople pulgar -> muneca: q1 con el pulgar junto, q2 con el pulgar abierto al maximo (muneca
//            quieta y derecha). Resta lo que abrir el pulgar le cambia a los flex 6, 7 y 8. q0 la quita
//   u      : ver el acople muneca -> abducciones (se mide solo con m / mp); u0 lo quita
//   o7     : tomar la resistencia actual del flex 7 como "otro lado"
//            (solo flex bidireccionales)
//   s      : mostrar la calibracion
//   t3     : prueba del servo del canal 3 (barrido estirado -> doblado -> estirado;
//            si es bidireccional sigue -> otro lado -> centro)
//   a3 10 170 : angulos del servo del canal 3 (estirado, doblado). Es temporal, para
//               probar: los definitivos se escriben en SERVOS[] mas abajo.
//   a7 90 170 10 : angulos del servo 7 (centro, un lado, otro lado)
//   h      : llevar la mano a HOME y dejarla quieta ahi (h otra vez: sigue al guante). Al encender,
//            h sigue al guante con el cero guardado (sin tomarlo con el boton HOME)
//   e      : correccion automatica de deriva de los dedos: e = ver, e0 = apagar, e1 = prender
//   y      : cuenta de la muneca: y1 = con corrimiento comun de los 3 flex, y0 = anterior
//            (solo se usan con el eje exclusivo apagado, j0)
//   j      : muneca con EJE EXCLUSIVO (por defecto): adelante O costado, nunca los dos a la vez.
//            j = ver el estado, j0 = apagar (cuenta anterior, y), j1 = prender (se guarda)
//   v      : ver la tension de los servos; v 5.12 = corregirla con lo que marca el tester
//   w      : modo ajuste: muestra solo los potenciometros (para acomodarlos), w para salir
//   k      : ver la compensacion del pulgar; k 0.4 = cambiar K (se guarda)
//   g      : ver la ganancia (sensibilidad); g13 1.6 = el canal 13 llega al maximo con 1/1.6 del doblez (se guarda)
//   r      : reiniciar contadores de paquetes
//
// PROTECCION POR BAJA TENSION (ver mas abajo): mide V+ de los servos con un
// divisor en GPIO34. Tension critica -> deja de seguir al guante y va a HOME;
// tension de corte -> apaga los servos. Se rearma con h cuando se recupera.
//
// BATERIA DEL GUANTE: el guante mide su bateria y manda bateriaBaja en el
// paquete. Con la bateria baja la mano va a HOME y no sigue al guante (ni con
// h) hasta que el guante avisa que se cargo; ahi vuelve a seguirlo sola.
//
// HOME: al encender la mano va a la posicion anguloHome de SERVOS[] y se queda
// ahi hasta que el guante esta conectado y calibrado (ver HOME mas abajo).
// Si se pierde el guante (apagado o sin comunicacion) vuelve a HOME y lo
// espera ahi; cuando vuelve, lo sigue de nuevo.
//
// BOTONES DEL GUANTE (ver BOTONES DEL GUANTE mas abajo):
//   PARADA: los servos se quedan quietos donde estan hasta soltar el boton
//           (tiene prioridad sobre todo: HOME, sin senal, h, t)
//   HOME  : igual que h (otro toque: sigue al guante)
//   CAL   : calibracion COMPLETA: c (dedos, con la fase de cerrar la mano mas
//           corta, sin muneca) y enseguida m (muneca), ~61 s. La mano le avisa
//           al guante en que fase esta (PaqueteMano) y el LED lo muestra:
//           lento = mano abierta y quieta, rapido = hacer el movimiento que
//           sigue, doble destello = separar los dedos.
//
// PAGINA WEB DEL GUANTE (esta copia "Web"; ver PAGINA WEB mas abajo):
//   - cada 500 ms (200 ms calibrando) le manda al guante la tension de los servos,
//     el estado de la proteccion, que esta haciendo la mano, los paquetes
//     recibidos/perdidos y en que paso de la calibracion esta (la pagina guia la
//     calibracion con eso: que hacer con la mano y la muneca, y cuanto falta)
//   - le devuelve al guante sus mensajes (todo menos el historial RECIBIDO y
//     las lineas del modo ajuste) para verlos en la consola de la pagina
//
// MODO CAMARA (boton CAMARA de la pagina o comando cam en este monitor; guante para volver;
// ver MODO CAMARA mas abajo): es el programa
// "9. Mano - ESP32 Control_camara" metido aca. La mano deja de seguir a los sensores del
// guante y sigue a la PC ("10. PC - Control_2_camaras"), que manda por el USB de este ESP32
// una linea por cuadro: "C a0 a1 ... a14" (15 angulos, en el orden de las salidas del PCA).
// Con el boton GUANTE vuelve a seguir al guante (pasando por HOME) y los cuadros de la
// camara se ignoran. En modo camara siguen andando la PARADA y el HOME del guante (boton o
// pagina), la proteccion por baja tension y h; la calibracion y t no (no hay guante que leer).
// Desde la PC: 0 = HOME (y vuelve a prender los servos sueltos), X (mayuscula) = servos
// sueltos. Cada segundo se le manda a la PC "#E cps=30 v=5.08 est=ACTIVO err=0".
// =====================================================
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <Preferences.h>
#include "paquete.h"

// =====================================================
// CONSOLA: todo lo que se imprime sale por el monitor serie (igual que antes)
// y ademas cada linea se guarda para mandarsela al guante (PaqueteTexto), salvo
// las del historial ("RECIBIDO ...") y las del modo ajuste ("AJUSTE ...").
// Se mandan desde loop() (enviarTextosAlGuante): si se imprime mas rapido de lo
// que se manda, se pierden las mas viejas.
// =====================================================
#define TEXTOS_GUARDADOS 24

class Consola : public Print {
public:
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *buf, size_t n) override {
    Serial.write(buf, n);
    for (size_t i = 0; i < n; i++) guardar(buf[i]);
    return n;
  }
  // Linea mas vieja sin mandar (NULL si no hay)
  const char *proxima() { return leidas == escritas ? NULL : lineas[leidas % TEXTOS_GUARDADOS]; }
  void mandada() { if (leidas != escritas) leidas++; }
  void descartar() { leidas = escritas; }
private:
  char lineas[TEXTOS_GUARDADOS][TEXTO_LARGO];
  char actual[TEXTO_LARGO];
  uint16_t largo = 0;
  uint32_t escritas = 0, leidas = 0;
  void guardar(char c) {
    if (c == '\r') return;
    if (c != '\n') {
      if (largo < TEXTO_LARGO - 1) actual[largo++] = c;
      return;
    }
    actual[largo] = 0;
    bool vacia = true;
    for (uint16_t k = 0; k < largo; k++) if (actual[k] != ' ') { vacia = false; break; }
    if (!vacia && strncmp(actual, "RECIBIDO", 8) != 0 && strncmp(actual, "AJUSTE", 6) != 0) {
      memcpy(lineas[escritas % TEXTOS_GUARDADOS], actual, largo + 1);
      escritas++;
      if (escritas - leidas > TEXTOS_GUARDADOS) leidas = escritas - TEXTOS_GUARDADOS;
    }
    largo = 0;
  }
};
Consola consola;

// =====================================================
// SERVOS
// =====================================================
// Pulso para 0 y 180 grados de cada modelo: la escala de "8. Mano - ESP32 Prueba_15_servos"
// (la misma de "9. Mano - ESP32 Control_camara"). Los angulos de SERVOS[] (planilla
// "Angulos de servos por dedos") se midieron con esta escala: no cambiarla sin volver a medirlos.
#define MG92B_MIN_US  500    // dedos (F1, F3, F4 salvo la apertura del pulgar)
#define MG92B_MAX_US  2700
#define MG90S_MIN_US  500    // apertura del pulgar (pf4)
#define MG90S_MAX_US  2660
#define DS3225_MIN_US 500    // muneca (servos de 25 kg)
#define DS3225_MAX_US 2500

// "canal" especial en SERVOS[]
#define CANAL_MUNECA       253   // canales 6 y 7: los dos DS3225 en diferencial (ver escribirMuneca)
#define SERVO_DESACTIVADO  254   // sin calibrar: no se le manda pulso (servo suelto)

// De donde sale el valor que mueve cada servo
enum { SENSOR_FLEX, SENSOR_POT };

typedef struct {
  const char *nombre;
  const char *etiqueta;     // nombre corto del sensor (columnas del historial)
  uint8_t  tipoSensor;      // SENSOR_FLEX (lectura del flex, ver lecturaFlex) o SENSOR_POT (cuentas del ADS)
  uint8_t  sensor;          // indice en resistencia[] o pot[] del paquete
  uint8_t  canal;           // salida del PCA9685
  uint16_t minUs, maxUs;    // pulso para 0 y 180 grados
  // Sin llegar a 0/180: en los extremos el servo choca con su tope y vibra
  uint8_t  anguloPlano;     // angulo con el dedo estirado (centro si es bidireccional)
  uint8_t  anguloDoblado;   // angulo con el dedo doblado (lado donde SUBE la resistencia)
  uint8_t  anguloOtroLado;  // bidireccional: angulo doblado hacia el lado donde BAJA
                            // la resistencia. SIN_OTRO_LADO = flex comun (un solo sentido)
  uint8_t  anguloHome;      // posicion de HOME: al encender, con el comando h y (opcional) sin senal
} ServoDedo;

#define SIN_OTRO_LADO 255

// Un "canal" = un sensor del guante que mueve un servo de la mano.
// Los comandos usan el numero de canal (1 a 16): t3, a12 10 100, p9...
//   1-7  : flex 1 a 7
//   8-11 : potenciometros de la BASE (apertura lateral, F4) -> pf4, if4, (anular sin motor), mnf4
//   12-15: potenciometros de ARRIBA (flexion del nudillo, F3) -> pf3, if3, af3, mnf3
//   16   : potenciometro de ARRIBA del dedo medio -> mf3 (canal 6 del PCA9685)
// El dedo medio no tiene apertura lateral (casi no se mueve): su potenciometro
// de la base no se usa.
//
// Rangos de la planilla Documentacion/Calibraciones/"Angulos de servos por dedos.xlsx"
// (2026-12-05). Estirado = HOME, doblado = el otro extremo de la planilla.
//   Pulgar:  F1 0-140 | F3 nudillo 30-115 (HOME 30) | F4 apertura 25-95 (HOME 25; la planilla dice 0, en 15 chocaba con la palma)
//   Indice:  F1 0-160 | F3 nudillo 0-90 | F4 lateral: dedos juntos 90 -> separado 0 (abduccion hacia 0)
//   Medio:   F1 0-140 | F3 nudillo 0-90
//   Anular:  F1 0-130 | F3 nudillo 0-85
//   Menique: F1 0-130 | F3 nudillo 0-90 | F4 lateral: dedos juntos 90 -> separado 150 (abduccion hacia 150)
//   Muneca:  adelante 90 (derecha) -> 110 (atras 70) | lateral 90 (centro; antes 100, cambiado 2026-12-05: con 100 la mano recta quedaba de costado) -> 120 menique / 76 pulgar
// Sentido de los laterales dicho por la usuaria (2026-12-05): if4 hacia 0 = abduccion (se aleja
// del medio), mnf4 hacia 150 = abduccion. La aduccion (pasar de 90 hacia el otro lado) no se usa.
// ESTIRADO / HOME de los dedos que en la planilla van a 0 (F1 de cada dedo y nudillos de indice,
// medio, anular y menique). 2026-12-06: en 0 (500 us) algunos servos se movian solos en HOME
// (borde del servo o tope del tendon): se prueba con 5 (~560 us). Volver a 0 si no cambia nada.
#define ESTIRADO_DEDOS 5
#define CANT_CANALES 16
//                          sensor                    PCA                pulso                         estirado doblado otro lado   HOME
ServoDedo SERVOS[CANT_CANALES] = {
  {"pf1 MG92B",  "F1",   SENSOR_FLEX, 0,              4,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS, 140, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 1 flex 1: pulgar F1
  {"if1 MG92B",  "F2",   SENSOR_FLEX, 1,              1,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS, 160, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 2 flex 2: indice F1
  {"mf1 MG92B",  "F3",   SENSOR_FLEX, 2,              7,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS, 140, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 3 flex 3: medio F1
  {"af1 MG92B",  "F4",   SENSOR_FLEX, 3,              9,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS, 130, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 4 flex 4: anular F1
  {"mnf1 MG92B", "F5",   SENSOR_FLEX, 4,              11,                MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS, 130, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 5 flex 5: menique F1
  {"mcb+mcf",    "F6",   SENSOR_FLEX, 5,              CANAL_MUNECA,      DS3225_MIN_US, DS3225_MAX_US,  90, 110, SIN_OTRO_LADO,  90},  // 6 flex 6: muneca adelante
  {"mcb+mcf",    "F7",   SENSOR_FLEX, 6,              CANAL_MUNECA,      DS3225_MIN_US, DS3225_MAX_US,  90, 120, 76,             90},  // 7 flex 7: muneca lateral
  {"pf4 MG90S",  "Bpul", SENSOR_POT,  POT_BASE + 0,   5,                 MG90S_MIN_US, MG90S_MAX_US,    25,  95, SIN_OTRO_LADO,  25},  // 8 pulgar F4 (apertura). 2026-12-06: 15 -> 25 (en 15 chocaba con la palma)
  {"if4 MG92B",  "Bind", SENSOR_POT,  POT_BASE + 1,   2,                 MG92B_MIN_US, MG92B_MAX_US,    90,   0, SIN_OTRO_LADO,  90},  // 9 indice F4 (lateral): hacia 0 = abduccion
  {"anular F4",  "Banu", SENSOR_POT,  POT_BASE + 3,   SERVO_DESACTIVADO, MG92B_MIN_US, MG92B_MAX_US,     0, 180, SIN_OTRO_LADO,   0},  // 10 apertura anular: sin motor
  {"mnf4 MG92B", "Bmen", SENSOR_POT,  POT_BASE + 4,   12,                MG92B_MIN_US, MG92B_MAX_US,    90, 150, SIN_OTRO_LADO,  90},  // 11 menique F4 (lateral): hacia 150 = abduccion
  {"pf3 MG92B",  "Apul", SENSOR_POT,  POT_ARRIBA + 0, 3,                 MG92B_MIN_US, MG92B_MAX_US,    30, 115, SIN_OTRO_LADO,  30},  // 12 pulgar F3 (nudillo)
  {"if3 MG92B",  "Aind", SENSOR_POT,  POT_ARRIBA + 1, 0,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS,  90, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 13 indice F3 (nudillo)
  {"af3 MG92B",  "Aanu", SENSOR_POT,  POT_ARRIBA + 3, 8,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS,  85, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 14 anular F3 (nudillo)
  {"mnf3 MG92B", "Amen", SENSOR_POT,  POT_ARRIBA + 4, 10,                MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS,  90, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 15 menique F3 (nudillo)
  {"mf3 MG92B",  "Amed", SENSOR_POT,  POT_ARRIBA + 2, 6,                 MG92B_MIN_US, MG92B_MAX_US, ESTIRADO_DEDOS,  90, SIN_OTRO_LADO, ESTIRADO_DEDOS},  // 16 medio F3 (nudillo, M2 C3)
};
// Indices en SERVOS[] usados por la compensacion del pulgar
#define CANAL_FLEX_PULGAR     0    // canal 1
#define CANAL_APERTURA_PULGAR 7    // canal 8
#define CANAL_NUDILLO_PULGAR  11   // canal 12

// =====================================================
// MUNECA DIFERENCIAL (2 servos de 25 kg: A = mcb en PCA 13, B = mcf en PCA 14;
// misma mezcla que el programa de la camara: mcb = centro + P + L, mcf = centro - P + L)
// =====================================================
// Misma convencion que la prueba y que "Arduino prueba colo/prueba_diferencial_muneca":
//   adelante/atras (canal 6, angulo P): los dos giran lo mismo en sentido INVERSO
//   lateral (canal 7, angulo L):        los dos giran lo mismo en el MISMO sentido
//   A = 90 + (P - 90) + (L - 90)     B = 90 - (P - 90) + (L - 90)
// HOME: P = 90, L = 90 -> los dos servos en 90 (mano recta, igual que el programa de la camara).
#define CANAL_PCA_MUNECA_A 13   // mcb
#define CANAL_PCA_MUNECA_B 14   // mcf
#define CENTRO_MUNECA      90
#define INVERTIR_ADELANTE  false   // true si adelante/atras va al reves
#define INVERTIR_LATERAL   false   // true si el lateral va al reves
// Limite de CADA servo. Si una combinacion pide mas, se achican los dos movimientos en la
// misma proporcion (la direccion se mantiene)
#define LIMITE_MUNECA_MIN  70
#define LIMITE_MUNECA_MAX  120

// =====================================================
// COMPENSACION DEL PULGAR
// =====================================================
// Al abrir la apertura del pulgar, el tendon del nudillo (que pasa por la base) se estira y la
// falange se cae en proporcion al giro. El servo del nudillo la acompana:
//   servo del nudillo = angulo del nudillo + K x max(apertura - 11 - ZONA, 0)
// Los primeros ZONA grados de apertura no compensan (si no, el pulgar se cierra y choca con la
// palma antes de que la apertura lo saque). Se aplica en el mismo momento que se mueve la apertura.
// K se calibra con g en la prueba "2. Mano - Servos_esp32_PCA" y se guarda en la memoria (NVS
// "mano", "kPulgar2"): este receptor lee el mismo valor. Comando k para verlo o cambiarlo.
// DESACTIVADA desde 2026-12-05: con la mano nueva ningun motor interfiere con otro (igual que
// en "9. Mano - ESP32 Control_camara"). Para volver a usarla, poner COMPENSAR_PULGAR en true.
#define COMPENSAR_PULGAR      false
#define APERTURA_PULGAR_MIN   15.0f
#define ZONA_SIN_COMPENSACION 30.0f
#define K_PULGAR_INICIAL      0.43f   // si nunca se calibro: +30 gr de nudillo con la apertura en 110
#define K_PULGAR_MAXIMO       2.0f
float kPulgar = K_PULGAR_INICIAL;

// =====================================================
// GANANCIA (SENSIBILIDAD) DE CADA CANAL
// =====================================================
// El robot llega a su maximo con 1/GANANCIA del doblez calibrado (1.43 -> con el 70%).
// 1 = sin ganancia. Se cambia con el comando g (g13 1.6 = canal 13) y se guarda en la memoria.
// Valor inicial (si nunca se cambio): indice, medio y anular (flex y potenciometros).
#define GANANCIA_DEDOS   1.43f
#define GANANCIA_MAXIMA  4.0f
const uint8_t CANALES_CON_GANANCIA[] = {2, 3, 4, 13, 14, 16};   // numeros de canal (1 a 16)
// ABDUCCION (2026-12-06): con el guante puesto los potes de la base cambian poco al separar los
// dedos (pulgar ~4700, indice ~3400, menique ~1900 cuentas) y el servo casi no se movia.
// pf4 e if4 llegan al maximo con el 50% de la separacion calibrada, mnf4 con el 40%.
const struct { uint8_t canal; float ganancia; } GANANCIA_ABDUCCION[] = {
  {8, 2.0f},    // Bpul -> pf4 (apertura del pulgar)
  {9, 2.0f},    // Bind -> if4
  {11, 2.5f},   // Bmen -> mnf4
};
// Zona muerta junto al estirado de las abducciones (2026-12-06): los potes de la base se corren
// unas 400-900 cuentas con la mano quieta y, con la ganancia, pf4 quedaba medio abierto (37-58 en
// vez de 15) haciendo fuerza. El servo no se mueve hasta pasar este % de la separacion calibrada
// (despues se aplica la ganancia: con 0.25 y x2 llega al maximo con el 62%).
#define ZONA_ABDUCCION 0.25f
bool esAbduccion(int i) {
  for (const auto &g : GANANCIA_ABDUCCION) if (g.canal - 1 == i) return true;
  return false;
}
// Nombre en la memoria (NVS). Se cambio de "ganancia" a "ganancia2" el 2026-12-06 para que las
// ganancias nuevas de la abduccion se apliquen aunque ya hubiera valores guardados.
#define NVS_GANANCIA "ganancia2"
float ganancia[CANT_CANALES];

#define R_FIJA_GUANTE 10000.0f    // divisor de cada flex en el guante (10k arriba, flex abajo)
#define VCC_GUANTE    3.3f

// LECTURA DEL FLEX: el guante manda la resistencia REAL de cada flex, que BAJA
// al doblarlo. Todo el receptor (umbrales, calibracion, muneca, otro lado) se
// armo con la formula vieja del guante, en la que el valor SUBIA al doblar; esa
// formula daba exactamente R_FIJA^2 / R real (proporcional a la conductancia del
// flex). Se sigue trabajando con esa lectura: los umbrales y la calibracion
// guardada siguen valiendo. Los "ohm" de la calibracion son de esta lectura.
float lecturaFlex(uint32_t r) {
  return r == 0 ? 9999999.0f : R_FIJA_GUANTE * R_FIJA_GUANTE / (float)r;
}

// Valor del sensor de cada canal en un paquete (lectura del flex, cuentas para potenciometros)
float valorCanal(const PaqueteGuante &p, int i) {
  const ServoDedo &s = SERVOS[i];
  return s.tipoSensor == SENSOR_FLEX ? lecturaFlex(p.resistencia[s.sensor]) : (float)p.pot[s.sensor];
}
bool esPotBase(int i) { return SERVOS[i].tipoSensor == SENSOR_POT && SERVOS[i].sensor < POT_ARRIBA; }

bool esBidireccional(int i) { return SERVOS[i].anguloOtroLado != SIN_OTRO_LADO; }

// =====================================================
// MOVIMIENTO CONTINUO DE LOS SERVOS
// =====================================================
// El guante manda 25 paquetes por segundo y el conversor (ADS) mide la
// resistencia de a ~12 ohm, que en un dedo son 3 a 7 grados: si el servo se
// moviera directo a cada valor que llega, avanzaria a saltos. Por eso cada
// paquete solo fija el OBJETIVO, y el servo se acerca a el 100 veces por
// segundo con un suavizado (los saltos se convierten en rampas).
#define PERIODO_SERVOS_MS 10       // actualizacion de los servos (100 por segundo)
#define SUAVIZADO_SERVOS  0.20f    // fraccion de la distancia al objetivo por actualizacion
                                   // (mas chico = mas suave pero mas lento; 0.20 -> ~45 ms)
#define VELOCIDAD_MAXIMA  250.0f   // grados por segundo
// Zona muerta con histeresis: el servo arranca si el objetivo se aleja mas de
// ARRANQUE y para cuando queda a menos de PARADA (asi el ruido de la medicion
// no lo hace temblar quieto)
#define ZONA_ARRANQUE 1.5f         // grados
#define ZONA_PARADA   0.3f         // grados

// =====================================================
// HOME
// =====================================================
// Al encender, la mano va a HOME y se queda ahi hasta que el guante esta
// conectado y calibrado; recien ahi empieza a seguirlo (a velocidad limitada).
// El comando h la lleva a HOME y la deja quieta ahi (h otra vez: sigue al guante).
#define VELOCIDAD_HOME     60.0f   // grados por segundo yendo a HOME (despacio)
#define ESPERA_HOME_MS     1500    // tiempo en HOME antes de empezar a seguir al guante
#define VOLVER_HOME_SIN_SENAL 1    // 1: si se pierde el guante (apagado o sin comunicacion) la
                                   //    mano vuelve a HOME y espera ahi; cuando el guante vuelve
                                   //    a aparecer, lo sigue de nuevo (despues de ESPERA_HOME_MS)
                                   // 0: se queda quieta en la ultima posicion
                                   // (con la PARADA DE EMERGENCIA activa se queda quieta igual)

// Suavizado de la resistencia: mas chico = mas suave pero mas lento
#define ALPHA 0.3f

// Histeresis: el conversor del guante mide de a escalones de ~2 mV y una
// lectura que queda justo entre dos escalones salta de uno a otro. Con un flex
// de poco recorrido (~200 ohm entre estirado y doblado) un escalon son 20-30
// grados y el dedo tiembla quieto. El valor que mueve al servo solo cambia
// cuando el filtrado se aleja mas de HISTERESIS_ESCALONES escalones.
#define HISTERESIS_ESCALONES 0.8f
#define ESCALON_ADS_V 0.002f      // 16 cuentas del ADS a +-4.096 V (ver transmisor)
#define ESCALON_POT   16.0f       // el mismo escalon, en cuentas

// Cuanto cambia la lectura r de un flex (ver lecturaFlex) con un escalon del conversor
float escalonFlex(float r) {
  return (R_FIJA_GUANTE + r) * (R_FIJA_GUANTE + r) / (R_FIJA_GUANTE * VCC_GUANTE) * ESCALON_ADS_V;
}

// Sigue al valor medido, pero solo cuando se aleja mas que la banda
float aplicarHisteresis(float anterior, float medido, float banda) {
  if (anterior < 0) return medido;
  if (medido > anterior + banda) return medido - banda;
  if (medido < anterior - banda) return medido + banda;
  return anterior;
}

#define I2C_SDA 21
#define I2C_SCL 22

// =====================================================
// PROTECCION POR BAJA TENSION DE LOS SERVOS
// =====================================================
// Se mide la tension V+ de los servos con el modulo "sensor de voltaje 0-25 V"
// (divisor de 30k y 7.5k), conectado en paralelo, sin cortar nada:
//   bornera VCC del modulo -> pin V+ de la tira de pines del PCA9685
//   bornera GND del modulo -> GND
//   pin S del modulo       -> GPIO34 (ADC1: el ADC2 no funciona con WiFi/ESP-NOW)
// Con dos resistencias sueltas (10k de V+ a GPIO34 y 4.7k de GPIO34 a GND)
// cambiar DIVISOR_TENSION por ((10000.0f + 4700.0f) / 4700.0f).
//
// Tensiones de los servos (hoja de datos): MG90S y MG92B 4.8 a 6.0 V,
// DS3225 4.8 a 6.8 V. Por debajo de 4.8 V pierden fuerza; los DS3225 son
// digitales y alrededor de 4.0-4.5 V su microcontrolador se puede reiniciar
// y el servo salta a cualquier lado. El ESP32 tambien se alimenta de esta
// fuente (VIN -> regulador 3.3 V, que necesita ~4.3 V en VIN).
// PROTECCION_TENSION false: la tension se sigue midiendo y mostrando (pagina, comando v, aviso de
// tension baja), pero con tension critica o de corte la mano NO va a HOME ni apaga los servos.
// 2026-12-13: desactivada un rato para pruebas y vuelta a activar (pedido de la usuaria) con
// TENSION_CRITICA 4.1 V (antes 4.3). Si se cambian los umbrales, cambiar tambien el texto de la
// pagina del guante (pagina.h, "Aviso < 4.6 V · HOME < ...").
#define PROTECCION_TENSION true
#define PIN_TENSION        34
#define DIVISOR_TENSION    ((30000.0f + 7500.0f) / 7500.0f)   // modulo 0-25 V: divide por 5
#define TENSION_AVISO      4.6f   // V: aviso por el monitor (todavia sigue al guante)
#define TENSION_CRITICA    4.1f   // V: deja de seguir al guante y va a HOME (mano abierta: suelta el objeto)
#define TENSION_CORTE      3.9f   // V: apaga los servos (quedan sueltos, sin fuerza) para que no salten
#define TENSION_RECUPERADA 4.8f   // V: por encima de esto se puede rearmar con h
#define TIEMPO_CRITICO_MS  150    // tiene que estar por debajo este tiempo seguido (los picos de
                                  // un instante al arrancar un servo no cuentan)
#define TIEMPO_RECUPERADA_MS 3000 // tiene que estar recuperada este tiempo seguido para rearmar
#define TENSION_SIN_DIVISOR 2.0f  // V: si al encender se lee menos, el divisor no esta conectado
#define MUESTRAS_TENSION   8      // muestras del ADC promediadas en cada lectura (cada 5 ms)
#define FILTRO_TENSION     0.1f   // filtro de la lectura: ~50 ms (con 0.3 = 15 ms el ruido era ±0.2 V).
                                  // Un bajon real a menos de 4.3 V igual actua en ~0.2 s

// =====================================================
// CALIBRACION DE LOS FLEX (ohms)
// =====================================================
// Valores por si nunca se calibro (medidos con el flex 1 en la prueba).
// Cada flex tiene distinta resistencia estirado (2800 a 5000 ohm), asi que
// sin calibracion el doblado se toma como estirado + RANGO_INICIAL.
#define R_PLANO_INICIAL   2900
#define RANGO_INICIAL     1300

// 1: los primeros paquetes (con la mano ESTIRADA) definen el estirado
#define CALIBRAR_PLANO_AL_INICIO 1
#define PAQUETES_CALIBRACION     25   // ~1 s
// CERO CON EL BOTON HOME (2026-12-07): al encender la mano espera en HOME. Con el guante puesto,
// mano recta y muneca derecha, al apretar HOME para volver a seguir al guante (HOME -> HOME) se
// toma el cero: el estirado de cada dedo y el centro de la muneca, SIN cambiar los recorridos
// (igual que z). Sirve tambien en medio del uso si algo se corrio. 0 = como antes (cero al encender)
#define CERO_CON_HOME            1
#define PAQUETES_CERO            50   // ~2 s
#define LECTURA_MINIMA_CERO      1000 // menos que esto = sensor desconectado (flex ~2700-4500, potes > 8000): no se toma
// CORRECCION AUTOMATICA DE DERIVA (comando e): en los flex de los dedos y los potes de los nudillos
//  - si el dedo marca "mas estirado que el estirado", el estirado se corre ahi en el momento
//  - si en los ultimos AUTO_CERO_BLOQUES x AUTO_CERO_BLOQUE_MS el dedo nunca volvio al estirado,
//    el estirado sube de a poco hacia lo mas estirado que se vio
//  - como mucho AUTO_CERO_MAX del recorrido (para no perder la calibracion con el puno cerrado)
// Se vuelve a cero con cada calibracion o cero. e = ver, e0 = apagar, e1 = prender (se guarda)
#define AUTO_CERO_TOL            0.03f   // fraccion del recorrido que se tolera sin corregir
#define AUTO_CERO_MAX            0.25f
#define AUTO_CERO_BLOQUE_MS      5000
#define AUTO_CERO_BLOQUES        9       // ventana de 45 s
#define AUTO_CERO_SUBIDA         0.5f    // que parte de lo que falta se corrige en cada bloque
const uint8_t CANALES_AUTO_CERO[] = {1, 2, 3, 4, 5, 12, 13, 14, 15, 16};   // numero de canal

// Calibracion guiada (comando c), en 3 fases:
//   1 ABIERTA : mano abierta, dedos estirados y JUNTOS, muneca derecha -> estirado de todo
//   2 CERRADA : cerrar la mano (flex y nudillos) y mover la muneca      -> doblado de flex y pot. de arriba
//   3 SEPARAR : mano abierta, separar los dedos hacia los costados      -> doblado de pot. de la base
#define CAL_ABIERTA_MS 4000
#define CAL_CERRADA_MS 10000   // tiempo para cerrar la mano y llevar la muneca a todos lados
#define CAL_CERRADA_COMPLETA_MS 6000   // calibracion completa (boton del guante): solo cerrar la
                                       // mano, la muneca se calibra despues con sus posturas
#define CAL_SEPARAR_MS 6000    // tiempo para abrir y separar los dedos
#define RANGO_MINIMO   100     // ohms: si un flex cambia menos, no se calibra (2026-12-06: 150 -> 100, con el guante puesto F4 cambia ~150)
                               // (con el guante puesto el pulgar y el anular cambian ~250)
#define RANGO_MINIMO_POT 300   // cuentas (~37 mV, ~3 grados del potenciometro)
// Limites de lectura del potenciometro (modo ajuste, comando w)
#define POT_TOPE       26300   // ~3.3 V: el potenciometro esta al final de su giro
#define POT_CERCA_TOPE 23000   // con el dedo estirado no deberia pasar de aca
#define POT_PISO       200     // ~0 V: el otro final del giro
#define MARGEN_DOBLADO 0.05f   // el doblado queda un 5% antes del maximo medido

// Potenciometros sin calibrar: estirado = doblado (el servo queda quieto en
// el angulo de estirado hasta que se calibren con c). Su sentido (sube o baja
// al mover el dedo) depende de como esta montado: la calibracion lo detecta.

// Flex bidireccional (muneca lateral, pre-curvado): hacia el pulgar el flex
// se endereza y BAJA la resistencia
#define RANGO_INICIAL_OTRO_LADO 500   // ohms por debajo del centro si nunca se calibro
#define RANGO_MINIMO_OTRO_LADO  100   // ohms: si cambia menos, no se calibra ese lado
// El flex no vuelve siempre exactamente al mismo valor en el centro: zona
// muerta alrededor del centro donde el servo queda quieto en el centro
#define ZONA_CENTRO 0.10f             // 10% del recorrido hacia el menique
#define ZONA_CENTRO_OTRO_LADO 0.10f   // 10% del recorrido hacia el pulgar (pre-curvado:
                                      // los dos lados tienen recorrido parecido)

// =====================================================
// COMPENSACION DE LA MUNECA (flex 6, 7 y 8)
// =====================================================
// Por como estan en el guante, los flex de la muneca se arrastran entre si:
// al doblarla hacia adelante suben el 6 y TAMBIEN los dos laterales (7 y 8),
// y al llevarla a un costado el 6 tambien cambia un poco. El flex 8 (costado
// del pulgar) se agrego para poder separar los dos movimientos.
// La calibracion de muneca (comando m) mide cuanto cambia cada flex en cada
// postura (adelante, costado del menique, costado del pulgar) con el guante
// puesto, y en cada paquete:
//   1) COSTADO, solo con los flex 7 y 8: hacia adelante cambian en una
//      proporcion fija (casi iguales); hacia un costado uno sube y el otro baja
//      o no cambia. Lo que (R7, R8) se aparta de la proporcion de adelante es
//      costado; lo que la respeta es adelante y NO mueve el servo lateral.
//      (si adelante los dos subieran exactamente igual, el costado seria
//      simplemente la diferencia R8 - R7). El sentido de ese apartamiento dice
//      hacia que costado va, y su tamano comparado con el de la calibracion,
//      cuanto (0 a 1).
//   2) ADELANTE, con el flex 6, restandole lo que sube por ese costado
//      (medido en la calibracion): un costado puro NO mueve el servo de adelante.
#define FLEX_MUNECA_ADELANTE 5   // flex 6 (indice 5): adelante (canal 6, diferencial mcb+mcf)
#define FLEX_MUNECA_LATERAL  6   // flex 7 (indice 6): costado (canal 7, diferencial mcb+mcf)
#define FLEX_MUNECA_PULGAR   7   // flex 8 (indice 7): costado del pulgar, sin servo propio
// Los tres flex de la muneca, en el orden de los arreglos de la compensacion
const uint8_t FLEX_MUNECA[3] = {FLEX_MUNECA_ADELANTE, FLEX_MUNECA_LATERAL, FLEX_MUNECA_PULGAR};
enum { M6, M7, M8 };

// Calibracion de muneca: un costado se usa si los flex 7 y 8 cambian al menos
// esto (entre los dos) y distinto que hacia adelante: SEPARACION_MINIMA = 0
// seria igual que adelante, 1 = totalmente distinto (por ejemplo, adelante los
// dos suben igual y hacia el costado uno sube y el otro baja lo mismo)
#define RANGO_MINIMO_COSTADO 100      // ohms (2026-12-05: 150 -> 100, en la carcasa el menique dio 137)
#define SEPARACION_MINIMA    0.20f    // 2026-12-05: 0.30 -> 0.20 (el pulgar dio 30.4%, justo en el limite)
// Cambio minimo del flex 6 hacia adelante para aceptar la calibracion (2026-12-05: 300 -> 150;
// en la carcasa el flex 6 recorre ~225 ohm, bastante mas que su ruido de ~15)
#define RANGO_MINIMO_ADELANTE 100     // ohms
// Si hacia adelante los flex 7 y 8 casi no cambian, se toma que adelante
// los mueve igual (cualquier cambio igual en los dos no es costado)

// El flex 6 tampoco vuelve siempre al mismo valor (+~90 ohm despues de doblarlo)
// 2026-11-15: con 0.20 y llegando a 110 recien con el doblez de la calibracion la muneca casi no
// iba hacia adelante con el guante -> zona mas chica y GANANCIA: llega a 110 con
// ZONA + (1 - ZONA) / GANANCIA del doblez calibrado (0.10 y 1.6 -> ~66%, unos 245 ohm)
#define ZONA_CENTRO_ADELANTE 0.10f
#define GANANCIA_ADELANTE    3.0f   // 2026-12-05: 1.6 -> 3.0 (llega a 110 con el 40% del doblez calibrado; antes 66%)
// Zona muerta del costado (fraccion del recorrido de la calibracion). Despues
// de doblarse, el flex 7 tarda unos segundos en volver a su valor, y cerrar el
// puno tira de los flex 7 y 8: con la muneca derecha eso da hasta ~40% de
// costado (prueba del 2026-10-31). Mas grande = menos falsos movimientos pero
// el servo lateral arranca mas tarde.
#define ZONA_CENTRO_COSTADO 0.30f
// Cuanto suben los laterales al doblar hacia adelante varia un poco, y la
// diferencia parece un costado: con la muneca hacia adelante la zona muerta
// del costado crece hasta este porcentaje del recorrido que queda
#define ZONA_LATERAL_EXTRA_ADELANTE 0.40f

// Calibracion de muneca: cada postura dura CAL_POSTURA_MS y se promedian los
// valores despues de CAL_DESCARTE_MS (el tiempo de llegar a la postura)
// (leer la indicacion en voz alta tarda ~3 s: se promedian los ultimos 3 s)
#define CAL_POSTURA_MS  7000
#define CAL_CENTRO_MS   6000
#define CAL_DESCARTE_MS 4000

#define TIMEOUT_SENAL_MS 500   // sin paquetes durante este tiempo -> SIN SENAL

// =====================================================

#define CANT_SALIDAS_PCA 16
Adafruit_PWMServoDriver pca(0x40);
Preferences memoria;
QueueHandle_t cola;

typedef struct {
  PaqueteGuante datos;
  uint32_t t_rx_ms;
  uint8_t mac[6];   // de quien vino (para mandarle el paquete de vuelta)
} Recepcion;

uint32_t rPlano[CANT_CANALES], rDoblado[CANT_CANALES];
uint32_t rOtroLado[CANT_CANALES];   // solo flex bidireccionales: resistencia doblado hacia el otro lado
bool calibracionGuardada = false;
int canalesGuardados = 0;          // canales con calibracion en la memoria (una vieja puede tener menos)
bool modoAjuste = false;           // comando w: muestra solo los potenciometros
float rFiltrada[CANT_CANALES];
float rFiltradaMuneca[3];            // R6, R7, R8 filtradas (el flex 8 no es un canal)
float rEstable[CANT_CANALES];        // filtradas + histeresis: las que mueven los servos
float rEstableMuneca[3];
float anguloServo[CANT_CANALES];     // angulo que tiene cada servo ahora
float objetivoServo[CANT_CANALES];   // angulo al que tiene que ir (segun el guante)
bool hayObjetivo = false;
uint32_t ultimaR[CANT_CANALES];
bool hayDatos = false;

// HOME: mientras enHome los servos van a anguloHome e ignoran al guante
bool enHome = true;          // al encender arranca en HOME
bool homeManual = false;     // comando h: se queda en HOME hasta otro h
bool homeBoton = false;      // boton HOME del guante: se queda en HOME hasta volver a apretarlo
uint32_t tEnHome = 0;        // cuando llegaron todos los servos a HOME (0 = todavia no)

// Botones del guante (ver BOTONES DEL GUANTE)
bool paradaEmergencia = false;   // boton de parada (con retencion): los servos no se mueven
int ultimoPedidoCal = -1;        // ultimo contador de calibracion del guante (-1 = sin dato)

// Paquete de vuelta al guante (LED de calibracion): se registra la MAC de la
// que llegan los paquetes del guante
uint8_t macGuante[6];
bool guanteRegistrado = false;

// Proteccion por baja tension
float tension = 0;              // V+ de los servos (filtrada)
float factorTension = 1.0f;     // correccion por la tolerancia de las resistencias (comando v)
bool divisorConectado = false;  // se decide al encender
bool fallaTension = false;      // tension critica: en HOME hasta rearmar con h
bool servosApagados = false;    // tension de corte: PWM apagado (servos sueltos)
bool avisoTension = false;

// Modo camara (pagina del guante): no sigue a los sensores del guante, sigue a la PC (ver MODO CAMARA)
bool modoCamara = false;
bool camaraIndependiente = false; // cam en el monitor de la mano: modo camara SIN depender del guante
                                  // (se ignoran su PARADA, su HOME y los botones de modo de la pagina)
int8_t ultimoModoGuante = -1;     // ultimo modo que mando el guante (-1 = todavia ninguno)
bool sueltosCamara = false;       // tecla X de la PC: servos sin pulso hasta el proximo 0
enum { CAM_HOME, CAM_ACTIVO } camEstado = CAM_HOME;

// Bateria del guante (la decide el transmisor)
bool bateriaGuanteBaja = false;   // en HOME hasta que el guante avise que se cargo
uint16_t bateriaGuante_mV = 0;    // 0 = el guante no puede medirla
uint8_t cargaGuante = CARGA_NO;   // si el guante esta enchufado al cargador

const char *textoCargaGuante() {
  return cargaGuante == CARGA_CARGANDO ? " cargando" : cargaGuante == CARGA_LLENA ? " llena" : "";
}

uint32_t recibidos = 0, perdidos = 0, ultimoSeq = 0, tUltimoRx = 0;
volatile uint32_t largoDistinto = 0;
bool sinSenalAvisado = false;

// Calibracion del estirado al inicio
bool calibrandoInicio = CALIBRAR_PLANO_AL_INICIO;
bool ceroEnCurso = false;              // la toma de calibrandoInicio es un cero pedido con HOME
bool esperandoCero = CERO_CON_HOME;    // al encender: en HOME hasta tomar el cero (HOME -> HOME)
// Correccion automatica de deriva
bool autoCero = true;
float autoDesvio[CANT_CANALES];        // cuanto se corrio el estirado (mismas unidades que el canal)
float autoMinBloque[CANT_CANALES];     // lo mas estirado del bloque actual (fraccion del recorrido)
float autoMinVentana[CANT_CANALES][AUTO_CERO_BLOQUES];
int autoBloquesLlenos = 0, autoIndice = 0;
uint32_t autoInicioBloque = 0;
uint32_t calCant = 0;
uint64_t calSuma[CANT_CANALES];
uint64_t calSumaMuneca[3];   // R6, R7, R8 (para volver a tomar el centro de la muneca compensada)

// Calibracion guiada
enum { CAL_NO, CAL_ABIERTA, CAL_CERRADA, CAL_SEPARAR, CAL_MUNECA } calEstado = CAL_NO;
// Pasos para la pagina del guante: c = 3, m = 7, boton CAL = 3 + 7 (la muneca sigue numerando)
uint8_t calPasoBase = 0, calPasosTotal = 0;
bool munecaDesdeCompleta = false;   // la muneca arranca despues de los dedos (boton CAL)
uint32_t calInicio = 0, calUltimoAviso = 0;
bool calCompleta = false;   // boton del guante: al terminar los dedos sigue con la muneca (como m)
float calMax[CANT_CANALES], calMin[CANT_CANALES];

// Calibracion de muneca (comando m): una fase por postura
enum { POSTURA_CENTRO, POSTURA_ADELANTE, POSTURA_MENIQUE, POSTURA_PULGAR, CANT_POSTURAS };

// Compensacion de la muneca: valores de los flex 6, 7 y 8 (en el orden M6, M7, M8)
typedef struct {
  float centro[3];                  // resistencia con la muneca derecha (guante puesto)
  float cambio[CANT_POSTURAS][3];   // cuanto cambia cada flex en cada postura respecto
                                    // del centro (la fila POSTURA_CENTRO no se usa)
} CalMuneca;
CalMuneca muneca;
bool munecaCalibrada = false;
typedef struct {
  uint8_t postura;
  uint16_t duracionMs;
  const char *aviso;    // lo que se imprime (y lee en voz alta el script de calibracion)
} FaseMuneca;
const FaseMuneca FASES_MUNECA[] = {
  {POSTURA_CENTRO,   CAL_CENTRO_MS,  "Muneca derecha y quieta"},
  {POSTURA_ADELANTE, CAL_POSTURA_MS, "Muneca hacia adelante, al maximo, y mantener"},
  {POSTURA_CENTRO,   CAL_CENTRO_MS,  "Volver al centro"},
  {POSTURA_MENIQUE,  CAL_POSTURA_MS, "Muneca al costado del menique, al maximo, y mantener"},
  {POSTURA_CENTRO,   CAL_CENTRO_MS,  "Volver al centro"},
  {POSTURA_PULGAR,   CAL_POSTURA_MS, "Muneca al costado del pulgar, al maximo, y mantener"},
  {POSTURA_CENTRO,   CAL_CENTRO_MS,  "Volver al centro"},
};
const int CANT_FASES_MUNECA = sizeof(FASES_MUNECA) / sizeof(FASES_MUNECA[0]);
int faseMuneca = 0;
float munSuma[CANT_POSTURAS][3];
uint32_t munCant[CANT_POSTURAS];

#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onRecibido(const esp_now_recv_info_t *info, const uint8_t *datos, int largo) {
#else
void onRecibido(const uint8_t *mac, const uint8_t *datos, int largo) {
#endif
  if (largo != sizeof(PaqueteGuante)) { largoDistinto++; return; }
  if (datos[0] != TIPO_GUANTE) return;
  Recepcion r;
  memcpy(&r.datos, datos, sizeof(PaqueteGuante));
  r.t_rx_ms = millis();
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  memcpy(r.mac, info->src_addr, 6);
#else
  memcpy(r.mac, mac, 6);
#endif
  xQueueSend(cola, &r, 0);
}

// =====================================================
// SERVOS (PCA9685 a 50 Hz: 20000 us en 4096 pasos)
// =====================================================
void escribirPulso(uint8_t canalPCA, uint16_t minUs, uint16_t maxUs, float angulo) {
  angulo = constrain(angulo, 0.0f, 180.0f);
  float us = minUs + angulo * (maxUs - minUs) / 180.0f;
  pca.setPWM(canalPCA, 0, (uint16_t)lroundf(us * 4096.0f / 20000.0f));
}

// Muneca: angulos de los dos DS3225 a partir de adelante (P) y lateral (L)
float anguloMunecaA = 90, anguloMunecaB = 90;   // ultimo enviado (para s)
void calcularServosMuneca(float adelante, float lateral, float &a, float &b) {
  float x = adelante - CENTRO_MUNECA, y = lateral - CENTRO_MUNECA;
  if (INVERTIR_ADELANTE) x = -x;
  if (INVERTIR_LATERAL) y = -y;
  float k = 1.0f;   // si un servo se pasa del limite, se achican x e y juntos
  float d[2] = {x + y, -x + y};
  for (int j = 0; j < 2; j++) {
    if (d[j] > LIMITE_MUNECA_MAX - CENTRO_MUNECA) k = min(k, (LIMITE_MUNECA_MAX - CENTRO_MUNECA) / d[j]);
    if (d[j] < LIMITE_MUNECA_MIN - CENTRO_MUNECA) k = min(k, (LIMITE_MUNECA_MIN - CENTRO_MUNECA) / d[j]);
  }
  a = CENTRO_MUNECA + k * (x + y);
  b = CENTRO_MUNECA + k * (-x + y);
}

// i = canal 6 o 7 con su angulo nuevo; el otro movimiento sale de anguloServo[]
void escribirMuneca(int i, float angulo) {
  float adelante = i == FLEX_MUNECA_ADELANTE ? angulo : anguloServo[FLEX_MUNECA_ADELANTE];
  float lateral = i == FLEX_MUNECA_LATERAL ? angulo : anguloServo[FLEX_MUNECA_LATERAL];
  calcularServosMuneca(adelante, lateral, anguloMunecaA, anguloMunecaB);
  escribirPulso(CANAL_PCA_MUNECA_A, DS3225_MIN_US, DS3225_MAX_US, anguloMunecaA);
  escribirPulso(CANAL_PCA_MUNECA_B, DS3225_MIN_US, DS3225_MAX_US, anguloMunecaB);
}

// Grados que se suman al servo del nudillo del pulgar con la apertura en ese angulo
float compensacionPulgar(float apertura) {
  if (!COMPENSAR_PULGAR) return 0;
  return kPulgar * max(apertura - APERTURA_PULGAR_MIN - ZONA_SIN_COMPENSACION, 0.0f);
}

void escribirNudilloPulgar(float nudillo, float apertura) {
  const ServoDedo &s = SERVOS[CANAL_NUDILLO_PULGAR];
  if (s.canal >= CANT_SALIDAS_PCA) return;
  escribirPulso(s.canal, s.minUs, s.maxUs, min(nudillo + compensacionPulgar(apertura), 180.0f));
}

void escribirServo(int i, float angulo) {
  if (servosApagados || sueltosCamara) return;   // corte por baja tension o X de la PC: nada mueve los servos
  const ServoDedo &s = SERVOS[i];
  if (s.canal == SERVO_DESACTIVADO) return;
  if (s.canal == CANAL_MUNECA) { escribirMuneca(i, angulo); return; }
  if (i == CANAL_NUDILLO_PULGAR) { escribirNudilloPulgar(angulo, anguloServo[CANAL_APERTURA_PULGAR]); return; }
  escribirPulso(s.canal, s.minUs, s.maxUs, angulo);
  // El nudillo del pulgar acompana a la apertura en el mismo momento
  if (i == CANAL_APERTURA_PULGAR) escribirNudilloPulgar(anguloServo[CANAL_NUDILLO_PULGAR], angulo);
}

// Salida del PCA9685 que usa algun canal (los dos de la muneca cuentan)
bool salidaUsada(int canalPCA) {
  if (canalPCA == CANAL_PCA_MUNECA_A || canalPCA == CANAL_PCA_MUNECA_B) return true;
  for (int i = 0; i < CANT_CANALES; i++)
    if (SERVOS[i].canal == canalPCA) return true;
  return false;
}

// Texto de la salida del PCA de un canal (para los mensajes)
const char *textoPCA(int i) {
  static char txt[8];
  uint8_t c = SERVOS[i].canal;
  if (c == CANAL_MUNECA) snprintf(txt, sizeof(txt), "%d+%d", CANAL_PCA_MUNECA_A, CANAL_PCA_MUNECA_B);
  else if (c == SERVO_DESACTIVADO) snprintf(txt, sizeof(txt), "--");
  else snprintf(txt, sizeof(txt), "%d", c);
  return txt;
}

// =====================================================
// PCA9685: CONFIGURACION Y VIGILANCIA
// =====================================================
// Si la alimentacion logica del PCA9685 tiene un bajon, el chip se reinicia y
// queda DORMIDO (sin pulsos: los servos no se mueven) pero sigue respondiendo
// por I2C. Se revisa cada PERIODO_PCA_MS y si se reinicio se vuelve a configurar.
#define PCA_DIRECCION   0x40
#define PCA_MODE1       0x00
#define PCA_PRESCALE    0xFE
#define PCA_MODE1_SLEEP 0x10
#define PCA_MODE1_EXTCLK 0x40   // reloj externo: el modulo no tiene, sin esto no hay pulsos. Queda
                                // "pegado": solo lo borra cortar la alimentacion o el reset por software
#define PERIODO_PCA_MS  1000

// Reset por software (llamada general I2C 0x00 + 0x06): deja el PCA9685 como
// recien encendido, incluido el bit EXTCLK que pudo quedar puesto por un glitch del I2C
void resetSoftwarePCA() {
  Wire.beginTransmission(0x00);
  Wire.write(0x06);
  Wire.endTransmission();
  delay(2);
}

int prescaleEsperado = -1;   // el que queda despues de setPWMFreq(50)
uint32_t reiniciosPCA = 0;

int leerRegistroPCA(uint8_t reg) {
  Wire.beginTransmission(PCA_DIRECCION);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return -1;
  if (Wire.requestFrom(PCA_DIRECCION, 1) != 1) return -1;
  return Wire.read();
}

// Configura el PCA9685 (50 Hz) y apaga los canales sin servo
void configurarPCA() {
  resetSoftwarePCA();
  pca.begin();
  pca.setPWMFreq(50);
  delay(10);
  for (int canal = 0; canal < CANT_SALIDAS_PCA; canal++) {
    if (!salidaUsada(canal)) pca.setPWM(canal, 0, 4096);   // 4096 = salida siempre apagada
  }
  prescaleEsperado = leerRegistroPCA(PCA_PRESCALE);
}

// Se llama seguido desde loop()
void revisarPCA() {
  static uint32_t tRevision = 0, tAvisoNoResponde = 0;
  uint32_t ahora = millis();
  if (ahora - tRevision < PERIODO_PCA_MS) return;
  tRevision = ahora;

  int mode1 = leerRegistroPCA(PCA_MODE1);
  int prescale = leerRegistroPCA(PCA_PRESCALE);
  if (mode1 < 0 || prescale < 0) {
    if (ahora - tAvisoNoResponde > 5000) {
      tAvisoNoResponde = ahora;
      consola.println(">>> PCA9685: NO RESPONDE por I2C: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND del PCA9685");
    }
    return;
  }
  if (!(mode1 & (PCA_MODE1_SLEEP | PCA_MODE1_EXTCLK)) && prescale == prescaleEsperado) return;

  reiniciosPCA++;
  consola.printf(">>> PCA9685 SE REINICIO (MODE1 0x%02X, prescale %d en vez de %d): se vuelve a configurar."
                " Revisar su alimentacion VCC/GND (bajones)\n", mode1, prescale, prescaleEsperado);
  configurarPCA();
  if (servosApagados || sueltosCamara) {
    for (int canal = 0; canal < CANT_SALIDAS_PCA; canal++) pca.setPWM(canal, 0, 4096);
  } else {
    for (int i = 0; i < CANT_CANALES; i++) escribirServo(i, anguloServo[i]);
  }
}

// =====================================================
// HOME
// =====================================================
// Flex 1 y nudillo del pulgar en HOME (extendidos)
bool pulgarExtendido() {
  return fabsf(anguloServo[CANAL_FLEX_PULGAR] - SERVOS[CANAL_FLEX_PULGAR].anguloHome) < 2.0f &&
         fabsf(anguloServo[CANAL_NUDILLO_PULGAR] - SERVOS[CANAL_NUDILLO_PULGAR].anguloHome) < 2.0f;
}

// Lleva todos los servos a HOME de a uno (no se sabe donde estan: cada uno va a su velocidad
// maxima). La apertura del pulgar va ULTIMA: si el pulgar estaba flexionado, primero se extiende.
void escribirTodosEnHomeDeAUno() {
  for (int k = 0; k <= CANT_CANALES; k++) {
    int i = k < CANT_CANALES ? k : CANAL_APERTURA_PULGAR;
    if (k < CANT_CANALES && i == CANAL_APERTURA_PULGAR) continue;
    anguloServo[i] = SERVOS[i].anguloHome;
    if (SERVOS[i].canal == SERVO_DESACTIVADO) continue;
    escribirServo(i, anguloServo[i]);
    delay(150);
  }
}

void irAHome(bool manual) {
  if (!enHome) consola.println(manual ? ">>> HOME: la mano va a HOME y se queda ahi (h para seguir al guante)"
                                     : ">>> HOME: la mano vuelve a HOME");
  enHome = true;
  homeManual = manual;
  tEnHome = 0;
}

// Se llama seguido desde loop(): mueve los servos hacia HOME a VELOCIDAD_HOME
// y, cuando corresponde, devuelve el control al guante
void actualizarHome() {
  static uint32_t tAnterior = millis();
  uint32_t ahora = millis();
  float paso = VELOCIDAD_HOME * (ahora - tAnterior) / 1000.0f;
  tAnterior = ahora;
  if (!enHome || paradaEmergencia) return;   // parada: quietos aunque no hayan llegado a HOME
  if (modoCamara) return;                    // en modo camara los servos los mueve actualizarCamara()

  bool todosEnHome = true;
  for (int i = 0; i < CANT_CANALES; i++) {
    float dif = SERVOS[i].anguloHome - anguloServo[i];
    if (fabsf(dif) < 0.5f) continue;
    todosEnHome = false;
    // Pulgar: la apertura vuelve recien cuando Flex 1 y el nudillo ya estan extendidos
    // (si vuelve con el pulgar flexionado, choca con la palma)
    if (i == CANAL_APERTURA_PULGAR && dif < 0 && !pulgarExtendido()) continue;
    anguloServo[i] += constrain(dif, -paso, paso);
    escribirServo(i, anguloServo[i]);
  }
  if (!todosEnHome) { tEnHome = 0; return; }
  if (tEnHome == 0) {
    tEnHome = ahora;
    consola.println(">>> HOME: mano en posicion de HOME");
  }

  // Sigue al guante solo si hay senal, ya se calibro el inicio y paso la espera
  // (con falla de tension se queda en HOME hasta rearmar con h; con la bateria
  // del guante baja, hasta que el guante avise que se cargo)
  bool guanteListo = hayDatos && !calibrandoInicio && !esperandoCero && !sinSenalAvisado && !bateriaGuanteBaja
                     && !modoCamara;
  if (!homeManual && !homeBoton && !fallaTension && guanteListo && ahora - tEnHome >= ESPERA_HOME_MS) {
    enHome = false;
    consola.println(">>> Siguiendo al guante");
  }
}

// =====================================================
// PROTECCION POR BAJA TENSION
// =====================================================
// Promedia varias muestras del ADC: una sola tiene unos ±0.5 V de ruido (WiFi + ripple de la fuente)
float leerTension() {
  uint32_t suma = 0;
  for (int k = 0; k < MUESTRAS_TENSION; k++) suma += analogReadMilliVolts(PIN_TENSION);
  return suma / (float)MUESTRAS_TENSION / 1000.0f * DIVISOR_TENSION * factorTension;
}

void apagarServos() {
  servosApagados = true;
  for (int canal = 0; canal < CANT_SALIDAS_PCA; canal++) pca.setPWM(canal, 0, 4096);   // sin pulso: servos sueltos
}

// Vuelve a encender los servos llevandolos a HOME de a uno (no se sabe donde
// quedaron mientras estuvieron sueltos)
void encenderServosEnHome() {
  servosApagados = false;
  sueltosCamara = false;
  escribirTodosEnHomeDeAUno();
  tUltimoRx = millis();   // la pausa no cuenta como SIN SENAL
}

// Comando h con falla de tension: solo rearma si la tension se recupero
bool rearmarTension() {
  if (tension < TENSION_RECUPERADA) {
    consola.printf(">>> TENSION: %.2f V, todavia baja (hace falta mas de %.1f V). No se rearma.\n",
                  tension, TENSION_RECUPERADA);
    return false;
  }
  if (servosApagados) encenderServosEnHome();
  fallaTension = false;
  consola.printf(">>> TENSION: rearmado con %.2f V\n", tension);
  return true;
}

// Se llama seguido desde loop(): mide V+ (filtrada) y actua por niveles
void revisarTension() {
  static uint32_t tMedicion = 0, tBajoCritica = 0, tBajoCorte = 0, tRecuperada = 0, tAviso = 0;
  static bool avisoRecuperada = false;
  uint32_t ahora = millis();
  if (ahora - tMedicion < 5) return;
  tMedicion = ahora;

  float v = leerTension();
  tension = tension == 0 ? v : tension + FILTRO_TENSION * (v - tension);
  if (!divisorConectado) {
    // Arranco sin tension (el ESP32 va por USB y la fuente estaba apagada): la proteccion se
    // activa sola cuando aparece la fuente, ya estable
    if (tension >= TENSION_RECUPERADA) {
      divisorConectado = true;
      tBajoCritica = tBajoCorte = 0;
      consola.printf(">>> TENSION: fuente detectada (%.2f V): %s\n", tension,
                    PROTECCION_TENSION ? "PROTECCION ACTIVA" : "solo se mide (PROTECCION_TENSION = false)");
    } else if (ahora - tAviso > 10000) {
      tAviso = ahora;
      consola.printf(">>> TENSION: %.2f V en GPIO%d (fuente apagada o divisor desconectado): PROTECCION DESACTIVADA"
                    " hasta detectar mas de %.1f V\n", tension, PIN_TENSION, TENSION_RECUPERADA);
    }
    return;
  }

  // Corte: servos sueltos (con tan poca tension pueden saltar a cualquier lado)
  if (PROTECCION_TENSION && tension < TENSION_CORTE) {
    if (!tBajoCorte) tBajoCorte = ahora;
    if (!servosApagados && ahora - tBajoCorte >= TIEMPO_CRITICO_MS) {
      apagarServos();
      fallaTension = true;
      irAHome(false);
      consola.printf(">>> TENSION DE CORTE: %.2f V (< %.1f V). SERVOS APAGADOS (sueltos, sin fuerza).\n",
                    tension, TENSION_CORTE);
      consola.println(">>> Revisar la fuente. Con la tension recuperada, escribir h o apretar HOME en el guante para rearmar.");
    }
  } else {
    tBajoCorte = 0;
  }

  // Critica: deja de seguir al guante y va a HOME (mano abierta: suelta el objeto)
  if (PROTECCION_TENSION && tension < TENSION_CRITICA) {
    if (!tBajoCritica) tBajoCritica = ahora;
    if (!fallaTension && ahora - tBajoCritica >= TIEMPO_CRITICO_MS) {
      fallaTension = true;
      irAHome(false);
      consola.printf(">>> TENSION CRITICA: %.2f V (< %.1f V). La mano deja de seguir al guante y va a HOME.\n",
                    tension, TENSION_CRITICA);
      consola.println(">>> Revisar la fuente. Con la tension recuperada, escribir h o apretar HOME en el guante para rearmar.");
    }
  } else {
    tBajoCritica = 0;
  }

  // Aviso (con histeresis para no repetirlo)
  if (!avisoTension && tension < TENSION_AVISO) {
    avisoTension = true;
    consola.printf(">>> TENSION BAJA: %.2f V (los servos pierden fuerza por debajo de 4.8 V)\n", tension);
  } else if (avisoTension && tension > TENSION_AVISO + 0.1f) {
    avisoTension = false;
  }

  // En falla: avisa una vez cuando ya se puede rearmar
  if (fallaTension && tension >= TENSION_RECUPERADA) {
    if (!tRecuperada) tRecuperada = ahora;
    if (!avisoRecuperada && ahora - tRecuperada >= TIEMPO_RECUPERADA_MS) {
      avisoRecuperada = true;
      consola.printf(">>> TENSION recuperada (%.2f V): escribir h o apretar HOME en el guante para rearmar\n", tension);
    }
  } else {
    tRecuperada = 0;
    avisoRecuperada = false;
  }
}

// =====================================================
// MODO CAMARA (lo que hacia "9. Mano - ESP32 Control_camara", ahora dentro del receptor)
// =====================================================
// Se elige con el boton CAMARA de la pagina del guante (llega en cada paquete: p.modoCamara).
// La PC ("10. PC - Control_2_camaras", Python + MediaPipe) manda por el USB de este ESP32
// (115200) una linea por cuadro con los 15 angulos de COMANDO:
//     C a0 a1 a2 ... a14\n        (grados, en el orden de las salidas del PCA9685)
// Aca solo se recorta cada valor a los limites de la articulacion y cada servo va hacia el
// suyo con una rampa (velocidad maxima, comando vc). Si dejan de llegar cuadros por mas de
// TIMEOUT_CAMARA_MS (se perdio la mano, se cerro el programa, se desenchufo el USB) la mano
// vuelve despacio a HOME y espera ahi.
// Muneca: la PC ya manda el angulo de cada servo (mcb y mcf, la mezcla se hace en Python); se
// recortan a LIMITE_MUNECA_MIN/MAX y los dos se mueven sincronizados (llegan juntos, asi el
// diferencial no mezcla un movimiento con el otro).
// Los angulos quedan en anguloServo[] (y anguloMunecaA/B), los mismos que usa el guante: al
// cambiar de modo la mano arranca desde donde esta, sin saltos.
// En modo camara: PARADA del guante -> quieta donde esta; HOME del guante o h -> HOME y no sigue
// a la camara hasta liberarlo; tension critica -> HOME, de corte -> servos sueltos (se rearma
// con h, HOME del guante o 0 de la PC). La bateria baja del guante no bloquea la camara.
#define CAM_VELOCIDAD_INICIAL 200.0f   // grados/s siguiendo a la camara (comando vc)
#define CAM_VELOCIDAD_MIN     20.0f
#define CAM_VELOCIDAD_MAX     600.0f
#define TIMEOUT_CAMARA_MS     2000     // sin cuadros por mas de esto: HOME
#define PERIODO_ESTADO_PC_MS  1000     // linea "#E ..." para el programa de la PC
#define MUNECA_POR_CAMARA     true     // false: la muneca queda fija en el centro (90)

// Limites de cada articulacion en modo camara: LOS MISMOS que en modo guante. prepararCamara()
// los saca de SERVOS[] (de anguloPlano a anguloDoblado, y anguloOtroLado si tiene), asi que al
// cambiar un rango en SERVOS[] cambia en los dos modos. Muneca: LIMITE_MUNECA_MIN/MAX en cada
// servo, igual que con el guante. El HOME tambien es el mismo (anguloHome de SERVOS[]).
// EXCEPCION, laterales (F4) de indice y menique: en modo camara pueden ir a los limites mecanicos
// de la planilla "Angulos de servos por dedos.xlsx" (LIMITES_F4_CAMARA, abajo), no solo a la
// mitad que usa el guante. 2026-12-13, probado con la camara: la abduccion del INDICE de la mano
// robotica es hacia 150 (con 90 -> 0 hacia aduccion); la del MENIQUE, hacia 150. La PC manda
// if4 90 -> 150 y mnf4 90 -> 150 (config.py). El modo guante (SERVOS[]) no se toco: if4 90 -> 0.
typedef struct {
  const char *codigo;
  uint8_t canal;          // salida del PCA9685 (= posicion del angulo en la linea "C ...")
} MotorCamara;
const MotorCamara MOTORES_CAMARA[] = {
  {"if3",   0}, {"if1",   1}, {"if4",   2}, {"pf3",   3}, {"pf1",   4},
  {"pf4",   5}, {"mf3",   6}, {"mf1",   7}, {"af3",   8}, {"af1",   9},
  {"mnf3", 10}, {"mnf1", 11}, {"mnf4", 12},
  {"mcb",  13}, {"mcf",  14},   // muneca (diferencial)
};
#define CANT_MOTORES_CAMARA 15
static_assert(sizeof(MOTORES_CAMARA) / sizeof(MOTORES_CAMARA[0]) == CANT_MOTORES_CAMARA,
              "la linea de la camara trae 15 angulos");
#define CAM_PF3 3
#define CAM_PF1 4
#define CAM_PF4 5
#define CAM_MCB 13
#define CAM_MCF 14

// Limites mecanicos de la planilla para los laterales (F4) en modo camara: {salida PCA, min, max}
const struct { uint8_t canal; float minimo, maximo; } LIMITES_F4_CAMARA[] = {
  { 2,  0, 150},   // if4: indice F4 (HOME 90)
  {12, 50, 150},   // mnf4: menique F4 (HOME 90)
};

int8_t servoDeCamara[CANT_MOTORES_CAMARA];   // indice en SERVOS[] de cada motor (-1: muneca)
float camMinimo[CANT_MOTORES_CAMARA], camMaximo[CANT_MOTORES_CAMARA];   // de SERVOS[] (prepararCamara)
float camObjetivo[CANT_MOTORES_CAMARA];
float camVelocidad = CAM_VELOCIDAD_INICIAL;
bool camHomeApertura = false;   // HOME: la apertura del pulgar vuelve cuando el pulgar ya esta extendido
uint32_t camTUltimoCuadro = 0, camCuadrosSeg = 0, camErrores = 0, camCuadrosEnGuante = 0;

// Busca el canal de SERVOS[] que mueve cada salida del PCA y toma su rango del modo guante
// (se llama en setup)
void prepararCamara() {
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) {
    servoDeCamara[k] = -1;
    camMinimo[k] = LIMITE_MUNECA_MIN;
    camMaximo[k] = LIMITE_MUNECA_MAX;
    if (k == CAM_MCB || k == CAM_MCF) continue;
    for (int i = 0; i < CANT_CANALES; i++)
      if (SERVOS[i].canal == MOTORES_CAMARA[k].canal) servoDeCamara[k] = i;
    int i = servoDeCamara[k];
    if (i < 0) {
      consola.printf(">>> MODO CAMARA: la salida %d del PCA (%s) no tiene servo en SERVOS[]: no se mueve\n",
                    MOTORES_CAMARA[k].canal, MOTORES_CAMARA[k].codigo);
      continue;
    }
    camMinimo[k] = min(SERVOS[i].anguloPlano, SERVOS[i].anguloDoblado);
    camMaximo[k] = max(SERVOS[i].anguloPlano, SERVOS[i].anguloDoblado);
    if (SERVOS[i].anguloOtroLado != SIN_OTRO_LADO) {
      camMinimo[k] = min(camMinimo[k], (float)SERVOS[i].anguloOtroLado);
      camMaximo[k] = max(camMaximo[k], (float)SERVOS[i].anguloOtroLado);
    }
    for (const auto &f4 : LIMITES_F4_CAMARA)
      if (f4.canal == MOTORES_CAMARA[k].canal) {
        camMinimo[k] = f4.minimo;
        camMaximo[k] = f4.maximo;
      }
  }
}

float camActual(int k) {
  if (k == CAM_MCB) return anguloMunecaA;
  if (k == CAM_MCF) return anguloMunecaB;
  return servoDeCamara[k] >= 0 ? anguloServo[servoDeCamara[k]] : 0;
}

float camHome(int k) {
  if (k == CAM_MCB || k == CAM_MCF) return CENTRO_MUNECA;   // HOME de la muneca: los dos en 90
  return servoDeCamara[k] >= 0 ? SERVOS[servoDeCamara[k]].anguloHome : camMinimo[k];
}

// Mueve los servos a los angulos v[] (solo los que cambiaron: menos trafico por I2C)
void camEscribir(const float v[]) {
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) {
    int i = servoDeCamara[k];
    if (i < 0 || v[k] == anguloServo[i]) continue;
    anguloServo[i] = v[k];
    escribirServo(i, v[k]);
  }
  if (v[CAM_MCB] == anguloMunecaA && v[CAM_MCF] == anguloMunecaB) return;
  // Muneca: de los angulos de los dos servos se vuelve a adelante/lateral (la cuenta al reves de
  // calcularServosMuneca) y escribirMuneca() manda los dos servos tal cual
  float x = (v[CAM_MCB] - v[CAM_MCF]) / 2, y = (v[CAM_MCB] + v[CAM_MCF]) / 2 - CENTRO_MUNECA;
  if (INVERTIR_ADELANTE) x = -x;
  if (INVERTIR_LATERAL) y = -y;
  anguloServo[FLEX_MUNECA_ADELANTE] = CENTRO_MUNECA + x;
  anguloServo[FLEX_MUNECA_LATERAL] = CENTRO_MUNECA + y;
  escribirServo(FLEX_MUNECA_ADELANTE, anguloServo[FLEX_MUNECA_ADELANTE]);
}

void camIrAHome() {
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) camObjetivo[k] = camHome(k);
  // Pulgar: primero se extiende; la apertura vuelve cuando nudillo y flexion llegaron
  camObjetivo[CAM_PF4] = camActual(CAM_PF4);
  camHomeApertura = true;
  camEstado = CAM_HOME;
}

bool camPulgarExtendido() {
  return camActual(CAM_PF3) < camHome(CAM_PF3) + 2.0f && camActual(CAM_PF1) < camHome(CAM_PF1) + 2.0f;
}

// En HOME por el boton HOME del guante, por h o por la tension: no sigue a la camara
bool camBloqueada() { return fallaTension || servosApagados || homeBoton || homeManual; }

// "C a0 a1 ... a14": devuelve false si no tiene los 15 numeros
bool procesarCuadroCamara(const char *s) {
  float v[CANT_MOTORES_CAMARA];
  const char *p = s + 1;
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) {
    char *fin;
    v[k] = strtof(p, &fin);
    if (fin == p || isnan(v[k])) return false;
    p = fin;
  }
  while (*p == ' ') p++;
  if (*p != '\0') return false;

  if (!modoCamara) { camCuadrosEnGuante++; return true; }   // modo guante: se ignora (avisa actualizarCamara)
  camCuadrosSeg++;
  camTUltimoCuadro = millis();
  if (sueltosCamara || camBloqueada()) return true;   // quieta en HOME (o suelta) hasta liberarla
  if (camEstado == CAM_HOME) consola.println(">>> MODO CAMARA: siguiendo a la camara");
  camEstado = CAM_ACTIVO;
  camHomeApertura = false;
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) {
    if (!MUNECA_POR_CAMARA && (k == CAM_MCB || k == CAM_MCF)) continue;
    camObjetivo[k] = constrain(v[k], camMinimo[k], camMaximo[k]);
  }
  return true;
}

// 0 de la PC (tecla H): HOME. Si los servos estaban sueltos (X de la PC o tension de corte) los
// vuelve a prender (de a uno, en HOME: no se sabe donde quedaron)
void comandoHomeCamara() {
  if (!modoCamara) return;   // la PC tambien lo manda al cerrarse: en modo guante no hace nada
  if (paradaEmergencia) {
    consola.println(">>> PARADA DE EMERGENCIA activa: la mano no se mueve (soltar el boton del guante)");
    return;
  }
  if (sueltosCamara) {
    sueltosCamara = false;
    if (!servosApagados) escribirTodosEnHomeDeAUno();
  }
  if (fallaTension && !rearmarTension()) return;
  camIrAHome();
  consola.println(">>> MODO CAMARA: HOME (vuelve a seguir a la camara con el proximo cuadro)");
}

// X de la PC: servos sueltos (sin pulso) hasta el proximo 0
void comandoSueltosCamara() {
  if (!modoCamara) {
    consola.println(">>> X (servos sueltos) es para el modo camara. Para quitar la compensacion de muneca: x minuscula");
    return;
  }
  sueltosCamara = true;
  camEstado = CAM_HOME;
  for (int canal = 0; canal < CANT_SALIDAS_PCA; canal++) pca.setPWM(canal, 0, 4096);
  consola.println(">>> MODO CAMARA: servos sueltos (sin fuerza). 0 (tecla H en la PC) para volver");
}

// h en modo camara: HOME y quieta ahi; h otra vez: sigue a la camara. Tambien rearma la tension
// y vuelve a prender los servos sueltos (igual que el 0 de la PC)
void comandoHCamara() {
  if (paradaEmergencia) {
    consola.println(">>> PARADA DE EMERGENCIA activa: la mano no se mueve (soltar el boton del guante)");
    return;
  }
  if (fallaTension || sueltosCamara) {
    bool falla = fallaTension;
    comandoHomeCamara();
    if (falla && !fallaTension) homeManual = false;
    return;
  }
  homeManual = !homeManual;
  if (homeManual) {
    camIrAHome();
    consola.println(">>> HOME: la mano va a HOME y se queda ahi (h otra vez: sigue a la camara)");
  } else {
    consola.println(homeBoton ? ">>> HOME: sigue en HOME por el boton del guante (apretarlo para seguir a la camara)"
                              : ">>> HOME: vuelve a seguir a la camara");
  }
}

// Se llama seguido desde loop(): en modo camara mueve los servos hacia lo que pide la PC
void actualizarCamara() {
  static uint32_t tAnterior = 0, tEstadoPC = 0, tAvisoGuante = 0;
  uint32_t ahora = millis();

  if (!modoCamara) {
    tAnterior = ahora;
    // Llegan cuadros pero la mano esta en modo guante: avisar (cada 5 s)
    if (camCuadrosEnGuante && ahora - tAvisoGuante > 5000) {
      tAvisoGuante = ahora;
      consola.printf(">>> Llegan cuadros de la camara (PC) pero la mano esta en MODO GUANTE: se ignoran"
                    " (elegir CAMARA en la pagina del guante)\n");
      camCuadrosEnGuante = 0;
    }
    return;
  }

  if (camEstado == CAM_ACTIVO && camBloqueada()) camIrAHome();
  if (camEstado == CAM_ACTIVO && ahora - camTUltimoCuadro > TIMEOUT_CAMARA_MS) {
    consola.printf(">>> MODO CAMARA: sin cuadros de la PC por mas de %d ms: HOME (esperando a la PC)\n",
                  TIMEOUT_CAMARA_MS);
    camIrAHome();
  }

  // Estado para el programa de la PC (lo muestra en pantalla). Va solo por el USB (no a la pagina)
  if (ahora - tEstadoPC >= PERIODO_ESTADO_PC_MS) {
    float seg = (ahora - tEstadoPC) / 1000.0f;
    tEstadoPC = ahora;
    const char *est = servosApagados ? "CORTE" : sueltosCamara ? "SUELTOS" : paradaEmergencia ? "PARADA"
                    : camEstado == CAM_ACTIVO ? "ACTIVO" : "HOME";
    Serial.printf("#E cps=%.0f v=%.2f est=%s err=%lu\n", camCuadrosSeg / seg, divisorConectado ? tension : 0.0f,
                  est, (unsigned long)camErrores);
    camCuadrosSeg = 0;
  }

  if (ahora - tAnterior < PERIODO_SERVOS_MS) return;
  float dt = min(ahora - tAnterior, (uint32_t)50) / 1000.0f;
  tAnterior = ahora;
  if (servosApagados || sueltosCamara || paradaEmergencia) return;   // parada: quietos donde estan

  float paso = (camEstado == CAM_HOME ? VELOCIDAD_HOME : camVelocidad) * dt;
  float v[CANT_MOTORES_CAMARA];
  for (int k = 0; k < CANT_MOTORES_CAMARA; k++) {
    v[k] = camActual(k);
    if (k != CAM_MCB && k != CAM_MCF) v[k] += constrain(camObjetivo[k] - v[k], -paso, paso);
  }
  // Muneca: el servo que mas tiene que recorrer va a "paso" y el otro en proporcion
  float dB = camObjetivo[CAM_MCB] - v[CAM_MCB], dF = camObjetivo[CAM_MCF] - v[CAM_MCF];
  float mayor = fmaxf(fabsf(dB), fabsf(dF));
  float f = mayor <= paso ? 1.0f : paso / mayor;
  v[CAM_MCB] += dB * f;
  v[CAM_MCF] += dF * f;
  if (camHomeApertura && camPulgarExtendido()) {
    camObjetivo[CAM_PF4] = camHome(CAM_PF4);
    camHomeApertura = false;
  }
  camEscribir(v);
}

// Cada paquete del guante solo fija hacia donde tiene que ir el servo
void fijarObjetivo(int i, float angulo) {
  objetivoServo[i] = angulo;
  hayObjetivo = true;
}

// Se llama seguido desde loop(): acerca cada servo a su objetivo de forma
// continua (PERIODO_SERVOS_MS), con suavizado y velocidad maxima
void actualizarServos() {
  static uint32_t tAnterior = 0;
  static bool moviendo[CANT_CANALES];
  uint32_t ahora = millis();
  if (ahora - tAnterior < PERIODO_SERVOS_MS) return;
  float dt = min(ahora - tAnterior, (uint32_t)50) / 1000.0f;
  tAnterior = ahora;
  // En HOME manda actualizarHome(); con la parada de emergencia los servos se
  // quedan donde estan (el PCA9685 sigue mandando el ultimo pulso: hacen fuerza)
  if (enHome || !hayObjetivo || paradaEmergencia || modoCamara) {
    for (int i = 0; i < CANT_CANALES; i++) moviendo[i] = false;
    return;
  }

  float pasoMax = VELOCIDAD_MAXIMA * dt;
  for (int i = 0; i < CANT_CANALES; i++) {
    float dif = objetivoServo[i] - anguloServo[i];
    if (!moviendo[i] && fabsf(dif) < ZONA_ARRANQUE) continue;
    moviendo[i] = fabsf(dif) >= ZONA_PARADA;
    if (!moviendo[i]) continue;
    anguloServo[i] += constrain(dif * SUAVIZADO_SERVOS, -pasoMax, pasoMax);
    escribirServo(i, anguloServo[i]);
  }
}

// Bidireccional: cerca del centro el servo queda quieto en el centro
// (el ruido de la muneca derecha no lo hace cabecear de un lado al otro)
float aplicarZonaCentro(float t, float zona = ZONA_CENTRO) {
  return t <= zona ? 0.0f : (t - zona) / (1.0f - zona);
}

// Resistencia -> angulo, segun la calibracion (funciona en cualquier sentido)
float calcularAngulo(int i, float r) {
  const ServoDedo &s = SERVOS[i];
  if (rPlano[i] == rDoblado[i]) return s.anguloPlano;
  float t = (r - (float)rPlano[i]) / ((float)rDoblado[i] - (float)rPlano[i]);

  if (esBidireccional(i)) {
    if (t < 0) {
      // Doblado hacia el otro lado (la resistencia va al reves que en el doblado)
      if (rOtroLado[i] == rPlano[i]) return s.anguloPlano;
      t = (r - (float)rPlano[i]) / ((float)rOtroLado[i] - (float)rPlano[i]);
      t = aplicarZonaCentro(constrain(t, 0.0f, 1.0f), ZONA_CENTRO_OTRO_LADO);
      return s.anguloPlano + t * (s.anguloOtroLado - s.anguloPlano);
    }
    t = aplicarZonaCentro(constrain(t, 0.0f, 1.0f));
  }

  if (esAbduccion(i)) t = aplicarZonaCentro(t, ZONA_ABDUCCION);   // corrimientos chicos del pote: quieto
  if (!esBidireccional(i)) t *= ganancia[i];   // sensibilidad (comando g)
  t = constrain(t, 0.0f, 1.0f);
  return s.anguloPlano + t * (s.anguloDoblado - s.anguloPlano);
}

// =====================================================
// COMPENSACION DE LA MUNECA (ver la explicacion arriba)
// =====================================================
// Proporcion en que cambian los flex 7 y 8 al ir hacia adelante (como vector
// de largo 1). Si adelante casi no los mueve: "los dos iguales".
void proporcionAdelante(const CalMuneca &c, float &p7, float &p8) {
  p7 = c.cambio[POSTURA_ADELANTE][M7];
  p8 = c.cambio[POSTURA_ADELANTE][M8];
  float largo = hypotf(p7, p8);
  if (largo < RANGO_MINIMO_COSTADO) { p7 = p8 = 1.0f; largo = sqrtf(2.0f); }
  p7 /= largo;
  p8 /= largo;
}

// Cuanto se aparta un cambio (x7, x8) de los flex laterales de la proporcion
// de adelante (en ohm). 0 = adelante puro o centro; el signo dice el costado.
float desvioCostado(const CalMuneca &c, float x7, float x8) {
  float p7, p8;
  proporcionAdelante(c, p7, p8);
  return p7 * x8 - p8 * x7;
}

// Un costado se usa si en la calibracion los flex 7 y 8 cambiaron bastante y
// distinto que hacia adelante (desvio / cambio = 0 igual que adelante, 1 opuesto)
bool costadoValido(const CalMuneca &c, int postura) {
  float l7 = c.cambio[postura][M7], l8 = c.cambio[postura][M8];
  float largo = hypotf(l7, l8);
  return largo >= RANGO_MINIMO_COSTADO && fabsf(desvioCostado(c, l7, l8)) >= SEPARACION_MINIMA * largo;
}

// Postura de la muneca a partir del cambio de R6, R7 y R8 respecto del centro:
//   f = hacia adelante (0 = derecha, 1 = como en la calibracion)
//   s = costado (+ menique, - pulgar; 1 = como en la calibracion)
// MODO COMUN (2026-12-07): despues de doblar la muneca los tres flex se corren JUNTOS (~-200 ohm,
// el guante se acomoda) y despues vuelven de a poco. Ese corrimiento se parecia a un costado
// (los costados cambian solo ~100-200 ohm) y la mano quedaba trabada hacia un lado; tambien
// adelante al maximo se veia como menique. Con 3 flex se resuelven 3 incognitas:
//   x = f * cambio adelante + s * cambio del costado + c * (centro / |centro| * MODO_COMUN_ESCALA)
// para cada costado, y se queda el que da s positivo. y0 = cuenta anterior, y1 = esta (se guarda).
#define MODO_COMUN_ESCALA 300.0f
bool munecaModoComun = true;

// =====================================================
// EJE EXCLUSIVO DE LA MUNECA (2026-12-19, flex 6, 7 y 8 nuevos)
// =====================================================
// Medido con el guante puesto (registro guiado, unidades del receptor 10k^2/R, cambio respecto
// del centro): reposo R6 ~12900, R7 ~11700, R8 ~11650 ohm reales.
//   adelante: R6 +640  R7 +425  R8 +430   -> el 6 sube mucho y los laterales suben JUNTOS
//   menique : R6  +30  R7 +460  R8 -275   -> R7 sube y R8 baja
//   pulgar  : R6 +105  R7  -70  R8 +370   -> R8 sube
// O sea: el flex 6 casi no se entera de los costados, pero ir hacia adelante mueve los laterales
// tanto como un costado (la mano iba adelante y de costado a la vez). Ademas, despues de cada
// movimiento los 3 flex NO vuelven al mismo valor (quedan 100-350 mas abajo y suben despacio,
// minutos): con la muneca derecha eso parecia un costado.
// Por eso la muneca hace UN movimiento a la vez:
//   - adelante (f) sale SOLO del flex 6. Mientras f esta por encima de EXCL_F_ACTIVO la muneca
//     esta "ADELANTE" y el costado queda en el centro, se muevan como se muevan el 7 y el 8.
//   - costado (s) sale del 7 y el 8 (lo que se aparta de como suben juntos hacia adelante,
//     desvioCostado). Entra a "COSTADO" si |s| pasa EXCL_S_ENTRADA durante EXCL_CONFIRMAR_MS con
//     f chico; ahi el servo de adelante queda derecho. Si estando de costado f pasa
//     EXCL_F_CORTA_COSTADO (el costado le cambia al flex 6 solo ~0.15), pasa a adelante.
//   - al volver de cualquiera de los dos (f o s cerca de cero) queda "LIBRE" (adelante permitido,
//     costado en el centro) y, cuando los 3 flex quedan quietos EXCL_ASENTAR_MS, el centro se
//     re-toma con esos valores (no se guarda): el corrimiento que deja cada movimiento no queda
//     como costado. Mientras se asientan no se puede entrar al costado.
// Simulado con el registro (scratchpad simular.py): adelante nunca movio el costado, los costados
// nunca movieron adelante, y cerrar el puno / abrir el pulgar no movieron nada.
// j0 vuelve a la cuenta anterior (y0 / y1), j1 la prende (se guarda en "munExcl").
#define EXCL_F_ACTIVO         0.25f   // f mayor: muneca ADELANTE (costado bloqueado)
#define EXCL_F_REPOSO         0.12f   // f menor: termino el adelante
#define EXCL_F_MAX_COSTADO    0.20f   // para entrar al costado f tiene que ser menor que esto
#define EXCL_F_CORTA_COSTADO  0.45f   // estando de costado, f mayor pasa a ADELANTE
#define EXCL_S_ENTRADA        0.35f   // |s| mayor (durante EXCL_CONFIRMAR_MS): COSTADO
#define EXCL_S_SALIDA         0.15f   // |s| menor: termino el costado...
#define EXCL_FRACCION_SALIDA  0.45f   // ...o menor que esta fraccion de lo maximo que llego (el flex
                                      //    no vuelve del todo: despues del pulgar quedaba ~0.5)
#define EXCL_CONFIRMAR_MS     150     // el costado tiene que durar esto (el arranque de un adelante
                                      //    puede mover primero los laterales)
#define EXCL_ASENTAR_MS       800     // quietos este tiempo despues de un movimiento -> nuevo centro
#define EXCL_ASENTAR_MAX_MS   4000    // si no se quedan quietos en este tiempo, no se re-toma
#define EXCL_QUIETO           60.0f   // variacion maxima de cada flex para considerarlo quieto
#define EXCL_S_MAX_RECENTRO   0.80f   // con |s| mayor quieto es un costado de verdad: no se re-toma
#define RECENTRADO_TAU_EXCL_MS 5000.0f // recentrado lento en LIBRE (mas rapido que sin eje exclusivo)
// Calibracion en la mano del 2026-12-19: adelante R6 +419 R7 +556 R8 +360, menique R6 +108
// R7 +348 R8 -199, pulgar R6 +32 R7 -148 R8 +207. Al menique el flex 6 sube 0.26 de lo que
// sube adelante (pasaba EXCL_F_ACTIVO): adelante tiene que DOMINAR al costado.
#define EXCL_F_DOMINA         0.5f    // adelante solo si f > esto x |s|; costado si f < esto x |s|
// PROTECCION CONTRA LECTURAS IMPOSIBLES (2026-12-19): con el flex 6 flojo llego R6 ~73 kohm un
// rato, el asentado lo tomo como centro y la muneca quedo trabada ADELANTE (en ADELANTE no se
// recentra nunca). Ahora el centro solo se mueve hasta EXCL_CENTRO_FRACCION del recorrido de cada
// flex respecto del centro CALIBRADO, y una lectura mas lejos que EXCL_LECTURA_RARA recorridos se
// ignora (la muneca se queda donde estaba y se avisa).
#define EXCL_CENTRO_FRACCION  1.0f    // el centro re-tomado puede alejarse hasta 1 recorrido
#define EXCL_CENTRO_MIN       150.0f  // (recorrido minimo considerado, en unidades 10k^2/R)
#define EXCL_LECTURA_RARA     4.0f    // mas lejos que 4 recorridos: cable suelto / flex roto
// DERIVA DEL FLEX 6 (prueba en vivo 2026-12-19): al volver de adelante el 6 cae ~150 por debajo
// del reposo y vuelve a subir solo (~+100 en 10 s). El asentado tomaba ese pozo como centro, la
// subida parecia adelante (A6 iba 90 -> 96 quieta), un menique la paso a ADELANTE y no salia mas
// (para salir el 6 tenia que bajar hasta el pozo). Bajar del centro da f negativo (inofensivo):
//   - el asentado NUNCA baja el centro del flex 6 (solo lo sube)
//   - el recentrado lento lo baja con EXCL_TAU_BAJAR_6_MS (no sigue al pozo, si a la deriva real)
//   - de ADELANTE tambien se sale si el 6 esta en reposo respecto del centro CALIBRADO
#define EXCL_TAU_BAJAR_6_MS   60000.0f

extern int acopleToma;   // (ACOPLE PULGAR -> MUNECA, mas abajo)
bool munecaExclusiva = true;
float centroCal[3];             // centro de la ultima calibracion / HOME guardado (sin asentados)
uint32_t lecturasRaras = 0;

// Recorrido de un flex de la muneca: el mayor cambio de las posturas calibradas
float recorridoMuneca(int k) {
  float m = EXCL_CENTRO_MIN;
  for (int p = POSTURA_ADELANTE; p < CANT_POSTURAS; p++) m = max(m, fabsf(muneca.cambio[p][k]));
  return m;
}

// Lectura imposible de algun flex de la muneca (lejisimos del centro calibrado)
int flexMunecaRaro(const float r[3]) {
  for (int k = 0; k < 3; k++)
    if (fabsf(r[k] - centroCal[k]) > EXCL_LECTURA_RARA * recorridoMuneca(k)) return k + 6;   // 6, 7 u 8
  return 0;
}

// El centro (asentado o recentrado) no se aleja del calibrado mas de EXCL_CENTRO_FRACCION
void limitarCentroMuneca() {
  for (int k = 0; k < 3; k++) {
    float lim = EXCL_CENTRO_FRACCION * recorridoMuneca(k);
    muneca.centro[k] = constrain(muneca.centro[k], centroCal[k] - lim, centroCal[k] + lim);
  }
}
enum { EJE_LIBRE, EJE_ADELANTE, EJE_COSTADO } ejeMuneca = EJE_LIBRE;
bool ejeConfirmando = false, ejeAsentando = false;
uint32_t tEjeConfirmar = 0, tAsentarInicio = 0, tAsentarVentana = 0;
float picoCostado = 0;
float asentarMin[3], asentarMax[3];
uint32_t centrosRetomados = 0;

const char *textoEje() {
  return ejeMuneca == EJE_ADELANTE ? "ADELANTE" : ejeMuneca == EJE_COSTADO ? "COSTADO" : ejeAsentando ? "asentando" : "libre";
}

void reiniciarEjeMuneca() {
  ejeMuneca = EJE_LIBRE;
  ejeConfirmando = ejeAsentando = false;
}

void empezarAsentar(const float r[3]) {
  ejeAsentando = true;
  tAsentarInicio = tAsentarVentana = millis();
  for (int k = 0; k < 3; k++) asentarMin[k] = asentarMax[k] = r[k];
}

// Se llama con cada paquete (desde calcularMuneca). r = R6/R7/R8 (ya sin el acople del pulgar),
// f y s = postura sin filtrar
void actualizarEjeMuneca(const float r[3], float f, float s) {
  uint32_t ahora = millis();
  float as = fabsf(s);
  switch (ejeMuneca) {
    case EJE_LIBRE:
      if (f > EXCL_F_ACTIVO && f > EXCL_F_DOMINA * as) {
        ejeMuneca = EJE_ADELANTE;
        ejeConfirmando = ejeAsentando = false;
      } else if (as > EXCL_S_ENTRADA && f < max(EXCL_F_MAX_COSTADO, EXCL_F_DOMINA * as) && !ejeAsentando) {
        if (!ejeConfirmando) { ejeConfirmando = true; tEjeConfirmar = ahora; }
        if (ahora - tEjeConfirmar >= EXCL_CONFIRMAR_MS) {
          ejeMuneca = EJE_COSTADO;
          ejeConfirmando = false;
          picoCostado = as;
        }
      } else {
        ejeConfirmando = false;
      }
      break;
    case EJE_ADELANTE: {
      float c6 = muneca.cambio[POSTURA_ADELANTE][M6];
      float fCal = c6 > 0 ? (r[M6] - centroCal[M6]) / c6 : f;   // respecto del centro calibrado
      if (f < EXCL_F_REPOSO || fCal < EXCL_F_REPOSO) { ejeMuneca = EJE_LIBRE; empezarAsentar(r); }
      break;
    }
    case EJE_COSTADO:
      if (f > EXCL_F_CORTA_COSTADO) { ejeMuneca = EJE_ADELANTE; break; }
      picoCostado = max(picoCostado, as);
      if (as < max(EXCL_S_SALIDA, EXCL_FRACCION_SALIDA * picoCostado)) { ejeMuneca = EJE_LIBRE; empezarAsentar(r); }
      break;
  }

  // Despues de un movimiento: cuando los flex se quedan quietos, ese es el centro nuevo
  // (no durante una calibracion: ahi el centro lo mide la calibracion)
  if (ejeMuneca != EJE_LIBRE || !ejeAsentando) return;
  bool quieto = true;
  for (int k = 0; k < 3; k++) {
    asentarMin[k] = min(asentarMin[k], r[k]);
    asentarMax[k] = max(asentarMax[k], r[k]);
    if (asentarMax[k] - asentarMin[k] > EXCL_QUIETO) quieto = false;
  }
  if (!quieto) {
    if (ahora - tAsentarInicio > EXCL_ASENTAR_MAX_MS) { ejeAsentando = false; return; }
    tAsentarVentana = ahora;   // se sigue moviendo: la ventana de quietud vuelve a empezar
    for (int k = 0; k < 3; k++) asentarMin[k] = asentarMax[k] = r[k];
    return;
  }
  if (ahora - tAsentarVentana < EXCL_ASENTAR_MS) return;
  ejeAsentando = false;
  bool calibrando = calibrandoInicio || calEstado != CAL_NO || acopleToma;
  if (calibrando || as > EXCL_S_MAX_RECENTRO || f > EXCL_F_ACTIVO) return;
  for (int k = 0; k < 3; k++) muneca.centro[k] = k == M6 ? max(muneca.centro[M6], r[M6]) : r[k];
  limitarCentroMuneca();
  centrosRetomados++;
}

void imprimirEjeMuneca() {
  consola.printf(">>> Muneca: eje exclusivo %s (j0 = apagar, j1 = prender)", munecaExclusiva ? "PRENDIDO" : "APAGADO");
  if (munecaExclusiva)
    consola.printf(" | ahora %s | centro re-tomado %lu veces | centro R6/R7/R8 %.0f/%.0f/%.0f (calibrado"
                  " %.0f/%.0f/%.0f) | lecturas imposibles %lu", textoEje(),
                  (unsigned long)centrosRetomados, muneca.centro[M6], muneca.centro[M7], muneca.centro[M8],
                  centroCal[M6], centroCal[M7], centroCal[M8], (unsigned long)lecturasRaras);
  consola.println();
}

float det3(const float m[3][3]) {
  return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
         m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

// a*u + b*v + c*w = x  ->  out = {u, v, w}
bool resolver3(const float a[3], const float b[3], const float c[3], const float x[3], float out[3]) {
  float m[3][3];
  for (int i = 0; i < 3; i++) { m[i][0] = a[i]; m[i][1] = b[i]; m[i][2] = c[i]; }
  float d = det3(m);
  if (fabsf(d) < 1.0f) return false;
  for (int k = 0; k < 3; k++) {
    float mk[3][3];
    for (int i = 0; i < 3; i++)
      for (int j = 0; j < 3; j++) mk[i][j] = j == k ? x[i] : m[i][j];
    out[k] = det3(mk) / d;
  }
  return true;
}

void posturaModoComun(const float x[3], float &f, float &s) {
  float nc = sqrtf(muneca.centro[0] * muneca.centro[0] + muneca.centro[1] * muneca.centro[1] +
                   muneca.centro[2] * muneca.centro[2]);
  float C[3];
  for (int k = 0; k < 3; k++) C[k] = nc > 0 ? muneca.centro[k] / nc * MODO_COMUN_ESCALA : 1.0f;
  const float *A = muneca.cambio[POSTURA_ADELANTE];
  const int lados[] = {POSTURA_MENIQUE, POSTURA_PULGAR};
  float mejorS = 0, mejorF = 0;
  int mejorLado = -1;
  for (int lado : lados) {
    if (!costadoValido(muneca, lado)) continue;
    float sol[3];
    if (!resolver3(A, muneca.cambio[lado], C, x, sol)) continue;
    if (sol[1] > mejorS) { mejorS = sol[1]; mejorF = sol[0]; mejorLado = lado; }
  }
  if (mejorLado >= 0) {
    f = mejorF;
    s = mejorLado == POSTURA_MENIQUE ? mejorS : -mejorS;
    return;
  }
  // Ningun costado: adelante + modo comun (minimos cuadrados con 2 columnas)
  float aa = 0, ac = 0, cc = 0, ax = 0, cx = 0;
  for (int k = 0; k < 3; k++) {
    aa += A[k] * A[k]; ac += A[k] * C[k]; cc += C[k] * C[k]; ax += A[k] * x[k]; cx += C[k] * x[k];
  }
  float det = aa * cc - ac * ac;
  f = det != 0 ? (cc * ax - ac * cx) / det : 0;
  s = 0;
}

// Eje exclusivo: adelante solo con el flex 6; costado solo con el 7 y el 8 (sin restarle nada al 6:
// cuando hay costado, adelante queda bloqueado)
void posturaExclusiva(const float x[3], float &f, float &s) {
  f = x[M6] / muneca.cambio[POSTURA_ADELANTE][M6];
  float d = desvioCostado(muneca, x[M7], x[M8]);
  s = 0;
  const int lados[] = {POSTURA_MENIQUE, POSTURA_PULGAR};
  for (int lado : lados) {
    float dLado = desvioCostado(muneca, muneca.cambio[lado][M7], muneca.cambio[lado][M8]);
    if (!costadoValido(muneca, lado) || d * dLado <= 0) continue;   // es hacia el otro costado
    s = lado == POSTURA_MENIQUE ? d / dLado : -d / dLado;
    break;
  }
}

void posturaMuneca(const float x[3], float &f, float &s) {
  if (munecaExclusiva) { posturaExclusiva(x, f, s); return; }
  if (munecaModoComun) { posturaModoComun(x, f, s); return; }
  // 1) Costado, solo con los flex 7 y 8: el desvio respecto de la proporcion
  //    de adelante se compara con el de cada costado en la calibracion
  float d = desvioCostado(muneca, x[M7], x[M8]);
  float arrastre6 = 0;   // lo que cambia el flex 6 por el costado
  s = 0;
  const int lados[] = {POSTURA_MENIQUE, POSTURA_PULGAR};
  for (int lado : lados) {
    float dLado = desvioCostado(muneca, muneca.cambio[lado][M7], muneca.cambio[lado][M8]);
    if (!costadoValido(muneca, lado) || d * dLado <= 0) continue;   // es hacia el otro costado
    float t = d / dLado;
    // Solo se resta lo que el costado SUBE al flex 6: si lo baja, no se suma
    // (no siempre baja lo mismo, y sumarlo de mas parecia muneca adelante;
    // probado 2026-10-31: hacia el pulgar bajo 180 ohm en la calibracion y
    // nada en la prueba). Que baje solo lleva el servo de adelante a derecha.
    arrastre6 = max(0.0f, t * muneca.cambio[lado][M6]);
    s = lado == POSTURA_MENIQUE ? t : -t;
    break;
  }
  // 2) Adelante, con el flex 6 sin lo que le sube por el costado
  f = (x[M6] - arrastre6) / muneca.cambio[POSTURA_ADELANTE][M6];
}

// =====================================================
// ACOPLE PULGAR -> MUNECA (2026-12-06)
// =====================================================
// Abrir el pulgar (abduccion, pote Bpul) tira del guante y cambia los flex de la muneca (sobre
// todo el 8): la mano movia el pulgar y a la vez la muneca hacia el lado del pulgar. Se mide
// cuanto cambian R6, R7 y R8 por cada cuenta de Bpul, con la muneca quieta y derecha:
//   q1 = pulgar junto | q2 = pulgar abierto al maximo   (cada uno promedia ACOPLE_TOMA_MS)
// y antes de calcular la muneca se resta:
//   R corregida = R - coef x (Bpul - Bpul estirado)   (solo hacia el lado de abrir el pulgar)
// q0 la quita, q la muestra. Se guarda en la memoria ("acoplePul" / "acoplePulOk").
#define ACOPLE_TOMA_MS      2000
#define ACOPLE_MIN_CUENTAS  800    // Bpul tiene que cambiar al menos esto entre q1 y q2
struct AcoplePulgar { float coef[3]; };
AcoplePulgar acoplePulgar = {{0, 0, 0}};
bool acoplePulgarOk = false;
int acopleToma = 0;                // toma en curso: 1 = pulgar junto, 2 = pulgar abierto
uint32_t acopleTomaInicio = 0;
double acopleSumaR[3], acopleSumaB;
uint32_t acopleCant = 0;
float acopleR1[3], acopleB1;
bool acopleTieneQ1 = false;

// Cuanto esta abierto el pulgar respecto de su estirado (0 hacia la palma o sin calibrar)
float desvioAperturaPulgar(float bpul) {
  const int i = CANAL_APERTURA_PULGAR;
  float d = bpul - (float)rPlano[i];
  float sentido = (float)rDoblado[i] - (float)rPlano[i];
  if (sentido == 0 || d * sentido <= 0) return 0;
  return d;
}

void corregirAcoplePulgar(const float r[3], float out[3], float bpul) {
  float d = acoplePulgarOk ? desvioAperturaPulgar(bpul) : 0;
  for (int k = 0; k < 3; k++) out[k] = r[k] - acoplePulgar.coef[k] * d;
}

void imprimirAcoplePulgar() {
  if (!acoplePulgarOk) {
    consola.println(">>> Acople pulgar -> muneca: SIN compensar (q1 pulgar junto, q2 pulgar abierto, muneca quieta)");
    return;
  }
  float b = (float)rDoblado[CANAL_APERTURA_PULGAR] - (float)rPlano[CANAL_APERTURA_PULGAR];
  consola.printf(">>> Acople pulgar -> muneca: con el pulgar abierto del todo se resta R6 %+.0f  R7 %+.0f  R8 %+.0f"
                " (q0 = quitar)\n", acoplePulgar.coef[0] * b, acoplePulgar.coef[1] * b, acoplePulgar.coef[2] * b);
}

// Se llama desde loop(): termina la toma de q1 / q2
void revisarTomaAcople() {
  if (!acopleToma || millis() - acopleTomaInicio < ACOPLE_TOMA_MS) return;
  int toma = acopleToma;
  acopleToma = 0;
  if (acopleCant < 5) { consola.println(">>> ACOPLE PULGAR: no llegaron datos del guante"); return; }
  float R[3], B = acopleSumaB / acopleCant;
  for (int k = 0; k < 3; k++) R[k] = acopleSumaR[k] / acopleCant;
  if (toma == 1) {
    for (int k = 0; k < 3; k++) acopleR1[k] = R[k];
    acopleB1 = B;
    acopleTieneQ1 = true;
    consola.printf(">>> ACOPLE PULGAR: pulgar junto tomado (Bpul %.0f | R6 %.0f R7 %.0f R8 %.0f)."
                  " Ahora abrir el pulgar al maximo, muneca quieta, y q2\n", B, R[0], R[1], R[2]);
    return;
  }
  if (!acopleTieneQ1) { consola.println(">>> ACOPLE PULGAR: primero q1 (pulgar junto)"); return; }
  float dB = B - acopleB1;
  consola.printf(">>> ACOPLE PULGAR: Bpul %+.0f | R6 %+.0f  R7 %+.0f  R8 %+.0f\n", dB, R[0] - acopleR1[0],
                R[1] - acopleR1[1], R[2] - acopleR1[2]);
  if (fabsf(dB) < ACOPLE_MIN_CUENTAS) {
    consola.printf(">>> El pulgar casi no se movio (Bpul %+.0f, hace falta %d): no se guarda\n", dB, ACOPLE_MIN_CUENTAS);
    return;
  }
  float sentido = (float)rDoblado[CANAL_APERTURA_PULGAR] - (float)rPlano[CANAL_APERTURA_PULGAR];
  if (dB * sentido <= 0) {
    consola.println(">>> Bpul se movio al reves que al abrir el pulgar en la calibracion: no se guarda (repetir q1 y q2)");
    return;
  }
  for (int k = 0; k < 3; k++) acoplePulgar.coef[k] = (R[k] - acopleR1[k]) / dB;
  acoplePulgarOk = true;
  memoria.putBytes("acoplePul", &acoplePulgar, sizeof(acoplePulgar));
  memoria.putBool("acoplePulOk", true);
  consola.println(">>> ACOPLE PULGAR: guardado");
  imprimirAcoplePulgar();
}

void cargarAcoplePulgar() {
  if (memoria.getBool("acoplePulOk", false) && memoria.isKey("acoplePul") &&
      memoria.getBytesLength("acoplePul") == sizeof(acoplePulgar)) {
    memoria.getBytes("acoplePul", &acoplePulgar, sizeof(acoplePulgar));
    acoplePulgarOk = true;
  }
}

// =====================================================
// ACOPLE MUNECA -> ABDUCCIONES (2026-12-06)
// =====================================================
// Al reves que el anterior: mover la muneca tira del guante y mueve los potes de la base
// (sobre todo el del pulgar: la mano abria el pulgar al mover solo la muneca). En la
// calibracion de muneca (m / mp) se mide tambien cuanto cambian esos potes en cada postura
// (adelante, menique, pulgar) y al seguir al guante se resta segun la postura de la muneca:
//   pote corregido = pote - (f x cambio adelante + |s| x cambio del costado)
// (f = cuanto va hacia adelante, s = costado, 1 = como en la calibracion). u0 la quita, u la muestra.
// Se guarda en la memoria ("acopleMun" / "acopleMunOk").
const uint8_t CANALES_ACOPLE_MUNECA[] = {8, 9, 11};   // Bpul, Bind, Bmen (numero de canal)
#define CANT_ACOPLE_MUNECA 3
#define J_ACOPLE_BPUL      0                           // posicion de Bpul en la lista
struct AcopleMuneca { float cambio[CANT_POSTURAS][CANT_ACOPLE_MUNECA]; };   // cuentas del ADS
AcopleMuneca acopleMuneca = {};
bool acopleMunecaOk = false;
float munSumaPot[CANT_POSTURAS][CANT_ACOPLE_MUNECA];

int indiceAcopleMuneca(int i) {
  for (int j = 0; j < CANT_ACOPLE_MUNECA; j++) if (CANALES_ACOPLE_MUNECA[j] - 1 == i) return j;
  return -1;
}

// Postura de la muneca (f adelante, s costado) a partir de R6/R7/R8
void posturaDesde(const float r[3], float &f, float &s) {
  float x[3];
  for (int k = 0; k < 3; k++) x[k] = r[k] - muneca.centro[k];
  posturaMuneca(x, f, s);
  f = constrain(f, 0.0f, 1.2f);
  s = constrain(s, -1.2f, 1.2f);
}

// Cuanto le cambia la muneca (postura f, s) al pote j de la lista
float arrastreMuneca(int j, float f, float s) {
  if (!acopleMunecaOk || !munecaCalibrada || j < 0) return 0;
  float a = f * acopleMuneca.cambio[POSTURA_ADELANTE][j];
  if (s > 0) a += s * acopleMuneca.cambio[POSTURA_MENIQUE][j];
  else if (s < 0) a += -s * acopleMuneca.cambio[POSTURA_PULGAR][j];
  return a;
}

void imprimirAcopleMuneca() {
  if (!acopleMunecaOk) {
    consola.println(">>> Acople muneca -> abducciones: SIN compensar (se mide con la calibracion de muneca m / mp)");
    return;
  }
  consola.println(">>> Acople muneca -> abducciones (cuentas que se restan con la muneca al maximo; u0 = quitar):");
  const char *nombres[] = {"", "adelante", "menique", "pulgar"};
  for (int k = POSTURA_ADELANTE; k < CANT_POSTURAS; k++) {
    consola.printf(">>>   %-9s", nombres[k]);
    for (int j = 0; j < CANT_ACOPLE_MUNECA; j++)
      consola.printf("  %s %+6.0f", SERVOS[CANALES_ACOPLE_MUNECA[j] - 1].etiqueta, acopleMuneca.cambio[k][j]);
    consola.println();
  }
}

void cargarAcopleMuneca() {
  if (memoria.getBool("acopleMunOk", false) && memoria.isKey("acopleMun") &&
      memoria.getBytesLength("acopleMun") == sizeof(acopleMuneca)) {
    memoria.getBytes("acopleMun", &acopleMuneca, sizeof(acopleMuneca));
    acopleMunecaOk = true;
  }
}

// Muneca compensada: angulos del servo de adelante y del lateral a partir de
// R6, R7 y R8 juntos
void calcularMuneca(const float r[3], float &angulo6, float &angulo7) {
  // Lectura imposible (cable suelto): la muneca se queda donde estaba (ver EJE EXCLUSIVO)
  static float ultimo6 = SERVOS[FLEX_MUNECA_ADELANTE].anguloPlano, ultimo7 = SERVOS[FLEX_MUNECA_LATERAL].anguloPlano;
  static uint32_t tAvisoRaro = 0;
  int raro = flexMunecaRaro(r);
  if (raro) {
    lecturasRaras++;
    if (millis() - tAvisoRaro > 5000) {
      tAvisoRaro = millis();
      consola.printf(">>> FLEX %d con lectura imposible (%.0f, centro calibrado %.0f): cable suelto o flex roto?"
                    " La muneca se queda quieta\n", raro, r[raro - 6], centroCal[raro - 6]);
    }
    angulo6 = ultimo6;
    angulo7 = ultimo7;
    return;
  }
  float x[3], f, s;
  for (int k = 0; k < 3; k++) x[k] = r[k] - muneca.centro[k];
  posturaMuneca(x, f, s);

  // Eje exclusivo: o adelante o costado (el otro queda en el centro)
  if (munecaExclusiva) {
    actualizarEjeMuneca(r, f, s);
    if (ejeMuneca == EJE_COSTADO) f = 0;
    else s = 0;
  }

  // Si R6 baja (por ejemplo, al cerrar el puno el guante tira del flex) f da
  // negativo: se toma como muneca derecha
  const ServoDedo &sa = SERVOS[FLEX_MUNECA_ADELANTE], &sl = SERVOS[FLEX_MUNECA_LATERAL];
  f = constrain(f, 0.0f, 1.0f);
  float tAdelante = constrain(aplicarZonaCentro(f, ZONA_CENTRO_ADELANTE) * GANANCIA_ADELANTE, 0.0f, 1.0f);
  angulo6 = sa.anguloPlano + tAdelante * (sa.anguloDoblado - sa.anguloPlano);
  // Muneca hacia adelante: costado menos sensible
  float zona = ZONA_CENTRO_COSTADO + (1.0f - ZONA_CENTRO_COSTADO) * ZONA_LATERAL_EXTRA_ADELANTE * f;
  float t = aplicarZonaCentro(constrain(fabsf(s), 0.0f, 1.0f), zona);
  angulo7 = sl.anguloPlano + t * ((s >= 0 ? sl.anguloDoblado : sl.anguloOtroLado) - sl.anguloPlano);
  ultimo6 = angulo6;
  ultimo7 = angulo7;
}

// Barrido lento de un servo entre dos angulos
void barrerServo(int i, int desde, int hasta) {
  int paso = hasta > desde ? 2 : -2;
  for (int a = desde; (a - hasta) * paso <= 0; a += paso) {
    escribirServo(i, a);
    delay(25);
  }
  escribirServo(i, hasta);
}

// Prueba de conexion y de recorrido de un servo
void probarServo(int i) {
  const ServoDedo &s = SERVOS[i];
  if (s.canal == SERVO_DESACTIVADO) {
    consola.printf(">>> %s (canal %d) esta DESACTIVADO (sin calibrar): ver SERVOS[]\n", s.nombre, i + 1);
    return;
  }
  if (esBidireccional(i))
    consola.printf(">>> Prueba %s (canal %d, PCA %s): %d -> %d -> %d -> %d -> %d grados\n",
                  s.nombre, i + 1, textoPCA(i), s.anguloPlano, s.anguloDoblado, s.anguloPlano,
                  s.anguloOtroLado, s.anguloPlano);
  else
    consola.printf(">>> Prueba %s (canal %d, PCA %s): %d -> %d -> %d grados\n",
                  s.nombre, i + 1, textoPCA(i), s.anguloPlano, s.anguloDoblado, s.anguloPlano);
  barrerServo(i, s.anguloPlano, s.anguloDoblado);
  delay(400);
  barrerServo(i, s.anguloDoblado, s.anguloPlano);
  if (esBidireccional(i)) {
    delay(400);
    barrerServo(i, s.anguloPlano, s.anguloOtroLado);
    delay(400);
    barrerServo(i, s.anguloOtroLado, s.anguloPlano);
  }
  anguloServo[i] = s.anguloPlano;
  escribirServo(i, anguloServo[i]);
  xQueueReset(cola);   // descarta los paquetes que llegaron durante la prueba
  ultimoSeq = 0;
  tUltimoRx = millis();   // la pausa de la prueba no cuenta como SIN SENAL
}

// =====================================================
// CALIBRACION
// =====================================================
bool esAutoCero(int i) {
  if (SERVOS[i].canal == SERVO_DESACTIVADO || rPlano[i] == rDoblado[i]) return false;
  for (uint8_t c : CANALES_AUTO_CERO) if (c - 1 == i) return true;
  return false;
}

void reiniciarAutoCero() {
  for (int i = 0; i < CANT_CANALES; i++) {
    autoDesvio[i] = 0;
    autoMinBloque[i] = 1e9;
    for (int b = 0; b < AUTO_CERO_BLOQUES; b++) autoMinVentana[i][b] = 1e9;
  }
  autoBloquesLlenos = autoIndice = 0;
  autoInicioBloque = millis();
}

bool autoCeroActivo() {
  return autoCero && !calibrandoInicio && calEstado == CAL_NO && !acopleToma;
}

// Valor del canal sin la deriva (y actualiza la correccion)
float corregirDeriva(int i, float v) {
  if (!esAutoCero(i)) return v;
  if (!autoCeroActivo()) return v - autoDesvio[i];
  float rango = (float)rDoblado[i] - (float)rPlano[i];
  float lim = AUTO_CERO_MAX * fabsf(rango);
  float t = (v - autoDesvio[i] - (float)rPlano[i]) / rango;
  if (t < -AUTO_CERO_TOL) {   // mas estirado que el estirado: se corre ahi
    autoDesvio[i] = constrain(autoDesvio[i] + t * rango, -lim, lim);
    t = (v - autoDesvio[i] - (float)rPlano[i]) / rango;
  }
  if (t < autoMinBloque[i]) autoMinBloque[i] = t;
  return v - autoDesvio[i];
}

// Cada AUTO_CERO_BLOQUE_MS: si en toda la ventana el dedo no volvio al estirado, sube de a poco
void avanzarAutoCero() {
  if (!autoCeroActivo()) { autoInicioBloque = millis(); return; }
  if (millis() - autoInicioBloque < AUTO_CERO_BLOQUE_MS) return;
  autoInicioBloque = millis();
  for (int i = 0; i < CANT_CANALES; i++) {
    autoMinVentana[i][autoIndice] = autoMinBloque[i];
    autoMinBloque[i] = 1e9;
  }
  autoIndice = (autoIndice + 1) % AUTO_CERO_BLOQUES;
  if (autoBloquesLlenos < AUTO_CERO_BLOQUES) autoBloquesLlenos++;
  if (autoBloquesLlenos < AUTO_CERO_BLOQUES) return;
  for (int i = 0; i < CANT_CANALES; i++) {
    if (!esAutoCero(i)) continue;
    float m = 1e9;
    for (int b = 0; b < AUTO_CERO_BLOQUES; b++) m = fminf(m, autoMinVentana[i][b]);
    if (m > 1e8 || m <= AUTO_CERO_TOL) continue;
    float rango = (float)rDoblado[i] - (float)rPlano[i];
    float lim = AUTO_CERO_MAX * fabsf(rango);
    float nuevo = constrain(autoDesvio[i] + AUTO_CERO_SUBIDA * m * rango, -lim, lim);
    float dt = (nuevo - autoDesvio[i]) / rango;
    autoDesvio[i] = nuevo;
    for (int b = 0; b < AUTO_CERO_BLOQUES; b++) autoMinVentana[i][b] -= dt;   // ya corregido
  }
}

void imprimirAutoCero() {
  consola.printf(">>> Correccion automatica de deriva: %s (e0 = apagar, e1 = prender)\n", autoCero ? "PRENDIDA" : "APAGADA");
  consola.print(">>>  ");
  for (int i = 0; i < CANT_CANALES; i++) {
    if (!esAutoCero(i)) continue;
    float rango = (float)rDoblado[i] - (float)rPlano[i];
    consola.printf(" %s %+.0f%%", SERVOS[i].etiqueta, 100 * autoDesvio[i] / rango);
  }
  consola.println("  (del recorrido; + = el estirado se corrio hacia doblado)");
  if (munecaCalibrada)
    consola.printf(">>>   muneca: recentrado automatico %s, centro actual R6/R7/R8 %.0f/%.0f/%.0f\n",
                  autoCero ? "PRENDIDO" : "APAGADO", muneca.centro[M6], muneca.centro[M7], muneca.centro[M8]);
}

void guardarCalibracion() {
  esperandoCero = false;   // con una calibracion nueva no hace falta esperar el cero
  reiniciarAutoCero();
  memoria.putBytes("rPlano", rPlano, sizeof(rPlano));
  memoria.putBytes("rDoblado", rDoblado, sizeof(rDoblado));
  memoria.putBytes("rOtroLado", rOtroLado, sizeof(rOtroLado));
  calibracionGuardada = true;
  canalesGuardados = CANT_CANALES;
}

// La calibracion de muneca se guarda aparte (la de antes, de 2 flex, estaba
// en "acople" y ya no se usa)
void guardarMuneca() {
  reiniciarEjeMuneca();   // centro o calibracion nuevos: el eje exclusivo arranca de cero
  for (int k = 0; k < 3; k++) centroCal[k] = muneca.centro[k];
  memoria.putBytes("muneca", &muneca, sizeof(muneca));
  memoria.putBool("munecaOk", munecaCalibrada);
}

// Canales de la muneca con la compensacion calibrada (se manejan juntos)
bool esMunecaCompensada(int i) {
  return munecaCalibrada && (i == FLEX_MUNECA_ADELANTE || i == FLEX_MUNECA_LATERAL);
}

// Vuelve a tomar el centro de la muneca compensada (los flex no vuelven
// siempre al mismo valor; cuanto cambian en cada postura si se mantiene).
// Si la muneca parece doblada, deja el centro guardado.
bool recentrarMuneca(const float medido[3]) {
  if (int raro = flexMunecaRaro(medido)) {
    consola.printf(">>> FLEX %d con lectura imposible (%.0f): se deja el centro guardado\n", raro, medido[raro - 6]);
    return false;
  }
  float x[3], f, s;
  for (int k = 0; k < 3; k++) x[k] = medido[k] - muneca.centro[k];
  posturaMuneca(x, f, s);
  if (f > 0.5f || fabsf(s) > 0.5f) {
    consola.printf(">>> La muneca parece doblada (adelante %.0f%%, costado %+.0f%%): se deja el centro guardado\n",
                  100 * f, 100 * s);
    return false;
  }
  for (int k = 0; k < 3; k++) muneca.centro[k] = medido[k];
  return true;
}

// Mueve el centro de un flex sin cambiar cuanto cambia en cada postura
void moverCentro(int i, uint32_t nuevo) {
  int32_t dif = (int32_t)nuevo - (int32_t)rPlano[i];
  rPlano[i] = nuevo;
  rDoblado[i] += dif;
  rOtroLado[i] += dif;
}

// "Otro lado" por defecto: un poco por debajo del centro
uint32_t otroLadoInicial(uint32_t plano) {
  return plano > 2 * RANGO_INICIAL_OTRO_LADO ? plano - RANGO_INICIAL_OTRO_LADO : plano / 2;
}

// El otro lado tiene que quedar por debajo del centro (el doblado queda por encima)
bool otroLadoValido(int i) {
  return rOtroLado[i] + RANGO_MINIMO_OTRO_LADO <= rPlano[i];
}

// Lee un arreglo de la memoria aunque tenga menos canales que ahora (una
// calibracion vieja de 7 flex sirve igual: los canales nuevos quedan sin
// calibrar). Devuelve cuantos canales se leyeron.
int cargarArreglo(const char *clave, uint32_t *arreglo) {
  size_t largo = memoria.isKey(clave) ? memoria.getBytesLength(clave) : 0;
  if (largo == 0 || largo % sizeof(uint32_t) || largo > CANT_CANALES * sizeof(uint32_t)) return 0;
  memoria.getBytes(clave, arreglo, largo);
  return largo / sizeof(uint32_t);
}

bool canalCalibrado(int i) { return calibracionGuardada && i < canalesGuardados; }

void cargarCalibracion() {
  for (int i = 0; i < CANT_CANALES; i++) {
    rPlano[i] = R_PLANO_INICIAL;
    rDoblado[i] = SERVOS[i].tipoSensor == SENSOR_FLEX ? R_PLANO_INICIAL + RANGO_INICIAL : R_PLANO_INICIAL;
    rOtroLado[i] = otroLadoInicial(R_PLANO_INICIAL);
  }
  canalesGuardados = min(cargarArreglo("rPlano", rPlano), cargarArreglo("rDoblado", rDoblado));
  bool ok = canalesGuardados > 0;
  calibracionGuardada = ok;
  if (ok) {
    // Los canales que no estaban guardados vuelven al valor por defecto
    for (int i = canalesGuardados; i < CANT_CANALES; i++) {
      rPlano[i] = R_PLANO_INICIAL;
      rDoblado[i] = SERVOS[i].tipoSensor == SENSOR_FLEX ? R_PLANO_INICIAL + RANGO_INICIAL : R_PLANO_INICIAL;
    }
    // Calibraciones viejas no tienen el otro lado: se usa el valor por defecto
    cargarArreglo("rOtroLado", rOtroLado);
    for (int i = 0; i < CANT_CANALES; i++)
      if (!otroLadoValido(i)) rOtroLado[i] = otroLadoInicial(rPlano[i]);
    if (canalesGuardados < CANT_CANALES)
      consola.printf("Calibracion guardada de %d canales: los canales %d a %d estan SIN CALIBRAR (hacer c)\n",
                    canalesGuardados, canalesGuardados + 1, CANT_CANALES);
  }
  consola.println(ok ? "Calibracion cargada de la memoria." : "Sin calibracion guardada: valores por defecto.");

  cargarAcoplePulgar();
  cargarAcopleMuneca();
  if (memoria.getBool("munecaOk", false) && memoria.isKey("muneca") &&
      memoria.getBytesLength("muneca") == sizeof(muneca)) {
    memoria.getBytes("muneca", &muneca, sizeof(muneca));
    for (int k = 0; k < 3; k++) centroCal[k] = muneca.centro[k];
    munecaCalibrada = true;
  } else {
    consola.println("Muneca sin compensar (flex 6, 7 y 8): hacer la calibracion de muneca (m) con el guante puesto.");
  }
}

void imprimirMuneca() {
  if (!munecaCalibrada) {
    consola.println(">>> Muneca SIN compensar: cada flex mueve su servo (flex 7 pre-curvado: menique / centro / pulgar;"
                   " el flex 8 no se usa). Calibrar con m.");
    return;
  }
  const ServoDedo &sl = SERVOS[FLEX_MUNECA_LATERAL];
  consola.println(">>> Muneca compensada (comando m), en ohm:        R6      R7      R8");
  consola.printf(">>>   centro                                  %6.0f  %6.0f  %6.0f\n",
                muneca.centro[M6], muneca.centro[M7], muneca.centro[M8]);
  const char *nombres[] = {"", "adelante", "costado menique", "costado pulgar"};
  for (int k = POSTURA_ADELANTE; k < CANT_POSTURAS; k++) {
    consola.printf(">>>   %-16s (cambio)               %+6.0f  %+6.0f  %+6.0f", nombres[k],
                  muneca.cambio[k][M6], muneca.cambio[k][M7], muneca.cambio[k][M8]);
    if (k == POSTURA_ADELANTE) consola.printf("   -> adelante a %d gr", SERVOS[FLEX_MUNECA_ADELANTE].anguloDoblado);
    else if (!costadoValido(muneca, k)) consola.print("   -> NO SE USA (no se distingue de adelante)");
    else consola.printf("   -> lateral a %d gr", k == POSTURA_MENIQUE ? sl.anguloDoblado : sl.anguloOtroLado);
    consola.println();
  }
}

void cargarGanancia() {
  for (int i = 0; i < CANT_CANALES; i++) ganancia[i] = 1.0f;
  if (memoria.isKey(NVS_GANANCIA) && memoria.getBytesLength(NVS_GANANCIA) == sizeof(ganancia)) {
    memoria.getBytes(NVS_GANANCIA, ganancia, sizeof(ganancia));
  } else {
    for (uint8_t c : CANALES_CON_GANANCIA) ganancia[c - 1] = GANANCIA_DEDOS;
    for (const auto &g : GANANCIA_ABDUCCION) ganancia[g.canal - 1] = g.ganancia;
  }
}

void imprimirGanancia() {
  consola.print(">>> Ganancia (sensibilidad):");
  bool alguna = false;
  for (int i = 0; i < CANT_CANALES; i++) {
    if (ganancia[i] == 1.0f) continue;
    consola.printf("  %d %s x%.2f (max con el %.0f%%)", i + 1, SERVOS[i].etiqueta, ganancia[i], 100.0f / ganancia[i]);
    alguna = true;
  }
  consola.println(alguna ? "" : " ninguna (todos x1)");
}

void imprimirCompensacionPulgar() {
  if (!COMPENSAR_PULGAR) {
    consola.println(">>> Compensacion del pulgar: DESACTIVADA (COMPENSAR_PULGAR = false)");
    return;
  }
  consola.printf(">>> Compensacion del pulgar: K = %.3f (desde la apertura en %.0f; en 95 el nudillo se corre +%.0f)\n",
                kPulgar, APERTURA_PULGAR_MIN + ZONA_SIN_COMPENSACION, compensacionPulgar(95));
}

void imprimirCalibracion() {
  consola.println(">>> Calibracion (flex: lectura 10k^2/R, sube al doblar; potenciometros en cuentas del ADS):");
  consola.println(">>>   canal  sensor  servo       PCA   estirado -> gr    doblado -> gr    otro lado -> gr");
  for (int i = 0; i < CANT_CANALES; i++) {
    const ServoDedo &s = SERVOS[i];
    consola.printf(">>>    %2d    %-5s   %-11s %5s %6lu -> %3d     %6lu -> %3d",
                  i + 1, s.etiqueta, s.nombre, textoPCA(i), (unsigned long)rPlano[i], s.anguloPlano,
                  (unsigned long)rDoblado[i], s.anguloDoblado);
    if (esBidireccional(i))
      consola.printf("     %6lu -> %3d", (unsigned long)rOtroLado[i], s.anguloOtroLado);
    if (s.canal == SERVO_DESACTIVADO) consola.print("     (DESACTIVADO: sin calibrar)");
    else if (esMunecaCompensada(i)) consola.print("     (no se usa: muneca compensada, ver abajo)");
    else if (rPlano[i] == rDoblado[i]) consola.print("     (SIN CALIBRAR: servo quieto)");
    consola.println();
  }
  imprimirMuneca();
  imprimirAcoplePulgar();
  imprimirAcopleMuneca();
  consola.printf(">>> Muneca diferencial: A (mcb, PCA %d) = %.0f, B (mcf, PCA %d) = %.0f (limite %d-%d)\n",
                CANAL_PCA_MUNECA_A, anguloMunecaA, CANAL_PCA_MUNECA_B, anguloMunecaB, LIMITE_MUNECA_MIN,
                LIMITE_MUNECA_MAX);
  imprimirCompensacionPulgar();
  imprimirGanancia();
}

void imprimirEncabezado() {
  consola.print("RECIBIDO    tiempo     seq |");
  for (int i = 0; i < CANT_CANALES; i++) {
    consola.printf(" %5s", SERVOS[i].etiqueta);
    if (i == FLEX_MUNECA_LATERAL) consola.print("    F8");   // flex 8: sin servo, despues del 7
  }
  consola.print(" |");
  for (int i = 0; i < CANT_CANALES; i++) consola.printf(" A%-2d", i + 1);
  consola.println(" (gr) | perdidos");
}

// Promedio de R6, R7 y R8 juntado en calSumaMuneca
void promedioMuneca(float medido[3]) {
  for (int k = 0; k < 3; k++) medido[k] = (float)calSumaMuneca[k] / calCant;
}

void terminarCalibracionInicio() {
  bool esCero = ceroEnCurso;
  ceroEnCurso = false;
  reiniciarAutoCero();
  if (CERO_CON_HOME && !esCero) {
    // Al encender: solo arrancan los canales que nunca se calibraron; el cero se toma con HOME
    for (int i = 0; i < CANT_CANALES; i++) {
      if (esMunecaCompensada(i) || canalCalibrado(i)) continue;
      uint32_t medido = calSuma[i] / calCant;
      rPlano[i] = medido;
      rDoblado[i] = SERVOS[i].tipoSensor == SENSOR_FLEX ? medido + RANGO_INICIAL : medido;
      rOtroLado[i] = otroLadoInicial(medido);
    }
    calibrandoInicio = false;
    imprimirCalibracion();
    consola.println("\n>>> MANO EN HOME ESPERANDO EL CERO: con el guante puesto, mano recta, dedos juntos y muneca");
    consola.println(">>> derecha, apretar HOME del guante hasta que la mano empiece a seguir (HOME -> HOME).");
    consola.println(">>> (h desde la PC = seguir con el cero guardado, sin tomarlo)");
    imprimirEncabezado();
    return;
  }
  if (munecaCalibrada) {
    float medido[3];
    promedioMuneca(medido);
    if (fminf(medido[M6], fminf(medido[M7], medido[M8])) < LECTURA_MINIMA_CERO)
      consola.printf(">>> Muneca: algun flex parece DESCONECTADO (%.0f/%.0f/%.0f): se deja el centro guardado\n",
                    medido[M6], medido[M7], medido[M8]);
    else
      recentrarMuneca(medido);
  }
  for (int i = 0; i < CANT_CANALES; i++) {
    if (esMunecaCompensada(i)) continue;   // ya se tomo el centro de la muneca
    uint32_t medido = calSuma[i] / calCant;
    if (canalCalibrado(i) && medido < LECTURA_MINIMA_CERO) {
      consola.printf(">>> Canal %d (%s) parece DESCONECTADO (%lu): se deja el estirado guardado\n",
                    i + 1, SERVOS[i].etiqueta, (unsigned long)medido);
      continue;
    }
    // Nunca se calibro: estirado medido; flex = estirado + rango tipico,
    // potenciometro = sin movimiento hasta calibrarlo con c
    if (!canalCalibrado(i)) {
      rPlano[i] = medido;
      rDoblado[i] = SERVOS[i].tipoSensor == SENSOR_FLEX ? medido + RANGO_INICIAL : medido;
      rOtroLado[i] = otroLadoInicial(medido);
      continue;
    }
    // Si el dedo ya estaba doblado al arrancar, se deja el estirado guardado
    // (sirve para los dos sentidos: el potenciometro puede subir o bajar)
    float rango = (float)rDoblado[i] - (float)rPlano[i];
    if (rango != 0 && ((float)medido - (float)rPlano[i]) / rango > 0.5f) {
      consola.printf(">>> Canal %d (%s) parece doblado al arrancar (%lu): se deja el estirado guardado\n",
                    i + 1, SERVOS[i].etiqueta, (unsigned long)medido);
      continue;
    }
    // Bidireccional: tambien puede estar doblado hacia el otro lado
    int32_t rangoOtro = (int32_t)rPlano[i] - (int32_t)rOtroLado[i];
    if (esBidireccional(i) && (int32_t)rPlano[i] - (int32_t)medido > rangoOtro / 2) {
      consola.printf(">>> Canal %d (%s) parece doblado hacia el otro lado al arrancar (%lu): se deja el centro guardado\n",
                    i + 1, SERVOS[i].etiqueta, (unsigned long)medido);
      continue;
    }
    // Ya calibrado: el doblado y el otro lado se corren junto con el estirado
    // (el flex no vuelve siempre al mismo valor, pero cuanto cambia al doblarlo
    // si se mantiene)
    moverCentro(i, medido);
  }
  calibrandoInicio = false;
  if (esCero) {
    esperandoCero = false;
    guardarCalibracion();
    if (munecaCalibrada) guardarMuneca();
    consola.println(">>> CERO TOMADO Y GUARDADO: la mano sigue al guante");
  }
  imprimirCalibracion();
  imprimirEncabezado();
}

// Cero pedido con el boton HOME (al volver a seguir al guante): promedia PAQUETES_CERO paquetes
void iniciarCero() {
  if (calibrandoInicio || calEstado != CAL_NO) return;
  calCant = 0;
  for (int i = 0; i < CANT_CANALES; i++) calSuma[i] = 0;
  for (int k = 0; k < 3; k++) calSumaMuneca[k] = 0;
  ceroEnCurso = true;
  calibrandoInicio = true;   // la mano se queda en HOME hasta terminar
  consola.println(">>> CERO: mano recta, dedos juntos y muneca derecha, quieta 2 s...");
}

void iniciarCalibracionMuneca(bool pasoAPaso = false, bool soloAdelante = false);   // esta mas abajo

// completa = true (boton del guante): dedos y despues muneca (c + m seguidas)
void iniciarCalibracionGuiada(bool completa = false) {
  if (!hayDatos || calibrandoInicio) { consola.println(">>> Sin datos del guante: no se puede calibrar"); return; }
  calCompleta = completa;
  calPasoBase = 0;
  calPasosTotal = completa ? 3 + CANT_FASES_MUNECA : 3;
  if (completa) consola.println("\n>>> CALIBRACION COMPLETA: dedos (3 fases) y despues muneca (7 fases)");
  calEstado = CAL_ABIERTA;
  calInicio = calUltimoAviso = millis();
  calCant = 0;
  for (int i = 0; i < CANT_CANALES; i++) calSuma[i] = 0;
  for (int k = 0; k < 3; k++) calSumaMuneca[k] = 0;
  // Las indicaciones "CALIBRACION n/3: ..." las lee en voz alta el script de calibracion
  consola.println("\n>>> CALIBRACION 1/3: Mano abierta, dedos estirados y juntos, muneca derecha. Quieta.");
}

// Potenciometro: el sentido (sube o baja) depende de como esta montado, asi
// que el doblado es el extremo que mas se alejo del estirado
void calibrarPotenciometro(int i, float plano) {
  float sube = calMax[i] - plano, baja = plano - calMin[i];
  float rango = max(sube, baja);
  if (rango < RANGO_MINIMO_POT) {
    consola.printf(">>> Canal %d (%s) casi no cambio (%.0f cuentas): se deja la calibracion anterior\n",
                  i + 1, SERVOS[i].etiqueta, rango);
    return;
  }
  rPlano[i] = (uint32_t)plano;
  rDoblado[i] = (uint32_t)(sube >= baja ? calMax[i] - MARGEN_DOBLADO * rango : calMin[i] + MARGEN_DOBLADO * rango);
  // Si se movio mucho para los dos lados puede que se haya movido otro dedo
  if (min(sube, baja) > 0.5f * rango)
    consola.printf(">>> Canal %d (%s): cambio para los dos lados (+%.0f / -%.0f), revisar\n",
                  i + 1, SERVOS[i].etiqueta, sube, baja);
}

void avanzarCalibracionGuiada() {
  uint32_t ahora = millis();
  if (calEstado == CAL_ABIERTA && ahora - calInicio >= CAL_ABIERTA_MS) {
    if (calCant == 0) {
      consola.println(">>> Sin datos: calibracion cancelada");
      calEstado = CAL_NO;
      calCompleta = false;
      return;
    }
    for (int i = 0; i < CANT_CANALES; i++) calMax[i] = calMin[i] = calSuma[i] / calCant;
    calEstado = CAL_CERRADA;
    calInicio = calUltimoAviso = ahora;
    consola.println(calCompleta ? ">>> CALIBRACION 2/3: Cerrar la mano fuerte, doblando los nudillos."
                               : ">>> CALIBRACION 2/3: Cerrar la mano fuerte, doblando los nudillos. Despues muneca adelante, al menique y al pulgar.");
  } else if (calEstado == CAL_CERRADA && ahora - calInicio >= (calCompleta ? CAL_CERRADA_COMPLETA_MS : CAL_CERRADA_MS)) {
    calEstado = CAL_SEPARAR;
    calInicio = calUltimoAviso = ahora;
    consola.println(">>> CALIBRACION 3/3: Abrir la mano y separar los dedos hacia los costados, al maximo.");
  } else if (calEstado == CAL_SEPARAR && ahora - calInicio >= CAL_SEPARAR_MS) {
    calEstado = CAL_NO;
    // Muneca compensada: de la fase 1 (muneca derecha) solo se toma el centro;
    // cuanto cambia en cada postura se calibra con m
    if (munecaCalibrada) {
      float medido[3];
      promedioMuneca(medido);
      if (recentrarMuneca(medido)) {
        guardarMuneca();
        consola.println(">>> Muneca: se volvio a tomar el centro (lo demas se calibra con m)");
      }
    }
    for (int i = 0; i < CANT_CANALES; i++) {
      uint32_t plano = calSuma[i] / calCant;
      float rango = calMax[i] - plano;
      if (esMunecaCompensada(i)) continue;
      if (SERVOS[i].tipoSensor == SENSOR_POT) {
        calibrarPotenciometro(i, plano);
        continue;
      }
      if (rango < RANGO_MINIMO) {
        consola.printf(">>> Flex %d casi no cambio (%.0f ohm): se deja la calibracion anterior\n", i + 1, rango);
        continue;
      }
      // Bidireccional: el otro lado es el minimo medido (si el centro se mueve,
      // un otro lado viejo puede quedar mal, por eso se revisa despues)
      if (esBidireccional(i)) {
        float rangoOtro = plano - calMin[i];
        if (rangoOtro >= RANGO_MINIMO_OTRO_LADO)
          rOtroLado[i] = (uint32_t)(calMin[i] + MARGEN_DOBLADO * rangoOtro);
        else
          consola.printf(">>> Flex %d casi no cambio hacia el otro lado (%.0f ohm): se deja el anterior\n",
                        i + 1, rangoOtro);
      }
      rPlano[i] = plano;
      rDoblado[i] = (uint32_t)(calMax[i] - MARGEN_DOBLADO * rango);
      if (esBidireccional(i) && !otroLadoValido(i)) rOtroLado[i] = otroLadoInicial(rPlano[i]);
    }
    guardarCalibracion();
    if (calCompleta) {
      // Boton del guante: sigue con la muneca (igual que m)
      calCompleta = false;
      consola.println(">>> Calibracion de los dedos terminada y guardada. Sigue la muneca.");
      munecaDesdeCompleta = true;
      iniciarCalibracionMuneca();
      return;
    }
    consola.println(">>> Calibracion terminada y guardada.");
    imprimirCalibracion();
    imprimirEncabezado();
  } else if (ahora - calUltimoAviso >= 1000) {
    calUltimoAviso = ahora;
    uint32_t total = calEstado == CAL_ABIERTA ? CAL_ABIERTA_MS
                   : calEstado == CAL_CERRADA ? (calCompleta ? CAL_CERRADA_COMPLETA_MS : CAL_CERRADA_MS)
                                              : CAL_SEPARAR_MS;
    consola.printf(">>> ... %lu s\n", (unsigned long)((total - (ahora - calInicio) + 999) / 1000));
  }
}

// =====================================================
// CALIBRACION DE MUNECA (comando m)
// =====================================================
// Modo PASO A PASO (comando mp): cada fase espera el comando n; ahi promedia
// MUN_TOMA_MS y pasa a la siguiente (en vez de avanzar por tiempo)
#define MUN_TOMA_MS 2000
bool munecaPasoAPaso = false;
bool munTomando = false;
uint32_t munTomaInicio = 0;
// Comando ma: solo adelante (las 3 primeras fases: centro, adelante, centro). Actualiza el centro
// y el cambio hacia adelante; los costados quedan como estaban
bool munSoloAdelante = false;
int fasesMuneca() { return munSoloAdelante ? 3 : CANT_FASES_MUNECA; }

void avisarFaseMuneca() {
  consola.printf(">>> MUNECA %d/%d: %s%s\n", faseMuneca + 1, fasesMuneca(), FASES_MUNECA[faseMuneca].aviso,
                munecaPasoAPaso ? "  -> enviar n cuando este en la postura" : "");
}

void iniciarCalibracionMuneca(bool pasoAPaso, bool soloAdelante) {
  bool desdeCompleta = munecaDesdeCompleta;
  munecaDesdeCompleta = false;
  if (!hayDatos || calibrandoInicio) { consola.println(">>> Sin datos del guante: no se puede calibrar"); return; }
  if (soloAdelante && !munecaCalibrada) {
    consola.println(">>> ma necesita una calibracion de muneca completa (mp) para conservar los costados");
    return;
  }
  munSoloAdelante = soloAdelante;
  calPasoBase = desdeCompleta ? 3 : 0;
  calPasosTotal = calPasoBase + fasesMuneca();
  for (int k = 0; k < CANT_POSTURAS; k++) {
    for (int j = 0; j < 3; j++) munSuma[k][j] = 0;
    for (int j = 0; j < CANT_ACOPLE_MUNECA; j++) munSumaPot[k][j] = 0;
    munCant[k] = 0;
  }
  faseMuneca = 0;
  munecaPasoAPaso = pasoAPaso;
  munTomando = false;
  calEstado = CAL_MUNECA;
  calInicio = millis();
  consola.printf("\n>>> CALIBRACION DE MUNECA%s%s: mano abierta, seguir las indicaciones\n",
                soloAdelante ? " SOLO ADELANTE" : "", pasoAPaso ? " PASO A PASO" : "");
  avisarFaseMuneca();
}

// Paso a paso: tomar la postura actual (comando n)
void tomarPosturaMuneca() {
  if (calEstado != CAL_MUNECA || !munecaPasoAPaso) {
    consola.println(">>> n solo sirve en la calibracion de muneca paso a paso (mp)");
    return;
  }
  if (munTomando) return;
  munTomando = true;
  munTomaInicio = millis();
  consola.printf(">>> Tomando postura %d/%d (quieta %d s)...\n", faseMuneca + 1, fasesMuneca(), MUN_TOMA_MS / 1000);
}

// Junta datos de la fase actual (solo despues de llegar a la postura)
void juntarDatosMuneca(const PaqueteGuante &p) {
  if (munecaPasoAPaso ? !munTomando : millis() - calInicio < CAL_DESCARTE_MS) return;
  uint8_t k = FASES_MUNECA[faseMuneca].postura;
  for (int j = 0; j < 3; j++) munSuma[k][j] += lecturaFlex(p.resistencia[FLEX_MUNECA[j]]);
  for (int j = 0; j < CANT_ACOPLE_MUNECA; j++) munSumaPot[k][j] += valorCanal(p, CANALES_ACOPLE_MUNECA[j] - 1);
  munCant[k]++;
}

void terminarCalibracionMuneca() {
  calEstado = CAL_NO;
  for (int k = 0; k < CANT_POSTURAS; k++) {
    if (munSoloAdelante && k > POSTURA_ADELANTE) continue;
    if (munCant[k] == 0) { consola.println(">>> Sin datos: calibracion de muneca cancelada"); return; }
  }

  // Promedio de cada postura (el centro promedia todas las vueltas al centro:
  // el flex no vuelve siempre al mismo valor)
  CalMuneca nueva = {};
  if (munSoloAdelante) {   // los costados quedan como estaban (ya tienen el margen aplicado)
    nueva = muneca;
    for (int k = POSTURA_MENIQUE; k < CANT_POSTURAS; k++)
      for (int j = 0; j < 3; j++) nueva.cambio[k][j] /= 1.0f - MARGEN_DOBLADO;
  }
  const int ultimaPostura = munSoloAdelante ? POSTURA_ADELANTE : CANT_POSTURAS - 1;
  for (int j = 0; j < 3; j++) nueva.centro[j] = munSuma[POSTURA_CENTRO][j] / munCant[POSTURA_CENTRO];
  for (int k = POSTURA_ADELANTE; k <= ultimaPostura; k++)
    for (int j = 0; j < 3; j++) nueva.cambio[k][j] = munSuma[k][j] / munCant[k] - nueva.centro[j];

  const char *nombres[] = {"centro", "adelante", "menique", "pulgar"};
  consola.println(">>> Muneca, en ohm:                       R6      R7      R8");
  consola.printf(">>>   centro                           %6.0f  %6.0f  %6.0f\n",
                nueva.centro[M6], nueva.centro[M7], nueva.centro[M8]);
  for (int k = POSTURA_ADELANTE; k < CANT_POSTURAS; k++)
    consola.printf(">>>   %-10s (cambio)              %+6.0f  %+6.0f  %+6.0f\n", nombres[k],
                  nueva.cambio[k][M6], nueva.cambio[k][M7], nueva.cambio[k][M8]);

  // El servo llega al final un poco antes del maximo medido (igual que en la
  // calibracion guiada)
  for (int k = POSTURA_ADELANTE; k < CANT_POSTURAS; k++)
    for (int j = 0; j < 3; j++) nueva.cambio[k][j] *= 1.0f - MARGEN_DOBLADO;

  // Adelante tiene que mover bien el flex 6
  if (nueva.cambio[POSTURA_ADELANTE][M6] < RANGO_MINIMO_ADELANTE) {
    consola.printf(">>> El flex 6 casi no cambio hacia adelante (%+.0f ohm): calibracion cancelada\n",
                  nueva.cambio[POSTURA_ADELANTE][M6]);
    return;
  }

  // Cada costado tiene que mover los flex 7 y 8 distinto que adelante
  float p7, p8;
  proporcionAdelante(nueva, p7, p8);
  consola.printf(">>> Hacia adelante los flex 7 y 8 cambian en proporcion %.2f : %.2f%s\n", p7, p8,
                hypotf(nueva.cambio[POSTURA_ADELANTE][M7], nueva.cambio[POSTURA_ADELANTE][M8]) < RANGO_MINIMO_COSTADO
                    ? " (casi no cambian: se toma 1 : 1)" : "");
  float desvio[CANT_POSTURAS];
  int validos = 0;
  for (int k = POSTURA_MENIQUE; k <= POSTURA_PULGAR; k++) {
    float l7 = nueva.cambio[k][M7], l8 = nueva.cambio[k][M8];
    float largo = hypotf(l7, l8);
    desvio[k] = desvioCostado(nueva, l7, l8);
    bool ok = costadoValido(nueva, k);
    validos += ok;
    consola.printf(">>> Costado del %-8s: flex 7 y 8 cambian %4.0f ohm, distinto de adelante en %3.0f%% -> %s\n",
                  nombres[k], largo, largo > 0 ? 100 * fabsf(desvio[k]) / largo : 0.0f,
                  ok ? "OK" : largo < RANGO_MINIMO_COSTADO ? "NO SE USA (casi no cambian)"
                                                            : "NO SE USA (parece adelante)");
  }
  if (validos == 0) {
    consola.println(">>> Ningun costado se distingue de adelante con los flex 7 y 8.");
    consola.println(">>> Revisar la colocacion de los flex 7 y 8. Calibracion cancelada.");
    return;
  }
  if (validos == 2 && desvio[POSTURA_MENIQUE] * desvio[POSTURA_PULGAR] > 0) {
    consola.println(">>> Los dos costados mueven los flex 7 y 8 hacia el mismo lado: no se pueden distinguir.");
    consola.println(">>> Revisar la colocacion de los flex 7 y 8. Calibracion cancelada.");
    return;
  }
  if (validos == 1)
    consola.println(">>> ATENCION: el servo lateral solo va a ir hacia un costado (el otro NO SE USA)");

  muneca = nueva;
  munecaCalibrada = true;
  guardarMuneca();
  consola.println(">>> Calibracion de muneca terminada y guardada.");
  // Acople muneca -> abducciones: cuanto cambio cada pote de la base en cada postura
  for (int k = POSTURA_ADELANTE; k <= ultimaPostura; k++)
    for (int j = 0; j < CANT_ACOPLE_MUNECA; j++)
      acopleMuneca.cambio[k][j] = munSumaPot[k][j] / munCant[k] - munSumaPot[POSTURA_CENTRO][j] / munCant[POSTURA_CENTRO];
  acopleMunecaOk = true;
  memoria.putBytes("acopleMun", &acopleMuneca, sizeof(acopleMuneca));
  memoria.putBool("acopleMunOk", true);
  imprimirCalibracion();
  imprimirEncabezado();
}

void avanzarCalibracionMuneca() {
  if (munecaPasoAPaso) {
    if (!munTomando || millis() - munTomaInicio < MUN_TOMA_MS) return;
    munTomando = false;
  } else if (millis() - calInicio < FASES_MUNECA[faseMuneca].duracionMs) return;
  if (++faseMuneca >= fasesMuneca()) { terminarCalibracionMuneca(); return; }
  calInicio = millis();
  avisarFaseMuneca();
}

// =====================================================
// BOTONES DEL GUANTE
// =====================================================
// El guante manda en cada paquete el estado de sus botones:
//   paradaEmergencia: los servos se quedan donde estan hasta que se suelte
//   home: igual que h (HOME y quieta ahi), hasta que se vuelva a apretar.
//         Con falla de tension, apretarlo tambien rearma (como h)
//   pedidosCal: cuando cambia, calibracion guiada (igual que c)
void revisarBotonesGuante(const PaqueteGuante &p) {
  if ((bool)p.paradaEmergencia != paradaEmergencia) {
    paradaEmergencia = p.paradaEmergencia;
    consola.println(paradaEmergencia ? ">>> PARADA DE EMERGENCIA: servos quietos en la posicion actual (soltar el boton del guante para seguir)"
                                    : ">>> PARADA DE EMERGENCIA liberada");
  }

  if ((bool)p.home != homeBoton) {
    homeBoton = p.home;
    // Con falla de tension, el boton tambien rearma (igual que h: solo con mas
    // de TENSION_RECUPERADA). Despues sigue su logica normal, asi la mano queda
    // como indica el LED HOME del guante: prendido -> en HOME, apagado -> sigue al guante
    if (fallaTension) {
      if (paradaEmergencia)
        consola.println(">>> TENSION: no se rearma con la PARADA DE EMERGENCIA activa (soltarla y apretar HOME otra vez)");
      else if (bateriaGuanteBaja)
        consola.println(">>> TENSION: no se rearma con la BATERIA DEL GUANTE BAJA");
      else if (rearmarTension())
        homeManual = false;
    }
    if (homeBoton) {
      consola.println(p.modoCamara ? ">>> HOME (boton del guante): la mano va a HOME y se queda ahi (apretarlo otra vez para seguir a la camara)"
                                   : ">>> HOME (boton del guante): la mano va a HOME y se queda ahi (apretarlo otra vez para seguir al guante)");
      enHome = true;
      tEnHome = 0;
    } else if (p.modoCamara) {
      consola.println(homeManual ? ">>> HOME (boton del guante): liberado (sigue en HOME por el comando h)"
                                 : ">>> HOME (boton del guante): liberado, vuelve a seguir a la camara");
    } else if (CERO_CON_HOME && hayDatos && calEstado == CAL_NO && !calibrandoInicio) {
      consola.println(">>> HOME (boton del guante): toma el cero y vuelve a seguir al guante");
      iniciarCero();
    } else {
      consola.println(">>> HOME (boton del guante): vuelve a seguir al guante");
    }
  }

  // Calibracion: el primer paquete (o el primero despues de reiniciar el guante)
  // solo toma el valor del contador
  if (ultimoPedidoCal >= 0 && p.pedidosCal != ultimoPedidoCal) {
    if (p.modoCamara) {
      consola.println(">>> Boton de calibracion ignorado: en modo camara no se calibra el guante");
    } else if (calEstado == CAL_NO) {
      consola.println(">>> CALIBRACION pedida con el boton del guante");
      iniciarCalibracionGuiada(true);   // dedos + muneca
    } else {
      consola.println(">>> Boton de calibracion ignorado: ya hay una calibracion en curso");
    }
  }
  ultimoPedidoCal = p.pedidosCal;
}

// Registra al guante como destino del paquete de vuelta (se hace con el
// primer paquete: asi no hace falta escribir su MAC aca)
void registrarGuante(const uint8_t *mac) {
  static bool avisoError = false;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = CANAL_ESPNOW;
  peer.encrypt = false;
  esp_err_t e = esp_now_add_peer(&peer);
  if (e == ESP_OK || e == ESP_ERR_ESPNOW_EXIST) {
    memcpy(macGuante, mac, 6);
    guanteRegistrado = true;
    consola.printf(">>> Guante: %02X:%02X:%02X:%02X:%02X:%02X (le avisa cuando calibra, para su LED)\n",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  } else if (!avisoError) {
    avisoError = true;
    consola.printf(">>> ERROR: no se pudo registrar al guante para responderle (%d): su LED de calibracion no va a andar\n", e);
  }
}

// Que tiene que mostrar el LED de calibracion del guante en la fase actual
uint8_t patronLedCal() {
  switch (calEstado) {
    case CAL_ABIERTA: return LED_CAL_QUIETA;
    case CAL_CERRADA: return LED_CAL_MOVER;
    case CAL_SEPARAR: return LED_CAL_SEPARAR;
    case CAL_MUNECA:
      return FASES_MUNECA[faseMuneca].postura == POSTURA_CENTRO ? LED_CAL_QUIETA : LED_CAL_MOVER;
    default: return LED_CAL_NO;
  }
}

// Paquete de vuelta: cada PERIODO_ESTADO_MS y en cuanto cambia la fase de la calibracion
#define PERIODO_ESTADO_MS 100
void enviarEstadoAlGuante() {
  static uint32_t tEnvio = 0;
  static uint8_t patronAntes = LED_CAL_NO;
  if (!guanteRegistrado || sinSenalAvisado) return;   // guante apagado: no hay a quien mandarle
  uint8_t patron = patronLedCal();
  uint32_t ahora = millis();
  if (patron == patronAntes && ahora - tEnvio < PERIODO_ESTADO_MS) return;
  patronAntes = patron;
  tEnvio = ahora;
  PaqueteMano m = {TIPO_MANO, (uint8_t)(calEstado != CAL_NO), patron};
  esp_now_send(macGuante, (uint8_t *)&m, sizeof(m));
}

// =====================================================
// PAGINA WEB DEL GUANTE (ver PaqueteManoEstado, PaqueteComando y PaqueteTexto en paquete.h)
// =====================================================
#define PERIODO_ESTADO_WEB_MS 500   // cada cuanto se manda PaqueteManoEstado
#define PERIODO_ESTADO_CAL_MS 200   // lo mismo mientras calibra (la cuenta regresiva de la pagina)
#define TEXTOS_POR_VUELTA     3     // lineas de la consola mandadas como maximo en cada loop()

uint8_t estadoTensionWeb() {
  if (servosApagados) return TENSION_CORTE;
  if (fallaTension) return TENSION_FALLA;
  if (!divisorConectado) return TENSION_SIN_MEDIR;
  return avisoTension ? TENSION_BAJA : TENSION_OK;
}

uint8_t modoManoWeb() {
  if (paradaEmergencia) return MODO_PARADA;
  if (calEstado != CAL_NO) return MODO_CALIBRANDO;
  if (modoCamara) {
    if (fallaTension) return MODO_FALLA_TENSION;
    if (sueltosCamara) return MODO_CAMARA_SUELTOS;
    if (homeBoton) return MODO_HOME_BOTON;
    if (homeManual) return MODO_HOME_MANUAL;
    return camEstado == CAM_ACTIVO ? MODO_CAMARA : MODO_CAMARA_ESPERANDO;
  }
  if (!enHome) return MODO_SIGUIENDO;
  if (fallaTension) return MODO_FALLA_TENSION;
  if (bateriaGuanteBaja) return MODO_BATERIA_GUANTE;
  if (esperandoCero) return MODO_ESPERANDO_CERO;
  if (homeBoton) return MODO_HOME_BOTON;
  if (homeManual) return MODO_HOME_MANUAL;
  return MODO_HOME;
}

// Paso de la calibracion para la pagina: que hacer, cuanto dura y cuanto falta
void pasoCalibracionWeb(PaqueteManoEstado &e) {
  e.calPaso = e.calPasos = e.calIndicacion = 0;
  e.calRestante_ds = e.calDuracion_ds = 0;
  if (calEstado == CAL_NO) return;
  uint32_t duracion, transcurrido = millis() - calInicio;
  bool esperaN = false;
  if (calEstado == CAL_MUNECA) {
    const FaseMuneca &f = FASES_MUNECA[faseMuneca];
    e.calPaso = calPasoBase + faseMuneca + 1;
    e.calIndicacion = f.postura == POSTURA_ADELANTE ? CAL_IND_MUN_ADELANTE
                    : f.postura == POSTURA_MENIQUE  ? CAL_IND_MUN_MENIQUE
                    : f.postura == POSTURA_PULGAR   ? CAL_IND_MUN_PULGAR
                    : faseMuneca == 0               ? CAL_IND_MUN_CENTRO : CAL_IND_MUN_VOLVER;
    duracion = f.duracionMs;
    if (munecaPasoAPaso) {   // mp: espera n; despues toma la postura MUN_TOMA_MS
      duracion = MUN_TOMA_MS;
      esperaN = !munTomando;
      transcurrido = millis() - munTomaInicio;
    }
  } else {
    e.calPaso = calEstado == CAL_ABIERTA ? 1 : calEstado == CAL_CERRADA ? 2 : 3;
    e.calIndicacion = calEstado == CAL_ABIERTA ? CAL_IND_ABIERTA
                    : calEstado == CAL_SEPARAR ? CAL_IND_SEPARAR
                    : calCompleta ? CAL_IND_CERRAR : CAL_IND_CERRAR_MUNECA;
    duracion = calEstado == CAL_ABIERTA ? CAL_ABIERTA_MS
             : calEstado == CAL_SEPARAR ? CAL_SEPARAR_MS
             : calCompleta ? CAL_CERRADA_COMPLETA_MS : CAL_CERRADA_MS;
  }
  e.calPasos = calPasosTotal;
  e.calDuracion_ds = duracion / 100;
  e.calRestante_ds = esperaN ? CAL_ESPERA_N : (transcurrido >= duracion ? 0 : (duracion - transcurrido + 99) / 100);
}

void enviarEstadoWeb() {
  static uint32_t tEnvio = 0;
  static uint8_t pasoAntes = 0;
  static bool camaraAntes = false;
  if (!guanteRegistrado || sinSenalAvisado) return;
  uint32_t ahora = millis();
  PaqueteManoEstado e;
  pasoCalibracionWeb(e);
  // Cambio de paso o de modo: se avisa en el momento (la pagina cambia enseguida)
  uint32_t periodo = calEstado != CAL_NO ? PERIODO_ESTADO_CAL_MS : PERIODO_ESTADO_WEB_MS;
  if (e.calPaso == pasoAntes && modoCamara == camaraAntes && ahora - tEnvio < periodo) return;
  pasoAntes = e.calPaso;
  camaraAntes = modoCamara;
  e.modoCamara = modoCamara;
  tEnvio = ahora;
  e.tipo = TIPO_MANO_ESTADO;
  e.tension_mV = (uint16_t)constrain(lroundf(tension * 1000), 0, 65535);
  e.estadoTension = estadoTensionWeb();
  e.modo = modoManoWeb();
  e.recibidos = recibidos;
  e.perdidos = perdidos;
  esp_now_send(macGuante, (uint8_t *)&e, sizeof(e));
}

// Mensajes de la consola -> guante (solo hasta el 0 de cada linea)
void enviarTextosAlGuante() {
  if (!guanteRegistrado || sinSenalAvisado) {   // sin guante: no hay a quien mandarselos
    consola.descartar();
    return;
  }
  for (int k = 0; k < TEXTOS_POR_VUELTA; k++) {
    const char *linea = consola.proxima();
    if (!linea) return;
    PaqueteTexto t;
    t.tipo = TIPO_TEXTO;
    strlcpy(t.texto, linea, sizeof(t.texto));
    if (esp_now_send(macGuante, (uint8_t *)&t, 1 + strlen(t.texto) + 1) != ESP_OK) return;   // cola llena: en la proxima vuelta
    consola.mandada();
  }
}

// =====================================================
// RECEPCION
// =====================================================
// =====================================================
// RECENTRADO AUTOMATICO DE LA MUNECA (2026-12-07)
// =====================================================
// Los flex de la muneca se corren solos despues de doblarse (~1 ohm/s, minutos) y los costados
// cambian poco (~110 ohm): con la muneca quieta la mano se iba sola hacia el pulgar. Mientras la
// muneca esta cerca del centro (y el pulgar no muy abierto), el centro sigue despacio a los flex
// (constante RECENTRADO_TAU_MS). Doblada de verdad no se toca. Se apaga junto con e0.
#define RECENTRADO_TAU_MS   15000.0f
#define RECENTRADO_F        0.20f    // adelante: hasta este 20% del recorrido se recentra
#define RECENTRADO_S        0.45f    // costado
#define RECENTRADO_PULGAR   0.30f    // con el pulgar abierto mas que esto no se recentra
uint32_t tRecentrado = 0;

void recentrarMunecaAuto(const float r[3], float bpul) {
  uint32_t ahora = millis();
  uint32_t dt = tRecentrado ? ahora - tRecentrado : 0;
  tRecentrado = ahora;
  if (!munecaCalibrada || !autoCeroActivo() || dt == 0 || dt > 500) return;
  const int ip = CANAL_APERTURA_PULGAR;
  float sentido = (float)rDoblado[ip] - (float)rPlano[ip];
  if (sentido != 0 && desvioAperturaPulgar(bpul) / sentido > RECENTRADO_PULGAR) return;
  float x[3], f, sl;
  for (int k = 0; k < 3; k++) x[k] = r[k] - muneca.centro[k];
  posturaMuneca(x, f, sl);
  float tau = RECENTRADO_TAU_MS;
  if (munecaExclusiva) {
    // Solo en LIBRE ya asentada y sin empezar un costado (ver EJE EXCLUSIVO)
    if (ejeMuneca != EJE_LIBRE || ejeAsentando || ejeConfirmando || fabsf(sl) > EXCL_S_ENTRADA) return;
    tau = RECENTRADO_TAU_EXCL_MS;
  }
  if (fabsf(f) > RECENTRADO_F || fabsf(sl) > RECENTRADO_S || flexMunecaRaro(r)) return;
  float a = dt / tau;
  for (int k = 0; k < 3; k++)
    muneca.centro[k] += (munecaExclusiva && k == M6 && x[k] < 0 ? dt / EXCL_TAU_BAJAR_6_MS : a) * x[k];
  limitarCentroMuneca();
}

// Cambio de modo con los botones GUANTE / CAMARA de la pagina
void entrarModoCamara() {
  modoCamara = true;
  // (el guante no deja cambiar de modo calibrando; esto es por si se calibraba con c o m del monitor)
  if (calEstado != CAL_NO || acopleToma) {
    calEstado = CAL_NO;
    calCompleta = false;
    acopleToma = 0;
    consola.println(">>> Calibracion cancelada: se paso a modo camara");
  }
  enHome = true;   // el lado del guante queda en HOME (para cuando se vuelva al modo guante)
  tEnHome = 0;
  camIrAHome();    // desde donde esta la mano, despacio, hasta que lleguen cuadros de la PC
  camTUltimoCuadro = millis();
  consola.println(">>> MODO CAMARA: la mano deja de seguir al guante y sigue a la camara de la PC (por USB)."
                 " Mientras no lleguen cuadros espera en HOME");
}

void salirModoCamara() {
  modoCamara = false;
  camEstado = CAM_HOME;
  if (sueltosCamara) {   // X de la PC: se vuelven a prender, de a uno en HOME
    sueltosCamara = false;
    if (!servosApagados) escribirTodosEnHomeDeAUno();
  }
  enHome = true;   // vuelve a HOME despacio y despues sigue al guante (actualizarHome)
  tEnHome = 0;
  consola.println(">>> MODO GUANTE: la mano va a HOME y vuelve a seguir al guante (los cuadros de la camara se ignoran)");
}

void procesar(const Recepcion &r) {
  const PaqueteGuante &p = r.datos;

  // El transmisor se reinicio: contadores a cero
  if (ultimoSeq != 0 && p.seq < ultimoSeq) {
    consola.println(">>> Transmisor reiniciado: contadores a cero");
    recibidos = perdidos = ultimoSeq = 0;
    ultimoPedidoCal = -1;   // el contador de calibracion del guante tambien arranca de cero
    // El guante arranca en modo guante: no es un cambio pedido. La mano sigue en su modo y el
    // guante lo adopta (PaqueteManoEstado)
    ultimoModoGuante = p.modoCamara;
    // El boton HOME del guante arranca suelto: no es un HOME -> HOME (no se toma el cero con las
    // primeras lecturas del guante). Si la mano estaba en HOME, se queda esperando el cero.
    if (homeBoton && !p.home) {
      homeBoton = false;
      if (CERO_CON_HOME) {
        esperandoCero = true;
        consola.println(">>> El guante se reinicio con la mano en HOME: sigue en HOME hasta tomar el cero (HOME -> HOME)");
      }
    }
  }
  if (p.seq == ultimoSeq) return;                       // duplicado
  if (ultimoSeq != 0 && p.seq > ultimoSeq + 1) perdidos += p.seq - ultimoSeq - 1;
  ultimoSeq = p.seq;
  recibidos++;
  tUltimoRx = r.t_rx_ms;
  hayDatos = true;

  if (sinSenalAvisado) {
    consola.println(">>> Senal recuperada");
    sinSenalAvisado = false;
  }
  if (!guanteRegistrado) registrarGuante(r.mac);

  // Modo camara elegido en este monitor (cam): el guante no manda nada. Solo se avisa (una vez
  // por cambio) si desde el guante o la pagina se pide algo que se ignora.
  if (camaraIndependiente) {
    static uint8_t paradaAntes = 0, homeAntes = 0;
    if (p.paradaEmergencia && !paradaAntes)
      consola.println(">>> PARADA del guante IGNORADA: el modo camara se eligio en el monitor de la mano"
                     " (para frenar: X o H en la PC; guante = volver a depender del guante)");
    if (p.home && !homeAntes)
      consola.println(">>> HOME del guante IGNORADO: el modo camara se eligio en el monitor de la mano (h aca o H en la PC)");
    if (ultimoModoGuante >= 0 && p.modoCamara != ultimoModoGuante && !p.modoCamara)
      consola.println(">>> Cambio de modo de la pagina IGNORADO: el modo camara se eligio en el monitor de la mano"
                     " (escribir guante ahi para volver)");
    paradaAntes = p.paradaEmergencia;
    homeAntes = p.home;
    ultimoModoGuante = p.modoCamara;
    return;
  }
  revisarBotonesGuante(p);

  // Bateria del guante: baja -> HOME y bloqueo; cargada -> actualizarHome() la libera
  bateriaGuante_mV = p.bateria_mV;
  if (p.estadoCarga != cargaGuante) {
    cargaGuante = p.estadoCarga;
    consola.printf(">>> GUANTE: %s (%.2f V)\n",
                  cargaGuante == CARGA_CARGANDO ? "bateria CARGANDO"
                  : cargaGuante == CARGA_LLENA  ? "bateria LLENA (cargador enchufado)"
                                                : "cargador desenchufado",
                  p.bateria_mV / 1000.0);
  }
  if (p.bateriaBaja && !bateriaGuanteBaja) {
    bateriaGuanteBaja = true;
    irAHome(false);
    if (p.modoCamara)
      consola.printf(">>> BATERIA DEL GUANTE BAJA (%.2f V): en modo camara la mano sigue a la camara; en modo guante"
                    " queda en HOME hasta cargar el guante\n", p.bateria_mV / 1000.0);
    else
      consola.printf(">>> BATERIA DEL GUANTE BAJA (%.2f V): la mano va a HOME y queda bloqueada hasta cargar el guante\n",
                    p.bateria_mV / 1000.0);
  } else if (!p.bateriaBaja && bateriaGuanteBaja) {
    bateriaGuanteBaja = false;
    consola.printf(">>> BATERIA DEL GUANTE CARGADA (%.2f V): la mano vuelve a seguir al guante\n",
                  p.bateria_mV / 1000.0);
  }

  // MODO CAMARA (elegido en la pagina del guante o con cam / guante en este monitor): la mano no
  // sigue a los sensores del guante sino a la PC (ver MODO CAMARA); la parada y HOME del guante
  // siguen andando. Se hace caso al guante cuando CAMBIA lo que manda (o con su primer paquete):
  // si el modo se eligio aca, el guante lo adopta al recibir PaqueteManoEstado y no lo pisa.
  if (ultimoModoGuante < 0 || p.modoCamara != ultimoModoGuante) {
    ultimoModoGuante = p.modoCamara;
    if ((bool)p.modoCamara != modoCamara) {
      if (p.modoCamara) entrarModoCamara();
      else salirModoCamara();
    }
  }
  if (modoCamara) return;

  float valor[CANT_CANALES];
  for (int i = 0; i < CANT_CANALES; i++) {
    valor[i] = valorCanal(p, i);
    ultimaR[i] = valor[i];
    rFiltrada[i] = rFiltrada[i] < 0 ? valor[i] : rFiltrada[i] + ALPHA * (valor[i] - rFiltrada[i]);
    float escalon = SERVOS[i].tipoSensor == SENSOR_FLEX ? escalonFlex(rFiltrada[i]) : ESCALON_POT;
    rEstable[i] = aplicarHisteresis(rEstable[i], rFiltrada[i], HISTERESIS_ESCALONES * escalon);
  }
  float rMuneca[3];
  for (int k = 0; k < 3; k++) {
    rMuneca[k] = lecturaFlex(p.resistencia[FLEX_MUNECA[k]]);
    rFiltradaMuneca[k] = rFiltradaMuneca[k] < 0 ? rMuneca[k]
                                                : rFiltradaMuneca[k] + ALPHA * (rMuneca[k] - rFiltradaMuneca[k]);
    rEstableMuneca[k] = aplicarHisteresis(rEstableMuneca[k], rFiltradaMuneca[k],
                                          HISTERESIS_ESCALONES * escalonFlex(rFiltradaMuneca[k]));
  }

  // Toma del acople pulgar -> muneca (q1 / q2)
  if (acopleToma) {
    for (int k = 0; k < 3; k++) acopleSumaR[k] += rMuneca[k];
    acopleSumaB += valor[CANAL_APERTURA_PULGAR];
    acopleCant++;
  }

  // Calibracion del estirado con los primeros paquetes
  if (calibrandoInicio) {
    for (int i = 0; i < CANT_CANALES; i++) calSuma[i] += valor[i];
    for (int k = 0; k < 3; k++) calSumaMuneca[k] += rMuneca[k];
    if (++calCant >= (ceroEnCurso ? PAQUETES_CERO : PAQUETES_CALIBRACION)) terminarCalibracionInicio();
    return;
  }

  // Calibracion guiada: junta datos (los servos siguen moviendose).
  // Cerrar la mano tambien mueve los potenciometros de la base, por eso la
  // apertura lateral se mide aparte (fase SEPARAR) y no mientras se cierra.
  if (calEstado == CAL_ABIERTA) {
    for (int i = 0; i < CANT_CANALES; i++) calSuma[i] += valor[i];
    for (int k = 0; k < 3; k++) calSumaMuneca[k] += rMuneca[k];
    calCant++;
  } else if (calEstado == CAL_CERRADA || calEstado == CAL_SEPARAR) {
    for (int i = 0; i < CANT_CANALES; i++) {
      if (esPotBase(i) != (calEstado == CAL_SEPARAR)) continue;
      calMax[i] = max(calMax[i], rFiltrada[i]);
      calMin[i] = min(calMin[i], rFiltrada[i]);
    }
  } else if (calEstado == CAL_MUNECA) {
    juntarDatosMuneca(p);
  }

  // Objetivo de cada servo (se calcula siempre, aun en HOME, para que al
  // salir de HOME el servo vaya directo a donde esta el guante)
  // Los dos acoples se calculan juntos: el pulgar mueve los flex de la muneca y la muneca
  // mueve el pote del pulgar. 1a pasada con Bpul tal cual; despues Bpul sin lo que le
  // arrastra la muneca y 2a pasada.
  float rCorregida[3], fMun = 0, sMun = 0;
  float bpul = rEstable[CANAL_APERTURA_PULGAR];
  if (munecaCalibrada) {
    corregirAcoplePulgar(rEstableMuneca, rCorregida, bpul);
    posturaDesde(rCorregida, fMun, sMun);
    bpul -= arrastreMuneca(J_ACOPLE_BPUL, fMun, sMun);
    corregirAcoplePulgar(rEstableMuneca, rCorregida, bpul);
    posturaDesde(rCorregida, fMun, sMun);
    recentrarMunecaAuto(rCorregida, bpul);
  }
  for (int i = 0; i < CANT_CANALES; i++) {
    if (esMunecaCompensada(i)) continue;
    float v = rEstable[i] - arrastreMuneca(indiceAcopleMuneca(i), fMun, sMun);
    v = corregirDeriva(i, v);
    fijarObjetivo(i, calcularAngulo(i, v));
  }
  avanzarAutoCero();
  if (munecaCalibrada) {
    float a6, a7;
    calcularMuneca(rCorregida, a6, a7);
    fijarObjetivo(FLEX_MUNECA_ADELANTE, a6);
    fijarObjetivo(FLEX_MUNECA_LATERAL, a7);
  }

  // Modo ajuste (comando w): solo los potenciometros, para acomodarlos mirando
  // el numero. El potenciometro mide de 0 a ~26400 (3.3 V): con el dedo
  // ESTIRADO tiene que quedar lejos del tope para que al doblar no lo alcance.
  if (modoAjuste && p.seq % HISTORIAL_CADA_N == 0 && calEstado == CAL_NO) {
    consola.print("AJUSTE |");
    for (int k = 0; k < CANT_POT; k++) {
      int16_t v = p.pot[k];
      const char *marca = v >= POT_TOPE ? "TOPE" : v >= POT_CERCA_TOPE ? "alto" : v <= POT_PISO ? "PISO" : "ok";
      consola.printf(" %s%s %5d %-4s |", k < POT_ARRIBA ? "B" : "A",
                    (const char *[]){"pul", "ind", "med", "anu", "men"}[k % 5], v, marca);
    }
    consola.println();
    return;
  }

  if (p.seq % HISTORIAL_CADA_N == 0 && calEstado == CAL_NO) {
    if (p.seq % (HISTORIAL_CADA_N * 40) == 0) imprimirEncabezado();
    consola.printf("RECIBIDO %8.2f s  #%6lu |", r.t_rx_ms / 1000.0, (unsigned long)p.seq);
    for (int i = 0; i < CANT_CANALES; i++) {
      consola.printf(" %5ld", lroundf(valor[i]));
      if (i == FLEX_MUNECA_LATERAL) consola.printf(" %5ld", lroundf(rMuneca[M8]));   // flex 8
    }
    consola.print(" |");
    for (int i = 0; i < CANT_CANALES; i++) consola.printf(" %3d", (int)lroundf(anguloServo[i]));
    consola.printf("      | %6lu", (unsigned long)perdidos);
    if (divisorConectado) consola.printf(" | %4.2f V", tension);
    if (bateriaGuante_mV) consola.printf(" | guante %4.2f V%s%s", bateriaGuante_mV / 1000.0,
                                        bateriaGuanteBaja ? " BAJA" : "", textoCargaGuante());
    if (paradaEmergencia) consola.print(" | PARADA");
    if (homeBoton || homeManual) consola.print(" | HOME");
    if (munecaCalibrada && munecaExclusiva) consola.printf(" | muneca %s", textoEje());
    consola.println();
  }
}

// Comando iN: da vuelta el sentido de un potenciometro (el doblado pasa al otro lado del
// estirado, con el mismo recorrido). Para cuando el dedo del robot se mueve al reves que el
// del guante. Solo cambia ESE canal en la memoria (no guarda los estirados re-tomados al
// arrancar de los demas). Si del otro lado no hay recorrido (el potenciometro esta casi en
// su tope con el dedo estirado), el canal queda quieto hasta acomodar el potenciometro.
uint32_t espejo(uint32_t plano, uint32_t doblado) {
  int32_t v = 2 * (int32_t)plano - (int32_t)doblado;
  return (uint32_t)constrain(v, (int32_t)POT_PISO, (int32_t)POT_TOPE);
}

void invertirSentido(int i) {
  const ServoDedo &s = SERVOS[i];
  if (s.tipoSensor != SENSOR_POT) { consola.printf(">>> Canal %d (%s) no es un potenciometro\n", i + 1, s.etiqueta); return; }
  if (rPlano[i] == rDoblado[i]) { consola.printf(">>> Canal %d (%s) sin calibrar: no hay sentido para dar vuelta\n", i + 1, s.etiqueta); return; }
  uint32_t antes = rDoblado[i];
  rDoblado[i] = espejo(rPlano[i], rDoblado[i]);
  uint32_t rango = rDoblado[i] > rPlano[i] ? rDoblado[i] - rPlano[i] : rPlano[i] - rDoblado[i];
  bool sinRecorrido = rango < RANGO_MINIMO_POT;
  if (sinRecorrido) rDoblado[i] = rPlano[i];   // quieto en estirado

  // En la memoria: solo este canal
  uint32_t p[CANT_CANALES], d[CANT_CANALES];
  int np = cargarArreglo("rPlano", p), nd = cargarArreglo("rDoblado", d);
  if (np > i && nd > i) {
    d[i] = sinRecorrido ? p[i] : espejo(p[i], d[i]);
    memoria.putBytes("rDoblado", d, nd * sizeof(uint32_t));
  } else {
    guardarCalibracion();
  }

  consola.printf(">>> Canal %d (%s): sentido invertido. Estirado %lu, doblado %lu -> %lu\n", i + 1, s.etiqueta,
                (unsigned long)rPlano[i], (unsigned long)antes, (unsigned long)rDoblado[i]);
  if (sinRecorrido)
    consola.printf(">>> ATENCION: con el dedo estirado el potenciometro esta en %lu, casi en su tope (%d): hacia el otro"
                  " lado no tiene recorrido. El servo queda QUIETO. Girar el potenciometro (modo w) para que estirado quede"
                  " entre 16000 y 21000 y calibrar con p%d (estirado) y d%d (doblado)\n",
                  (unsigned long)rPlano[i], POT_TOPE, i + 1, i + 1);
}

// Comando v: muestra la tension; "v 5.12" corrige la medicion con lo que marca
// el tester en la bornera V+ del PCA9685 (se guarda en la memoria)
void comandoTension(const char *args) {
  float real = atof(args);
  if (real > 0) {
    float medida = 0;
    for (int k = 0; k < 20; k++) { medida += leerTension(); delay(2); }
    medida /= 20;
    if (medida < TENSION_SIN_DIVISOR) { consola.println(">>> TENSION: no se detecta el divisor"); return; }
    factorTension *= real / medida;
    memoria.putFloat("factorV", factorTension);
    tension = real;
    consola.printf(">>> TENSION: corregida (factor %.3f) y guardada\n", factorTension);
  }
  consola.printf(">>> TENSION servos: %.2f V | aviso < %.1f | critica < %.1f (HOME) | corte < %.1f (servos sueltos)\n",
                tension, TENSION_AVISO, TENSION_CRITICA, TENSION_CORTE);
  consola.printf(">>> Proteccion: %s%s%s\n", !PROTECCION_TENSION ? "DESACTIVADA (PROTECCION_TENSION = false, solo se mide)"
                                          : divisorConectado ? "ACTIVA" : "DESACTIVADA (sin divisor)",
                fallaTension ? " | EN FALLA (h para rearmar)" : "", servosApagados ? " | SERVOS APAGADOS" : "");
}

// =====================================================
// COMANDOS
// =====================================================
void ejecutarComando(char *linea) {
  char c = tolower(linea[0]);
  if (c == 'v' && tolower(linea[1]) == 'c') {   // vc 200: velocidad siguiendo a la camara
    float vel = atof(linea + 2);
    if (vel > 0) camVelocidad = constrain(vel, CAM_VELOCIDAD_MIN, CAM_VELOCIDAD_MAX);
    consola.printf(">>> MODO CAMARA: velocidad maxima %.0f grados/s (vc %.0f a %.0f para cambiarla)\n",
                  camVelocidad, CAM_VELOCIDAD_MIN, CAM_VELOCIDAD_MAX);
    return;
  }
  if (c == 'v') { comandoTension(linea + 1); return; }
  if (modoCamara) {
    // Sin datos del guante no se puede calibrar, y t moveria los servos por su cuenta
    if (c && strchr("cmnpdzoqt", c)) {
      consola.println(">>> En MODO CAMARA no se calibra ni se prueban servos: elegir GUANTE en la pagina del guante");
      return;
    }
    if (c == 'h') { comandoHCamara(); return; }
  }
  if (c == 'g') {
    // g = ver | g13 1.6 = canal 13 con ganancia 1.6 (1 = sin ganancia)
    int canal;
    float g;
    if (sscanf(linea + 1, "%d %f", &canal, &g) == 2) {
      if (canal < 1 || canal > CANT_CANALES || g < 1.0f || g > GANANCIA_MAXIMA) {
        consola.printf(">>> Uso: g13 1.6  (canal 1 a %d, ganancia 1 a %.0f)\n", CANT_CANALES, GANANCIA_MAXIMA);
        return;
      }
      ganancia[canal - 1] = g;
      memoria.putBytes(NVS_GANANCIA, ganancia, sizeof(ganancia));
      consola.printf(">>> Canal %d (%s): ganancia x%.2f guardada\n", canal, SERVOS[canal - 1].etiqueta, g);
    }
    imprimirGanancia();
    return;
  }
  if (c == 'k') {
    float k;
    if (sscanf(linea + 1, "%f", &k) == 1) {
      if (k < 0 || k > K_PULGAR_MAXIMO) { consola.printf(">>> K entre 0 y %.1f\n", K_PULGAR_MAXIMO); return; }
      kPulgar = k;
      memoria.putFloat("kPulgar2", kPulgar);
      escribirServo(CANAL_NUDILLO_PULGAR, anguloServo[CANAL_NUDILLO_PULGAR]);
      consola.println(">>> K cambiado y guardado");
    }
    imprimirCompensacionPulgar();
    return;
  }
  if (c == 'u') {   // acople muneca -> abducciones
    if (linea[1] == '0') {
      acopleMunecaOk = false;
      memoria.putBool("acopleMunOk", false);
    }
    imprimirAcopleMuneca();
    return;
  }
  if (c == 'q') {   // acople pulgar -> muneca
    char op = linea[1];
    if (op == '1' || op == '2') {
      if (!hayDatos) { consola.println(">>> Sin datos del guante"); return; }
      for (int k = 0; k < 3; k++) acopleSumaR[k] = 0;
      acopleSumaB = 0;
      acopleCant = 0;
      acopleTomaInicio = millis();
      acopleToma = op - '0';
      consola.printf(">>> ACOPLE PULGAR: tomando %s (quieta %d s)...\n", op == '1' ? "pulgar junto" : "pulgar abierto",
                    ACOPLE_TOMA_MS / 1000);
    } else if (op == '0') {
      acoplePulgarOk = false;
      memoria.putBool("acoplePulOk", false);
      imprimirAcoplePulgar();
    } else {
      imprimirAcoplePulgar();
    }
    return;
  }
  int n = atoi(linea + 1);             // numero de flex (1 a 7), 0 = todos
  if (n < 0 || n > CANT_CANALES) { consola.println(">>> Numero de canal invalido (1 a 16)"); return; }
  int desde = n ? n - 1 : 0, hasta = n ? n : CANT_CANALES;

  if (c == 'p' || c == 'd') {
    if (!hayDatos) { consola.println(">>> Sin datos del guante"); return; }
    bool centrarMuneca = false;
    for (int i = desde; i < hasta; i++) {
      if (esMunecaCompensada(i)) {
        // Muneca compensada: p toma el centro de los 3 flex, el doblado se calibra con m
        if (c == 'p') centrarMuneca = true;
        else if (n) consola.printf(">>> Flex %d (muneca): el doblado se calibra con el comando m\n", i + 1);
        continue;
      }
      (c == 'p' ? rPlano : rDoblado)[i] = (uint32_t)rFiltrada[i];
      if (esBidireccional(i) && !otroLadoValido(i)) rOtroLado[i] = otroLadoInicial(rPlano[i]);
    }
    if (centrarMuneca) {
      for (int k = 0; k < 3; k++) muneca.centro[k] = rFiltradaMuneca[k];
      guardarMuneca();
    }
    guardarCalibracion();
    imprimirCalibracion();
  } else if (c == 'i' && n) {
    invertirSentido(n - 1);
  } else if (c == 'z') {
    // HOME DEL GUANTE: la postura actual del guante pasa a ser la que corresponde al HOME de
    // la mano. Corre el estirado de cada canal (y el centro de la muneca) SIN cambiar cuanto
    // recorre al doblarse (a diferencia de p, que deja el doblado viejo y puede invertir el sentido)
    if (!hayDatos || calibrandoInicio) { consola.println(">>> Sin datos del guante"); return; }
    for (int i = desde; i < hasta; i++) {
      if (esMunecaCompensada(i)) continue;   // la muneca se centra abajo con los 3 flex
      uint32_t actual = (uint32_t)lroundf(rFiltrada[i]);
      consola.printf(">>>   canal %2d %-5s estirado %6lu -> %6lu\n", i + 1, SERVOS[i].etiqueta,
                    (unsigned long)rPlano[i], (unsigned long)actual);
      moverCentro(i, actual);
      if (esBidireccional(i) && !otroLadoValido(i)) rOtroLado[i] = otroLadoInicial(rPlano[i]);
    }
    int raroZ = munecaCalibrada ? flexMunecaRaro(rFiltradaMuneca) : 0;
    if (raroZ)
      consola.printf(">>>   FLEX %d con lectura imposible (%.0f): el centro de la muneca NO se cambia\n", raroZ,
                    rFiltradaMuneca[raroZ - 6]);
    if (munecaCalibrada && !raroZ && (n == 0 || n - 1 == FLEX_MUNECA_ADELANTE || n - 1 == FLEX_MUNECA_LATERAL)) {
      consola.printf(">>>   muneca centro R6/R7/R8 %.0f/%.0f/%.0f -> %.0f/%.0f/%.0f\n", muneca.centro[M6],
                    muneca.centro[M7], muneca.centro[M8], rFiltradaMuneca[M6], rFiltradaMuneca[M7], rFiltradaMuneca[M8]);
      for (int k = 0; k < 3; k++) muneca.centro[k] = rFiltradaMuneca[k];
      guardarMuneca();
    }
    guardarCalibracion();
    consola.println(">>> HOME DEL GUANTE tomado y guardado: con el guante en esta postura la mano queda en HOME");
    imprimirCalibracion();
  } else if (c == 'o') {
    if (!hayDatos) { consola.println(">>> Sin datos del guante"); return; }
    for (int i = desde; i < hasta; i++) {
      if (!esBidireccional(i)) {
        if (n) consola.printf(">>> Canal %d no es bidireccional\n", i + 1);
        continue;
      }
      if (esMunecaCompensada(i)) {
        consola.printf(">>> Flex %d (muneca): el otro lado se calibra con el comando m\n", i + 1);
        continue;
      }
      rOtroLado[i] = (uint32_t)rFiltrada[i];
      if (!otroLadoValido(i))
        consola.printf(">>> Flex %d: el otro lado tiene que quedar al menos %d ohm por debajo del centro (%lu)\n",
                      i + 1, RANGO_MINIMO_OTRO_LADO, (unsigned long)rPlano[i]);
    }
    guardarCalibracion();
    imprimirCalibracion();
  } else if (c == 'c') {
    iniciarCalibracionGuiada();
  } else if (c == 'h') {
    if (paradaEmergencia) {
      consola.println(">>> PARADA DE EMERGENCIA activa: la mano no se mueve (soltar el boton del guante)");
    } else if (bateriaGuanteBaja) {
      consola.printf(">>> BATERIA DEL GUANTE BAJA (%.2f V): cargar el guante para volver a mover la mano\n",
                    bateriaGuante_mV / 1000.0);
    } else if (fallaTension) {
      // Rearme despues de una falla de tension: vuelve a seguir al guante
      if (rearmarTension()) homeManual = false;
    } else if (esperandoCero && !homeManual) {
      esperandoCero = false;
      consola.println(">>> Sigue al guante con el cero guardado (sin tomar el cero con HOME)");
    } else if (homeManual) {
      homeManual = false;   // actualizarHome() devuelve el control al guante
      consola.println(homeBoton ? ">>> HOME: sigue en HOME por el boton del guante (apretarlo para seguir al guante)"
                               : ">>> HOME: vuelve a seguir al guante");
    } else if (homeBoton) {
      consola.println(">>> HOME pedido con el boton del guante: apretarlo otra vez para seguir al guante");
    } else {
      irAHome(true);
    }
  } else if (c == 'm') {
    char op = tolower(linea[1]);
    iniciarCalibracionMuneca(op == 'p' || op == 'a', op == 'a');   // mp = paso a paso, ma = solo adelante
  } else if (c == 'y') {
    if (linea[1] == '0' || linea[1] == '1') {
      munecaModoComun = linea[1] == '1';
      memoria.putBool("modoComun", munecaModoComun);
    }
    consola.printf(">>> Muneca: %s (y0 = cuenta anterior, y1 = con corrimiento comun)\n",
                  munecaModoComun ? "con CORRIMIENTO COMUN de los 3 flex" : "cuenta ANTERIOR (sin corrimiento comun)");
  } else if (c == 'j') {
    if (linea[1] == '0' || linea[1] == '1') {
      munecaExclusiva = linea[1] == '1';
      memoria.putBool("munExcl", munecaExclusiva);
      reiniciarEjeMuneca();
    }
    imprimirEjeMuneca();
  } else if (c == 'e') {
    if (linea[1] == '0' || linea[1] == '1') {
      autoCero = linea[1] == '1';
      memoria.putBool("autoCero", autoCero);
      reiniciarAutoCero();
    }
    imprimirAutoCero();
  } else if (c == 'n') {
    tomarPosturaMuneca();
  } else if (c == 'x') {
    munecaCalibrada = false;   // vuelve a mover cada flex de la muneca por separado
    guardarMuneca();
    imprimirCalibracion();
  } else if (c == 's') {
    imprimirCalibracion();
    consola.printf(">>> Recibidos %lu  perdidos %lu  largo distinto %lu\n", (unsigned long)recibidos,
                  (unsigned long)perdidos, (unsigned long)largoDistinto);
    comandoTension("");
    if (bateriaGuante_mV)
      consola.printf(">>> BATERIA DEL GUANTE: %.2f V%s%s\n", bateriaGuante_mV / 1000.0, textoCargaGuante(),
                    bateriaGuanteBaja ? " | BAJA: mano bloqueada en HOME hasta cargar" : "");
    else
      consola.println(">>> BATERIA DEL GUANTE: el guante no la puede medir (o no llego ningun paquete)");
    int mode1 = leerRegistroPCA(PCA_MODE1), prescale = leerRegistroPCA(PCA_PRESCALE);
    if (mode1 < 0)
      consola.println(">>> PCA9685: NO RESPONDE por I2C: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND del PCA9685");
    else
      consola.printf(">>> PCA9685: responde por I2C (0x40) | MODE1 0x%02X%s | prescale %d (esperado %d) | se reinicio %lu veces\n",
                    mode1, mode1 & PCA_MODE1_SLEEP ? " DORMIDO" : mode1 & PCA_MODE1_EXTCLK ? " RELOJ EXTERNO" : "",
                    prescale, prescaleEsperado,
                    (unsigned long)reiniciosPCA);
  } else if (c == 't' && n) {
    if (paradaEmergencia) consola.println(">>> PARADA DE EMERGENCIA activa: no se prueban servos");
    else probarServo(n - 1);
  } else if (c == 'a' && n) {
    int plano, doblado, otro;
    int leidos = sscanf(linea + 1, "%*d %d %d %d", &plano, &doblado, &otro);
    if (leidos >= 2) {
      SERVOS[n - 1].anguloPlano = constrain(plano, 0, 180);
      SERVOS[n - 1].anguloDoblado = constrain(doblado, 0, 180);
      if (leidos == 3 && esBidireccional(n - 1)) SERVOS[n - 1].anguloOtroLado = constrain(otro, 0, 180);
      imprimirCalibracion();
    } else {
      consola.println(">>> Uso: a3 10 170  (servo 3: estirado 10 gr, doblado 170 gr)");
      consola.println(">>>      a7 100 120 76  (muneca lateral: centro 100, menique 120, pulgar 76)");
    }
  } else if (c == 'w') {
    modoAjuste = !modoAjuste;
    consola.println(modoAjuste ? ">>> MODO AJUSTE de potenciometros: con el dedo ESTIRADO dejar los de arriba (A...)"
                                " entre 16000 y 21000 y doblando que no lleguen a TOPE (w para salir)"
                              : ">>> Fin del modo ajuste");
  } else if (c == 'r') {
    recibidos = perdidos = largoDistinto = 0;
    consola.println(">>> Contadores reiniciados");
  }
}

// Comandos cam / guante del monitor de la mano.
//   cam    : MODO CAMARA INDEPENDIENTE: la mano no depende del guante ni de la pagina (se ignoran su
//            PARADA, su HOME y sus botones de modo; anda con el guante apagado). Se maneja desde la
//            PC (H = HOME, X = servos sueltos) y desde este monitor (h, guante).
//   guante : vuelve al MODO GUANTE (y la PARADA y el HOME del guante vuelven a valer)
// El guante adopta el modo de la mano (PaqueteManoEstado): la pagina muestra el modo real.
void comandoModo(bool camara) {
  if (camara) {
    if (camaraIndependiente) {
      consola.println(">>> Ya esta en MODO CAMARA independiente del guante (guante = volver al modo guante)");
      return;
    }
    camaraIndependiente = true;
    paradaEmergencia = false;   // lo que venia del guante deja de valer
    homeBoton = false;
    if (!modoCamara) entrarModoCamara();
    consola.println(">>> MODO CAMARA INDEPENDIENTE (elegido en el monitor de la mano): no depende del guante ni de la"
                   " pagina (se ignoran su PARADA, su HOME y sus botones de modo). Para frenar: X o H en la PC."
                   " guante = volver al modo guante");
    consola.println(">>> Cerrar este monitor y abrir el programa de la camara (los dos no pueden usar el puerto a la vez)");
  } else {
    if (!modoCamara) {
      consola.println(">>> Ya esta en MODO GUANTE (cam = pasar al modo camara)");
      return;
    }
    camaraIndependiente = false;   // la PARADA y el HOME del guante se vuelven a leer con su proximo paquete
    consola.println(">>> Modo elegido desde el monitor de la mano");
    salirModoCamara();
  }
}

// Una linea del USB: cuadro de la camara, 0 / X de la PC o comando del monitor
void procesarLineaSerie(char *linea) {
  while (*linea == ' ') linea++;
  if (!*linea) return;
  // Cuadro de la camara: "C " y 15 numeros (C MAYUSCULA y numeros: "c" sola sigue siendo la calibracion)
  if (linea[0] == 'C' && (linea[1] == ' ' || linea[1] == '-' || isdigit((unsigned char)linea[1]))) {
    if (!procesarCuadroCamara(linea)) camErrores++;
    return;
  }
  // Modo desde este monitor (igual que los botones GUANTE / CAMARA de la pagina)
  if (strcasecmp(linea, "cam") == 0 || strcasecmp(linea, "camara") == 0) { comandoModo(true); return; }
  if (strcasecmp(linea, "guante") == 0) { comandoModo(false); return; }
  if (strcmp(linea, "0") == 0) { comandoHomeCamara(); return; }       // tecla H de la PC
  if (strcmp(linea, "X") == 0) { comandoSueltosCamara(); return; }    // tecla X de la PC
  ejecutarComando(linea);
}

void leerComandos() {
  static char linea[200];   // un cuadro de la camara tiene ~90 caracteres
  static int largo = 0;
  static bool desbordada = false;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (desbordada) camErrores++;   // linea demasiado larga: se descarta entera
      else if (largo) { linea[largo] = 0; procesarLineaSerie(linea); }
      largo = 0;
      desbordada = false;
    } else if (largo < (int)sizeof(linea) - 1) {
      linea[largo++] = c;
    } else {
      desbordada = true;
    }
  }
}

// =====================================================
// SETUP Y LOOP
// =====================================================
void setup() {
  // Buffer grande: imprimir una linea no frena el programa mientras sale por
  // el USB (a 115200 baudios cada linea del historial tarda ~12 ms)
  Serial.setTxBufferSize(2048);
  Serial.setRxBufferSize(1024);   // modo camara: llegan ~30 cuadros por segundo de ~90 caracteres
  Serial.begin(115200);
  delay(500);

  // Motivo del ultimo reinicio (BROWNOUT = cayo la tension de alimentacion)
  const char *motivos[] = {"desconocido", "encendido", "externo", "software", "panico",
                           "watchdog int", "watchdog tarea", "watchdog", "deep sleep",
                           "BROWNOUT", "SDIO"};
  esp_reset_reason_t motivo = esp_reset_reason();
  consola.printf("\nMotivo del reinicio: %s\n", motivo <= ESP_RST_SDIO ? motivos[motivo] : "?");
  consola.println("\n=== MANO ROBOT: 8 FLEX + 9 POTENCIOMETROS -> 16 SERVOS (ESP32 + PCA9685) ===");

  memoria.begin("mano", false);
  cargarCalibracion();
  prepararCamara();

  // Proteccion por baja tension: si no se lee nada, el divisor no esta conectado
  analogSetPinAttenuation(PIN_TENSION, ADC_11db);   // rango hasta ~3.1 V en el pin
  factorTension = memoria.getFloat("factorV", 1.0f);
  kPulgar = memoria.getFloat("kPulgar2", K_PULGAR_INICIAL);   // calibrado con g en la prueba de dedos
  cargarGanancia();
  autoCero = memoria.getBool("autoCero", true);
  munecaModoComun = memoria.getBool("modoComun", true);
  munecaExclusiva = memoria.getBool("munExcl", true);
  reiniciarAutoCero();
  for (int k = 0; k < 20; k++) { tension += leerTension(); delay(2); }
  tension /= 20;
  divisorConectado = tension >= TENSION_SIN_DIVISOR;
  if (divisorConectado && !PROTECCION_TENSION)
    consola.printf("Tension de los servos: %.2f V (PROTECCION POR BAJA TENSION DESACTIVADA: solo se mide)\n", tension);
  else if (divisorConectado)
    consola.printf("Tension de los servos: %.2f V (proteccion: critica < %.1f V -> HOME, corte < %.1f V)\n",
                  tension, TENSION_CRITICA, TENSION_CORTE);
  else
    consola.printf("ATENCION: no hay tension en los servos (GPIO%d): fuente apagada o divisor desconectado."
                  " La proteccion se activa sola con mas de %.1f V\n", PIN_TENSION, TENSION_RECUPERADA);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.beginTransmission(PCA_DIRECCION);
  if (Wire.endTransmission() != 0)
    consola.println("ATENCION: el PCA9685 NO RESPONDE por I2C: revisar SDA (GPIO21), SCL (GPIO22), VCC y GND");
  // 50 Hz; los canales sin servo quedan apagados (servo suelto)
  configurarPCA();

  // Lleva los servos a HOME de a uno (sin pico de corriente). El servo no
  // informa donde esta, asi que este primer movimiento es a su velocidad maxima;
  // los siguientes (h, sin senal) van despacio a VELOCIDAD_HOME
  for (int k = 0; k < 3; k++) rFiltradaMuneca[k] = rEstableMuneca[k] = -1;
  for (int i = 0; i < CANT_CANALES; i++) {
    rFiltrada[i] = rEstable[i] = -1;
    anguloServo[i] = SERVOS[i].anguloHome;
  }
  escribirTodosEnHomeDeAUno();
  tEnHome = millis();
  consola.println(">>> HOME: mano en posicion de HOME (sigue al guante cuando este conectado y calibrado)");

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(CANAL_ESPNOW, WIFI_SECOND_CHAN_NONE);

  consola.printf("Mi MAC: %s  Canal: %d\n", WiFi.macAddress().c_str(), CANAL_ESPNOW);
  consola.println("Comandos: c = calibracion guiada | p/d = estirado/doblado actual (p3 = solo canal 3, de 1 a 16)");
  consola.println("          z = HOME DEL GUANTE: la postura actual del guante = HOME de la mano (mantiene los recorridos)");
  consola.println("          i14 = dar vuelta el sentido del potenciometro del canal 14");
  consola.println("          m = calibracion de muneca (flex 6, 7 y 8 juntos) | x = quitar compensacion de muneca");
  consola.println("          o7 = otro lado actual de la muneca | a7 100 120 76 = angulos muneca lateral");
  consola.println("          s = ver calibracion | t3 = probar servo 3 | a3 10 170 = angulos servo 3 | r = contadores");
  consola.println("          h = ir a HOME y quedarse (h otra vez = seguir al guante; tambien rearma tras falla de tension)");
  consola.println("          v = ver tension de los servos | v 5.12 = corregir con lo que marca el tester");
  consola.println("          w = modo ajuste de potenciometros (solo muestra los potenciometros)");
  consola.println("          k = compensacion del pulgar (k 0.4 = cambiar K) | g = ganancia (g13 1.6 = canal 13; 1 = sin ganancia)");
  consola.println("          e = correccion automatica de deriva (e0 apagar, e1 prender)");
  consola.println("Botones del guante: PARADA (quieta donde esta) | HOME (HOME y quieta; otra vez: toma el CERO y sigue) | CAL (c y despues m)");
  consola.println("MODO CAMARA: boton CAMARA de la pagina o cam aca (guante = volver) | sigue a la PC por este USB"
                 " (C a0 ... a14) | vc 200 = velocidad | desde la PC: 0 = HOME, X = servos sueltos");

  cola = xQueueCreate(20, sizeof(Recepcion));
  if (esp_now_init() != ESP_OK) {
    consola.println("ERROR: esp_now_init");
    while (true) delay(1000);
  }
  esp_now_register_recv_cb(onRecibido);

  if (calibrandoInicio && !CERO_CON_HOME)
    consola.println("Calibrando: mantener la mano del guante ESTIRADA, los dedos JUNTOS y la muneca DERECHA hasta que aparezca la calibracion...");
  else if (calibrandoInicio)
    consola.println("Esperando al guante (despues: guante puesto, mano recta, HOME -> HOME para tomar el cero)...");
  else {
    imprimirCalibracion();
    imprimirEncabezado();
  }
}

void loop() {
  Recepcion r;
  if (xQueueReceive(cola, &r, pdMS_TO_TICKS(5)) == pdTRUE) {
    procesar(r);
    while (xQueueReceive(cola, &r, 0) == pdTRUE) procesar(r);
  }

  leerComandos();
  revisarTomaAcople();
  if (calEstado == CAL_MUNECA) avanzarCalibracionMuneca();
  else if (calEstado != CAL_NO) avanzarCalibracionGuiada();

  // Sin paquetes (guante apagado o fuera de alcance): la mano vuelve a HOME (o
  // se queda en la ultima posicion) y sigue escuchando: en cuanto llega un
  // paquete, procesar() avisa "Senal recuperada" y actualizarHome() le
  // devuelve el control al guante
  if (tUltimoRx && !sinSenalAvisado && millis() - tUltimoRx > TIMEOUT_SENAL_MS) {
    if (camaraIndependiente)
      ;   // no depende del guante: nada que avisar
    else if (modoCamara)
      consola.println(">>> SIN SENAL del guante: en modo camara la mano sigue a la camara (sin la PARADA ni el HOME"
                     " del guante; X o H en la PC). Esperando al guante...");
    else if (!VOLVER_HOME_SIN_SENAL)
      consola.println(">>> SIN SENAL del guante (servos quietos en la ultima posicion). Esperando al guante...");
    else if (paradaEmergencia)
      consola.println(">>> SIN SENAL del guante con PARADA DE EMERGENCIA: la mano se queda quieta. Esperando al guante...");
    else
      consola.println(">>> SIN SENAL del guante: la mano va a HOME. Esperando al guante...");
    sinSenalAvisado = true;
    if (VOLVER_HOME_SIN_SENAL) irAHome(false);
  }

  revisarTension();
  revisarPCA();
  actualizarHome();
  actualizarServos();
  actualizarCamara();       // modo camara: sigue a la PC
  enviarEstadoAlGuante();
  enviarEstadoWeb();        // tension y estado para la pagina del guante
  enviarTextosAlGuante();   // mensajes para la consola de la pagina

  // Nunca llego un paquete: avisar cada 3 s (si no, el receptor queda en silencio)
  static uint32_t ultimoAvisoEspera = millis();
  if (!hayDatos && !largoDistinto && !camaraIndependiente && millis() - ultimoAvisoEspera > 3000) {
    ultimoAvisoEspera = millis();
    consola.println(">>> ESPERANDO AL GUANTE: no llego ningun paquete. Revisar que la C3 este encendida "
                   "y tenga grabado \"5. Guante - ESP32-C3(Transmisor)\" (no otra prueba)");
  }

  static uint32_t ultimoAvisoLargo = 0;
  if (largoDistinto && millis() - ultimoAvisoLargo > 5000) {
    ultimoAvisoLargo = millis();
    consola.printf(">>> %lu paquetes de largo distinto: revisar que paquete.h sea igual en los dos proyectos\n",
                  (unsigned long)largoDistinto);
  }
}
